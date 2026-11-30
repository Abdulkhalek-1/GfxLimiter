// GfxLimiter - ScriptHookV .asi plugin entry point.

#include "mod/mod.hpp"

#include <windows.h>

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID reserved) {
    switch (reason) {
        case DLL_PROCESS_ATTACH:
            DisableThreadLibraryCalls(module);
            gfxl::onAttach(module);
            break;
        case DLL_PROCESS_DETACH:
            // reserved != nullptr: the process is terminating; skip resource teardown.
            gfxl::onDetach(reserved != nullptr);
            break;
        default:
            break;
    }
    return TRUE;
}
