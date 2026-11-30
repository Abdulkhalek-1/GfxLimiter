#include "utils/paths.hpp"

#include <knownfolders.h>
#include <shlobj.h>

namespace gfxl::paths {

std::filesystem::path modDirectory(HMODULE self) {
    wchar_t buf[MAX_PATH * 2] = {};
    const DWORD n = GetModuleFileNameW(self, buf, static_cast<DWORD>(std::size(buf)));
    std::filesystem::path p = (n > 0 && n < std::size(buf)) ? std::filesystem::path(buf).parent_path()
                                                            : std::filesystem::current_path();
    return p / L"GfxLimiter";
}

std::filesystem::path defaultSettingsXml() {
    PWSTR docs = nullptr;
    std::filesystem::path result;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &docs)) && docs) {
        result = std::filesystem::path(docs) / L"Rockstar Games" / L"GTA V" / L"settings.xml";
    }
    if (docs) CoTaskMemFree(docs);
    return result;
}

}  // namespace gfxl::paths
