#pragma once

#include <windows.h>

#include <atomic>
#include <mutex>

struct IDXGISwapChain;
struct ID3D11Device;
struct ID3D11DeviceContext;

namespace gfxl {

// Owns the Dear ImGui context and its D3D11/Win32 backends. Rendering happens
// in ScriptHookV's IDXGISwapChain::Present callback (render thread); input
// arrives through a WndProc subclass of the game window (window thread). One
// mutex serialises all ImGui access between those threads.
//
// When the menu is closed the Present callback returns immediately: no ImGui
// frame, no draw calls, no input interception.
class UiManager {
public:
    static UiManager& instance();

    void attach();                          // DllMain: register Present callback
    void detach(bool processTerminating);   // DllMain: unregister, restore WndProc, free resources

    void onKey(DWORD key, bool down, bool wasDownBefore);  // ScriptHookV keyboard handler
    // The next key press is stored in `target` (Esc cancels). A key already
    // bound to the other action is refused.
    bool capturingKeyFor(const std::atomic<int>& target) const { return captureTarget_.load() == &target; }
    void beginKeyCapture(std::atomic<int>& target) { captureTarget_ = &target; }

private:
    UiManager() = default;
    static void presentCallback(void* swapChain);
    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void onPresent(IDXGISwapChain* swapChain);
    bool initialise(IDXGISwapChain* swapChain);
    void shutdownImGui();
    void applyStyle(float scale);
    void feedMouse();

    std::mutex imguiMutex_;
    bool initialised_ = false;
    bool initFailed_ = false;
    HWND hwnd_ = nullptr;
    WNDPROC originalWndProc_ = nullptr;
    ID3D11Device* device_ = nullptr;
    ID3D11DeviceContext* context_ = nullptr;
    float appliedScale_ = 0.0f;
    bool wasOpen_ = false;
    std::atomic<std::atomic<int>*> captureTarget_{nullptr};
    std::atomic<int> wheelFromMessages_{0};  // WHEEL_DELTA units
    std::atomic<bool> sawWheelMessage_{false};
    char iniPath_[1024] = {};
};

}  // namespace gfxl
