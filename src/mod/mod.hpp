#pragma once

#include "config/config_manager.hpp"
#include "graphics/graphics_manager.hpp"
#include "mod/game_info.hpp"
#include "profiles/profile_manager.hpp"

#include <windows.h>

#include <atomic>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>

namespace gfxl {

// Mouse state sampled from the game's own cursor (script thread -> render thread).
// The game hides/re-centres the OS cursor for mouse-look, so while the menu is
// open the plugin turns on the game's cursor mode (SET_MOUSE_CURSOR_THIS_FRAME)
// and reads the frontend cursor controls.
struct GameCursor {
    std::atomic<float> x{0.5f};  // 0..1 across the screen
    std::atomic<float> y{0.5f};
    std::atomic<bool> left{false};
    std::atomic<bool> right{false};
    std::atomic<int> wheel{0};   // accumulated notches (+up / -down), consumed by the UI
    std::atomic<uint64_t> stampMs{0};
};

// Everything the plugin owns. Created in DllMain (no game access), initialised
// on the script thread, read by the UI on the render thread once `ready`.
struct ModContext {
    HMODULE module = nullptr;
    std::filesystem::path dir;  // <game>\GfxLimiter
    GameInfo game;
    GraphicsManager graphics;
    std::unique_ptr<ConfigManager> config;
    std::unique_ptr<ProfileManager> profiles;
    std::filesystem::path settingsXmlPath;

    std::atomic<bool> ready{false};
    std::atomic<bool> menuOpen{false};
    std::atomic<int> toggleKey{0x76};  // mirrors config->app().toggleKey for the keyboard thread
    std::atomic<int> nextProfileKey{0};  // mirrors config->app().nextProfileKey; 0 = unbound
    // Set by the keyboard thread, consumed on the render thread, which owns
    // config/profile access (see UiManager::onPresent).
    std::atomic<bool> nextProfileRequested{false};
    GameCursor cursor;

    // UI-thread helpers (file I/O). Each returns a human-readable result.
    std::string reloadSettingsXml();
    std::string writeSettingsXml();
    std::string restoreSettingsXmlBackup();
    std::string saveConfig();

    // In-game feed notification: posted from any thread, shown by the script thread.
    void notify(std::string text);
    bool takeNotice(std::string* out);

private:
    std::mutex noticeMutex_;
    std::string notice_;  // latest only: a newer notice replaces an unshown one
};

ModContext& mod();
ModContext* modOrNull();  // null before attach / after detach

// Lifecycle (called from DllMain / ScriptHookV).
void onAttach(HMODULE module);
void onDetach(bool processTerminating);
void scriptMain();  // registered with scriptRegister

}  // namespace gfxl
