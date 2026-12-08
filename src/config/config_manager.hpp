#pragma once

#include "graphics/graphics_manager.hpp"
#include "profiles/profile_manager.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace gfxl {

struct AppConfig {
    int toggleKey = 0x76;         // VK_F7
    int nextProfileKey = 0;       // VK code that loads the next profile; 0 = unbound
    float uiScale = 1.0f;         // multiplied with resolution-based scale
    std::string settingsXmlPath;  // empty = auto (Documents\Rockstar Games\GTA V\settings.xml)
    std::string lastProfile;
    bool logDebug = false;
    std::vector<std::string> customHiddenModels;  // names or 0x hashes
};

// settings.json: application options + the current parameter state (same
// schema as a profile). Unknown fields are preserved on save.
class ConfigManager {
public:
    explicit ConfigManager(std::filesystem::path file) : file_(std::move(file)) {}

    // Reads options only (call before the settings.xml is loaded).
    bool loadOptions(std::string* error);
    // Applies the stored parameter state to the manager.
    void loadState(GraphicsManager& gm, std::vector<std::string>* warnings) const;
    bool save(const GraphicsManager& gm, std::string* error);

    AppConfig& app() { return app_; }
    const AppConfig& app() const { return app_; }
    const std::filesystem::path& file() const { return file_; }
    bool loadedModEnabled() const { return modEnabled_; }
    bool loadedAutoApply() const { return autoApply_; }

    static constexpr int kSchemaVersion = 1;

private:
    std::filesystem::path file_;
    json root_ = json::object();
    AppConfig app_;
    bool modEnabled_ = true;
    bool autoApply_ = true;
};

}  // namespace gfxl
