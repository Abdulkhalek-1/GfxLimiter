#include "mod/game_info.hpp"

#include "shv/shv.hpp"

#include <windows.h>

#include <algorithm>
#include <cwctype>
#include <vector>

namespace gfxl {

namespace {

std::string narrow(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

}  // namespace

GameInfo detectGame() {
    GameInfo info;
    wchar_t path[MAX_PATH * 2] = {};
    const DWORD len = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
    if (len == 0 || len >= std::size(path)) return info;

    std::wstring full(path, len);
    const size_t slash = full.find_last_of(L"\\/");
    std::wstring exe = slash == std::wstring::npos ? full : full.substr(slash + 1);
    info.exeName = narrow(exe);
    std::wstring lower = exe;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](wchar_t c) { return std::towlower(c); });
    if (lower == L"gta5_enhanced.exe")
        info.edition = GameEdition::Enhanced;
    else if (lower == L"gta5.exe")
        info.edition = GameEdition::Legacy;

    DWORD handle = 0;
    const DWORD size = GetFileVersionInfoSizeW(full.c_str(), &handle);
    if (size > 0 && size < 16 * 1024 * 1024) {
        std::vector<BYTE> data(size);
        if (GetFileVersionInfoW(full.c_str(), 0, size, data.data())) {
            VS_FIXEDFILEINFO* ffi = nullptr;
            UINT ffiLen = 0;
            if (VerQueryValueW(data.data(), L"\\", reinterpret_cast<void**>(&ffi), &ffiLen) && ffi &&
                ffiLen >= sizeof(VS_FIXEDFILEINFO)) {
                const int a = HIWORD(ffi->dwFileVersionMS), b = LOWORD(ffi->dwFileVersionMS);
                const int c = HIWORD(ffi->dwFileVersionLS), d = LOWORD(ffi->dwFileVersionLS);
                char buf[64];
                wsprintfA(buf, "%d.%d.%d.%d", a, b, c, d);
                info.fileVersion = buf;
                info.build = c;
            }
        }
    }
    info.shvVersionIndex = shv::getGameVersion();
    return info;
}

std::string GameInfo::describe() const {
    const char* ed = edition == GameEdition::Legacy ? "Legacy" : edition == GameEdition::Enhanced ? "Enhanced" : "unknown";
    std::string s = exeName + " (" + ed + ")";
    if (!fileVersion.empty()) s += " v" + fileVersion;
    s += ", ScriptHookV version index " + std::to_string(shvVersionIndex);
    return s;
}

}  // namespace gfxl
