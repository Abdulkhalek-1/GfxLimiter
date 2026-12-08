#include "config/config_manager.hpp"

#include "utils/logger.hpp"

#include <system_error>

namespace gfxl {

bool ConfigManager::loadOptions(std::string* error) {
    std::error_code ec;
    if (!std::filesystem::exists(file_, ec)) {
        root_ = json::object();
        return true;  // first run: defaults
    }
    json j;
    if (!readJsonFile(file_, &j, error) || !j.is_object()) {
        root_ = json::object();
        return false;
    }
    root_ = j;
    const json& o = root_.contains("options") && root_["options"].is_object() ? root_["options"] : json::object();
    if (o.contains("toggle_key") && o["toggle_key"].is_number_integer()) {
        const int k = o["toggle_key"].get<int>();
        if (k > 0 && k < 256) app_.toggleKey = k;
    }
    if (o.contains("next_profile_key") && o["next_profile_key"].is_number_integer()) {
        const int k = o["next_profile_key"].get<int>();
        if (k >= 0 && k < 256 && k != app_.toggleKey) app_.nextProfileKey = k;
    }
    if (o.contains("ui_scale") && o["ui_scale"].is_number()) {
        const float s = o["ui_scale"].get<float>();
        if (s >= 0.5f && s <= 4.0f) app_.uiScale = s;
    }
    if (o.contains("settings_xml_path") && o["settings_xml_path"].is_string())
        app_.settingsXmlPath = o["settings_xml_path"].get<std::string>();
    if (o.contains("last_profile") && o["last_profile"].is_string())
        app_.lastProfile = o["last_profile"].get<std::string>();
    app_.logDebug = o.value("log_debug", false);
    app_.customHiddenModels.clear();
    if (o.contains("custom_hidden_models") && o["custom_hidden_models"].is_array()) {
        for (const auto& v : o["custom_hidden_models"]) {
            if (v.is_string() && app_.customHiddenModels.size() < 4096)
                app_.customHiddenModels.push_back(v.get<std::string>());
        }
    }
    modEnabled_ = o.value("mod_enabled", true);
    autoApply_ = o.value("auto_apply", true);
    return true;
}

void ConfigManager::loadState(GraphicsManager& gm, std::vector<std::string>* warnings) const {
    gm.setAutoApply(false);  // load staged, then commit once
    if (root_.contains("state")) stateFromJson(gm, root_["state"], warnings);
    gm.setModEnabled(modEnabled_);
    gm.applyRuntime();
    gm.setAutoApply(autoApply_);
}

bool ConfigManager::save(const GraphicsManager& gm, std::string* error) {
    json root = root_.is_object() ? root_ : json::object();
    root["version"] = kSchemaVersion;
    json o = root.contains("options") && root["options"].is_object() ? root["options"] : json::object();
    o["toggle_key"] = app_.toggleKey;
    o["next_profile_key"] = app_.nextProfileKey;
    o["ui_scale"] = app_.uiScale;
    o["settings_xml_path"] = app_.settingsXmlPath;
    o["last_profile"] = app_.lastProfile;
    o["log_debug"] = app_.logDebug;
    o["custom_hidden_models"] = app_.customHiddenModels;
    o["mod_enabled"] = gm.modEnabled();
    o["auto_apply"] = gm.autoApply();
    root["options"] = o;
    root["state"] = stateToJson(gm, root.contains("state") ? root["state"] : json::object());
    if (!writeJsonFile(file_, root, error)) return false;
    root_ = root;
    LOG_INFO("config", "saved %s", file_.u8string().c_str());
    return true;
}

}  // namespace gfxl
