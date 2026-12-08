#pragma once

#include "graphics/graphics_manager.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace gfxl {

using json = nlohmann::json;

// ---- JSON helpers shared by config and profiles
bool readJsonFile(const std::filesystem::path& path, json* out, std::string* error);
bool writeJsonFile(const std::filesystem::path& path, const json& value, std::string* error);  // atomic

// Serialises the *staged* runtime state, limits and staged settings.xml values:
// {
//   "settings":            { "<id>": { "override": bool, "value": number, "choice": "..." } },
//   "limits":              { "<id>": { "min": n, "max": n } },
//   "settings_xml":        { "<Key>": number },
//   "settings_xml_limits": { "<Key>": { "min": n, "max": n } }
// }
// Fields of `base` that this function does not own are preserved.
json stateToJson(const GraphicsManager& gm, json base = json::object());

// Loads state into the manager (staged; committed if auto-apply is on).
// Invalid entries are skipped and reported in `warnings` - never clamped.
void stateFromJson(GraphicsManager& gm, const json& j, std::vector<std::string>* warnings);

class ProfileManager {
public:
    explicit ProfileManager(std::filesystem::path dir) : dir_(std::move(dir)) {}

    std::vector<std::string> list() const;
    bool load(const std::string& name, GraphicsManager& gm, std::vector<std::string>* warnings, std::string* error);
    bool save(const std::string& name, const GraphicsManager& gm, std::string* error);
    bool remove(const std::string& name, std::string* error);
    // Fails if `to` already exists.
    bool rename(const std::string& from, const std::string& to, std::string* error);

    // The profile after `current` in list() order, wrapping around; the first
    // one if `current` is not listed; empty if there are no profiles.
    std::string next(const std::string& current) const;

    // Profile names map to file names: [A-Za-z0-9_-] and inner spaces, 1..48 chars.
    static bool isValidName(const std::string& name);
    std::filesystem::path pathFor(const std::string& name) const;
    const std::filesystem::path& dir() const { return dir_; }

private:
    std::filesystem::path dir_;
};

}  // namespace gfxl
