#include "mod/mod.hpp"

#include "graphics/model_groups.hpp"
#include "graphics/runtime_controller.hpp"
#include "shv/natives.hpp"
#include "shv/shv.hpp"
#include "ui/ui_manager.hpp"
#include "utils/logger.hpp"
#include "utils/paths.hpp"

#include <system_error>

#ifndef GFXL_VERSION
#define GFXL_VERSION "dev"
#endif
#ifndef GFXL_AUTHOR
#define GFXL_AUTHOR "unknown"
#endif

namespace gfxl {

namespace {

ModContext* g_mod = nullptr;

void keyboardHandler(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL wasDownBefore, BOOL isUpNow) {
    if (!g_mod) return;
    UiManager::instance().onKey(key, !isUpNow, wasDownBefore != 0);
}

void ensureDirectories(const std::filesystem::path& dir) {
    std::error_code ec;
    std::filesystem::create_directories(dir / "profiles", ec);
}

void sampleGameCursor(GameCursor& c) {
    namespace n = natives;
    n::SET_MOUSE_CURSOR_THIS_FRAME();  // game cursor mode: stops mouse-look re-centring
    const int fe = n::kControlFrontend;
    c.x = n::GET_DISABLED_CONTROL_NORMAL(fe, n::kInputCursorX);
    c.y = n::GET_DISABLED_CONTROL_NORMAL(fe, n::kInputCursorY);
    c.left = n::IS_DISABLED_CONTROL_PRESSED(fe, n::kInputCursorAccept);
    c.right = n::IS_DISABLED_CONTROL_PRESSED(fe, n::kInputCursorCancel);
    if (n::IS_DISABLED_CONTROL_JUST_PRESSED(fe, n::kInputCursorScrollUp)) c.wheel += 1;
    if (n::IS_DISABLED_CONTROL_JUST_PRESSED(fe, n::kInputCursorScrollDown)) c.wheel -= 1;
    c.stampMs = GetTickCount64();
}

void postFeedNotice(const std::string& text) {
    namespace n = natives;
    n::BEGIN_TEXT_COMMAND_THEFEED_POST("STRING");
    n::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text.c_str());
    n::END_TEXT_COMMAND_THEFEED_POST_TICKER(false, false);
}

}  // namespace

ModContext& mod() { return *g_mod; }
ModContext* modOrNull() { return g_mod; }

std::string ModContext::reloadSettingsXml() {
    SettingsXml doc;
    std::string err;
    if (settingsXmlPath.empty()) {
        err = "Documents folder not found; set options.settings_xml_path in settings.json";
    } else if (!doc.loadFromFile(settingsXmlPath, &err)) {
        // keep err
    }
    graphics.setXmlDocument(err.empty() ? doc : SettingsXml{}, settingsXmlPath, err);
    if (!err.empty()) {
        LOG_WARN("settings.xml", "%s", err.c_str());
        return "settings.xml: " + err;
    }
    LOG_INFO("settings.xml", "loaded %zu graphics keys from %s", doc.entries().size(),
             settingsXmlPath.u8string().c_str());
    return "settings.xml reloaded (" + std::to_string(doc.entries().size()) + " graphics keys)";
}

std::string ModContext::writeSettingsXml() {
    std::string err;
    if (!graphics.writeXml(&err)) {
        LOG_ERROR("settings.xml", "write failed: %s", err.c_str());
        return "Write failed: " + err;
    }
    return "settings.xml written - takes effect the next time GTA V starts (backup: settings.xml.gfxlimiter-backup)";
}

std::string ModContext::restoreSettingsXmlBackup() {
    const auto backup = SettingsXml::backupPathFor(settingsXmlPath);
    std::error_code ec;
    if (!std::filesystem::exists(backup, ec)) return "No backup exists yet (one is created on the first write)";
    std::filesystem::copy_file(backup, settingsXmlPath, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) return "Restore failed: " + ec.message();
    LOG_INFO("settings.xml", "restored from backup");
    return "Backup restored. " + reloadSettingsXml();
}

std::string ModContext::saveConfig() {
    std::string err;
    if (!config->save(graphics, &err)) {
        LOG_ERROR("config", "save failed: %s", err.c_str());
        return "Save failed: " + err;
    }
    return "Configuration saved to " + config->file().u8string();
}

void ModContext::notify(std::string text) {
    std::lock_guard<std::mutex> lock(noticeMutex_);
    notice_ = std::move(text);
}

bool ModContext::takeNotice(std::string* out) {
    std::lock_guard<std::mutex> lock(noticeMutex_);
    if (notice_.empty()) return false;
    *out = std::move(notice_);
    notice_.clear();
    return true;
}

void onAttach(HMODULE module) {
    g_mod = new ModContext();
    g_mod->module = module;
    g_mod->dir = paths::modDirectory(module);
    ensureDirectories(g_mod->dir);
    Logger::instance().open(g_mod->dir / "gfxlimiter.log");
    LOG_INFO("mod", "GfxLimiter %s by %s attached", GFXL_VERSION, GFXL_AUTHOR);

    shv::scriptRegister(module, &scriptMain);
    shv::keyboardHandlerRegister(&keyboardHandler);
    UiManager::instance().attach();
}

void onDetach(bool processTerminating) {
    if (!g_mod) return;
    // ScriptHookV requires unregistering in DllMain. Natives cannot be called
    // here, so persistent overrides cannot be restored on a script reload;
    // per-frame overrides stop automatically.
    UiManager::instance().detach(processTerminating);
    shv::keyboardHandlerUnregister(&keyboardHandler);
    shv::scriptUnregister(g_mod->module);
    LOG_INFO("mod", "detached%s", processTerminating ? " (process exit)" : "");
    Logger::instance().close();
    if (!processTerminating) {
        delete g_mod;
        g_mod = nullptr;
    }
}

void scriptMain() {
    ModContext& m = *g_mod;
    if (!m.ready) {
        m.game = detectGame();
        LOG_INFO("mod", "game: %s", m.game.describe().c_str());
        if (m.game.edition == GameEdition::Enhanced) {
            LOG_ERROR("mod", "GTA V Enhanced detected - this plugin targets GTA V Legacy only; runtime changes disabled");
        } else if (m.game.edition == GameEdition::Unknown) {
            LOG_WARN("mod", "unrecognised executable '%s' - continuing, but compatibility is unverified",
                     m.game.exeName.c_str());
        }
        if (m.game.build > GameInfo::kNewestCheckedBuild)
            LOG_WARN("mod", "game build %d is newer than the newest build checked (%d)", m.game.build,
                     GameInfo::kNewestCheckedBuild);

        m.config = std::make_unique<ConfigManager>(m.dir / "settings.json");
        m.profiles = std::make_unique<ProfileManager>(m.dir / "profiles");
        std::string err;
        if (!m.config->loadOptions(&err)) LOG_ERROR("config", "settings.json not loaded, using defaults: %s", err.c_str());
        if (m.config->app().logDebug) Logger::instance().setMinLevel(LogLevel::Debug);
        m.toggleKey = m.config->app().toggleKey;
        m.nextProfileKey = m.config->app().nextProfileKey;
        m.settingsXmlPath = m.config->app().settingsXmlPath.empty()
                                ? paths::defaultSettingsXml()
                                : std::filesystem::u8path(m.config->app().settingsXmlPath);
        m.reloadSettingsXml();
        std::vector<std::string> warnings;
        m.config->loadState(m.graphics, &warnings);
        LOG_INFO("mod", "configuration loaded (%zu warnings); menu key VK 0x%02X", warnings.size(),
                 static_cast<unsigned>(m.toggleKey.load()));
        m.ready = true;
    }

    RuntimeController controller(m.graphics, m.game);
    {
        std::vector<uint32_t> hashes;
        for (const auto& spec : m.config->app().customHiddenModels) {
            uint32_t h = 0;
            if (parseModelSpec(spec, &h)) hashes.push_back(h);
            else LOG_WARN("config", "custom_hidden_models: ignoring invalid entry '%s'", spec.c_str());
        }
        LOG_INFO("mod", "%zu custom hidden models configured", hashes.size());
        controller.setCustomModels(std::move(hashes));
    }
    while (true) {
        const bool open = m.menuOpen.load();
        controller.tick(open);
        if (open && m.game.compatible()) sampleGameCursor(m.cursor);
        std::string notice;
        if (m.game.compatible() && m.takeNotice(&notice)) postFeedNotice(notice);
        shv::scriptWait(0);
    }
}

}  // namespace gfxl
