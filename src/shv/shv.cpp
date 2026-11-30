#include "shv/shv.hpp"

#if defined(_MSC_VER)

// MSVC: declare exactly as in the SDK's main.h so the decorated names match
// the exports of ScriptHookV.dll (import library generated from
// cmake/ScriptHookV.msvc.def).
enum eGameVersion : int;
__declspec(dllimport) void scriptRegister(HMODULE module, void (*LP_SCRIPT_MAIN)());
__declspec(dllimport) void scriptUnregister(HMODULE module);
__declspec(dllimport) void scriptWait(DWORD time);
__declspec(dllimport) void keyboardHandlerRegister(void (*)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL));
__declspec(dllimport) void keyboardHandlerUnregister(void (*)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL));
__declspec(dllimport) void presentCallbackRegister(void (*)(void*));
__declspec(dllimport) void presentCallbackUnregister(void (*)(void*));
__declspec(dllimport) void nativeInit(UINT64 hash);
__declspec(dllimport) void nativePush64(UINT64 val);
__declspec(dllimport) PUINT64 nativeCall();
__declspec(dllimport) eGameVersion getGameVersion();
__declspec(dllimport) int worldGetAllObjects(int* arr, int arrSize);

namespace shv {
void scriptRegister(HMODULE m, ScriptMain fn) { ::scriptRegister(m, fn); }
void scriptUnregister(HMODULE m) { ::scriptUnregister(m); }
void scriptWait(DWORD ms) { ::scriptWait(ms); }
void keyboardHandlerRegister(KeyboardHandler h) { ::keyboardHandlerRegister(h); }
void keyboardHandlerUnregister(KeyboardHandler h) { ::keyboardHandlerUnregister(h); }
void presentCallbackRegister(PresentCallback cb) { ::presentCallbackRegister(cb); }
void presentCallbackUnregister(PresentCallback cb) { ::presentCallbackUnregister(cb); }
void nativeInit(uint64_t h) { ::nativeInit(h); }
void nativePush64(uint64_t v) { ::nativePush64(v); }
uint64_t* nativeCall() { return reinterpret_cast<uint64_t*>(::nativeCall()); }
int getGameVersion() { return static_cast<int>(::getGameVersion()); }
int worldGetAllObjects(int* arr, int n) { return ::worldGetAllObjects(arr, n); }
}  // namespace shv

#else

// MinGW: C aliases; cmake/ScriptHookV.mingw.def maps each alias to the real
// MSVC-decorated export name. Calling convention on x64 is identical.
extern "C" {
__declspec(dllimport) void shv_scriptRegister(HMODULE, void (*)());
__declspec(dllimport) void shv_scriptUnregister(HMODULE);
__declspec(dllimport) void shv_scriptWait(DWORD);
__declspec(dllimport) void shv_keyboardHandlerRegister(shv::KeyboardHandler);
__declspec(dllimport) void shv_keyboardHandlerUnregister(shv::KeyboardHandler);
__declspec(dllimport) void shv_presentCallbackRegister(shv::PresentCallback);
__declspec(dllimport) void shv_presentCallbackUnregister(shv::PresentCallback);
__declspec(dllimport) void shv_nativeInit(uint64_t);
__declspec(dllimport) void shv_nativePush64(uint64_t);
__declspec(dllimport) uint64_t* shv_nativeCall();
__declspec(dllimport) int shv_getGameVersion();  // enum eGameVersion : int, returned in eax
__declspec(dllimport) int shv_worldGetAllObjects(int*, int);
}

namespace shv {
void scriptRegister(HMODULE m, ScriptMain fn) { shv_scriptRegister(m, fn); }
void scriptUnregister(HMODULE m) { shv_scriptUnregister(m); }
void scriptWait(DWORD ms) { shv_scriptWait(ms); }
void keyboardHandlerRegister(KeyboardHandler h) { shv_keyboardHandlerRegister(h); }
void keyboardHandlerUnregister(KeyboardHandler h) { shv_keyboardHandlerUnregister(h); }
void presentCallbackRegister(PresentCallback cb) { shv_presentCallbackRegister(cb); }
void presentCallbackUnregister(PresentCallback cb) { shv_presentCallbackUnregister(cb); }
void nativeInit(uint64_t h) { shv_nativeInit(h); }
void nativePush64(uint64_t v) { shv_nativePush64(v); }
uint64_t* nativeCall() { return shv_nativeCall(); }
int getGameVersion() { return shv_getGameVersion(); }
int worldGetAllObjects(int* arr, int n) { return shv_worldGetAllObjects(arr, n); }
}  // namespace shv

#endif
