#pragma once

#include <string>

namespace gfxl {

enum class GameEdition { Legacy, Enhanced, Unknown };

struct GameInfo {
    GameEdition edition = GameEdition::Unknown;
    std::string exeName;
    std::string fileVersion;  // e.g. "1.0.3586.0"
    int build = 0;            // third version component (0 = unknown)
    int shvVersionIndex = -1; // ScriptHookV eGameVersion

    // Newest Legacy build this mod's native list was checked against
    // (ScriptHookV v3889.0 supports 1.0.3889.0).
    static constexpr int kNewestCheckedBuild = 3889;

    bool compatible() const { return edition == GameEdition::Legacy || edition == GameEdition::Unknown; }
    std::string describe() const;
};

// Reads GTA5.exe's name and VERSIONINFO. Safe to call at any time.
GameInfo detectGame();

}  // namespace gfxl
