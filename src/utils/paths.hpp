#pragma once

#include <windows.h>

#include <filesystem>

namespace gfxl::paths {

// <folder containing GfxLimiter.asi>\GfxLimiter
std::filesystem::path modDirectory(HMODULE self);

// Documents\Rockstar Games\GTA V\settings.xml (Legacy location). Empty if the
// Documents folder cannot be resolved.
std::filesystem::path defaultSettingsXml();

}  // namespace gfxl::paths
