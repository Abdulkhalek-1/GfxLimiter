#pragma once

// Thin binding to the ScriptHookV runtime (ScriptHookV.dll).
// Signatures match ScriptHookV SDK 1.0.617.1a inc/main.h. The SDK headers are
// not redistributable, so the few declarations used here are restated.

#include <windows.h>

#include <cstdint>

namespace shv {

using KeyboardHandler = void (*)(DWORD key, WORD repeats, BYTE scanCode, BOOL isExtended, BOOL isWithAlt,
                                 BOOL wasDownBefore, BOOL isUpNow);
using PresentCallback = void (*)(void* swapChain);  // IDXGISwapChain*
using ScriptMain = void (*)();

void scriptRegister(HMODULE module, ScriptMain fn);
void scriptUnregister(HMODULE module);
void scriptWait(DWORD ms);
void keyboardHandlerRegister(KeyboardHandler h);
void keyboardHandlerUnregister(KeyboardHandler h);
void presentCallbackRegister(PresentCallback cb);
void presentCallbackUnregister(PresentCallback cb);
void nativeInit(uint64_t hash);
void nativePush64(uint64_t value);
uint64_t* nativeCall();
int getGameVersion();  // ScriptHookV eGameVersion index (-1 = unknown)
// Fills arr with handles from the object pool; returns the count. Script thread only.
int worldGetAllObjects(int* arr, int arrSize);

}  // namespace shv
