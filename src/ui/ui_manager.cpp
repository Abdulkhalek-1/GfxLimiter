#include "ui/ui_manager.hpp"
#include "ui/theme.hpp"

#include "mod/mod.hpp"
#include "shv/shv.hpp"
#include "ui/menu.hpp"
#include "utils/logger.hpp"

#include <d3d11.h>
#include <dxgi.h>
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <system_error>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace gfxl {

namespace {

template <typename T>
void safeRelease(T*& p) {
    if (p) {
        p->Release();
        p = nullptr;
    }
}

bool isMouseMessage(UINT msg) {
    switch (msg) {
        case WM_MOUSEMOVE: case WM_MOUSELEAVE: case WM_NCMOUSEMOVE: case WM_NCMOUSELEAVE:
        case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK:
        case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_RBUTTONDBLCLK:
        case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_MBUTTONDBLCLK:
        case WM_XBUTTONDOWN: case WM_XBUTTONUP: case WM_XBUTTONDBLCLK:
        case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL:
            return true;
        default:
            return false;
    }
}

}  // namespace

UiManager& UiManager::instance() {
    static UiManager ui;
    return ui;
}

void UiManager::attach() { shv::presentCallbackRegister(&UiManager::presentCallback); }

void UiManager::detach(bool processTerminating) {
    shv::presentCallbackUnregister(&UiManager::presentCallback);
    std::lock_guard<std::mutex> lock(imguiMutex_);
    if (hwnd_ && originalWndProc_) {
        // Only restore if we are still the outermost subclass; otherwise a
        // later subclass chains to us and replacing it would break that chain.
        if (reinterpret_cast<WNDPROC>(GetWindowLongPtrW(hwnd_, GWLP_WNDPROC)) == &UiManager::wndProc)
            SetWindowLongPtrW(hwnd_, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(originalWndProc_));
        else
            LOG_WARN("ui", "window procedure was subclassed after us; leaving chain in place");
    }
    if (!processTerminating) shutdownImGui();
    originalWndProc_ = nullptr;
    hwnd_ = nullptr;
}

void UiManager::shutdownImGui() {
    if (!initialised_) return;
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    safeRelease(context_);
    safeRelease(device_);
    initialised_ = false;
}

void UiManager::onKey(DWORD key, bool down, bool wasDownBefore) {
    if (!down || wasDownBefore) return;
    ModContext& m = mod();
    const int k = static_cast<int>(key);
    if (std::atomic<int>* target = captureTarget_.exchange(nullptr)) {
        std::atomic<int>& other = target == &m.toggleKey ? m.nextProfileKey : m.toggleKey;
        if (key != VK_ESCAPE && key != VK_LBUTTON && key != VK_RBUTTON && k != other.load()) *target = k;
        return;
    }
    if (!m.ready) return;
    if (k == m.toggleKey.load()) {
        const bool open = !m.menuOpen.load();
        m.menuOpen = open;
        LOG_DEBUG("ui", "menu %s", open ? "opened" : "closed");
    } else if (k == m.nextProfileKey.load()) {
        m.nextProfileRequested = true;
    }
}

void UiManager::presentCallback(void* swapChain) {
    instance().onPresent(static_cast<IDXGISwapChain*>(swapChain));
}

LRESULT CALLBACK UiManager::wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    UiManager& ui = instance();
    WNDPROC original = ui.originalWndProc_;
    ModContext* m = modOrNull();
    if (m && m->menuOpen.load()) {
        if (isMouseMessage(msg)) {
            // Mouse input is fed to ImGui once per frame in feedMouse() (game
            // cursor / OS polling); only the wheel is taken from messages.
            if (msg == WM_MOUSEWHEEL) {
                ui.wheelFromMessages_ += GET_WHEEL_DELTA_WPARAM(wParam);
                ui.sawWheelMessage_ = true;
            }
            // Clicks/wheel belong to the menu while it is open.
            if (msg != WM_MOUSEMOVE && msg != WM_MOUSELEAVE && msg != WM_NCMOUSEMOVE && msg != WM_NCMOUSELEAVE)
                return 0;
        } else {
            // Keyboard/char/focus messages go to ImGui and are passed on so
            // ScriptHookV's keyboard hook still sees the toggle key; game
            // controls are disabled by the script thread instead.
            std::lock_guard<std::mutex> lock(ui.imguiMutex_);
            if (ui.initialised_) ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam);
        }
    }
    return original ? CallWindowProcW(original, hwnd, msg, wParam, lParam) : DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool UiManager::initialise(IDXGISwapChain* swapChain) {
    DXGI_SWAP_CHAIN_DESC desc{};
    if (FAILED(swapChain->GetDesc(&desc)) || !desc.OutputWindow) {
        LOG_ERROR("ui", "IDXGISwapChain::GetDesc failed");
        return false;
    }
    if (FAILED(swapChain->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(&device_))) || !device_) {
        LOG_ERROR("ui", "swap chain has no D3D11 device - UI unavailable");
        return false;
    }
    device_->GetImmediateContext(&context_);
    hwnd_ = desc.OutputWindow;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.MouseDrawCursor = true;  // the game hides the OS cursor
    const std::string ini = (mod().dir / "imgui.ini").u8string();
    std::snprintf(iniPath_, sizeof(iniPath_), "%s", ini.c_str());
    io.IniFilename = iniPath_;
    io.LogFilename = nullptr;

    wchar_t winDir[MAX_PATH] = {};
    GetWindowsDirectoryW(winDir, MAX_PATH);
    const std::filesystem::path segoe = std::filesystem::path(winDir) / L"Fonts" / L"segoeui.ttf";
    std::error_code ec;
    if (std::filesystem::exists(segoe, ec))
        io.Fonts->AddFontFromFileTTF(segoe.u8string().c_str(), 16.0f);
    else
        io.Fonts->AddFontDefault();

    if (!ImGui_ImplWin32_Init(hwnd_) || !ImGui_ImplDX11_Init(device_, context_)) {
        LOG_ERROR("ui", "ImGui backend initialisation failed");
        ImGui::DestroyContext();
        safeRelease(context_);
        safeRelease(device_);
        return false;
    }

    originalWndProc_ = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(hwnd_, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&UiManager::wndProc)));
    if (!originalWndProc_) LOG_WARN("ui", "could not subclass game window (error %lu)", GetLastError());

    initialised_ = true;
    LOG_INFO("ui", "UI initialised (%ux%u, format %d)", desc.BufferDesc.Width, desc.BufferDesc.Height,
             static_cast<int>(desc.BufferDesc.Format));
    return true;
}

void UiManager::applyStyle(float scale) {
    using namespace theme;
    ImGuiStyle& s = ImGui::GetStyle();
    s = ImGuiStyle();
    ImGui::StyleColorsDark(&s);
    s.WindowRounding = 8.0f;
    s.ChildRounding = 6.0f;
    s.FrameRounding = 5.0f;
    s.GrabRounding = 4.0f;
    s.PopupRounding = 6.0f;
    s.ScrollbarRounding = 6.0f;
    s.TabRounding = 5.0f;
    s.WindowBorderSize = 1.0f;
    s.ChildBorderSize = 1.0f;
    s.FrameBorderSize = 0.0f;
    s.WindowPadding = ImVec2(12, 10);
    s.FramePadding = ImVec2(9, 5);
    s.ItemSpacing = ImVec2(8, 7);
    s.ItemInnerSpacing = ImVec2(6, 5);
    s.CellPadding = ImVec2(7, 5);
    s.ScrollbarSize = 12.0f;
    s.GrabMinSize = 10.0f;
    s.WindowTitleAlign = ImVec2(0.0f, 0.5f);
    s.SeparatorTextBorderSize = 2.0f;
    s.SeparatorTextPadding = ImVec2(12, 4);
    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = kText;
    c[ImGuiCol_TextDisabled] = kTextDim;
    c[ImGuiCol_WindowBg] = kWindowBg;
    c[ImGuiCol_ChildBg] = kPanel;
    c[ImGuiCol_PopupBg] = ImVec4(kPanel.x, kPanel.y, kPanel.z, 0.98f);
    c[ImGuiCol_Border] = kBorder;
    c[ImGuiCol_FrameBg] = kFrame;
    c[ImGuiCol_FrameBgHovered] = kFrameHover;
    c[ImGuiCol_FrameBgActive] = kFrameActive;
    c[ImGuiCol_TitleBg] = kWindowBg;
    c[ImGuiCol_TitleBgActive] = kPanel;
    c[ImGuiCol_TitleBgCollapsed] = kWindowBg;
    c[ImGuiCol_Button] = kFrame;
    c[ImGuiCol_ButtonHovered] = kAccentHover;
    c[ImGuiCol_ButtonActive] = kAccent;
    c[ImGuiCol_Header] = kAccentSoft;
    c[ImGuiCol_HeaderHovered] = ImVec4(kAccent.x, kAccent.y, kAccent.z, 0.32f);
    c[ImGuiCol_HeaderActive] = ImVec4(kAccent.x, kAccent.y, kAccent.z, 0.45f);
    c[ImGuiCol_SliderGrab] = kAccentHover;
    c[ImGuiCol_SliderGrabActive] = kAccent;
    c[ImGuiCol_CheckMark] = kAccent;
    c[ImGuiCol_Separator] = kBorder;
    c[ImGuiCol_SeparatorHovered] = kAccentHover;
    c[ImGuiCol_SeparatorActive] = kAccent;
    c[ImGuiCol_ResizeGrip] = kAccentSoft;
    c[ImGuiCol_ResizeGripHovered] = kAccentHover;
    c[ImGuiCol_ResizeGripActive] = kAccent;
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = kFrameHover;
    c[ImGuiCol_ScrollbarGrabHovered] = kFrameActive;
    c[ImGuiCol_ScrollbarGrabActive] = kAccentHover;
    c[ImGuiCol_TableHeaderBg] = kFrame;
    c[ImGuiCol_TableBorderStrong] = kBorder;
    c[ImGuiCol_TableBorderLight] = ImVec4(kBorder.x, kBorder.y, kBorder.z, 0.6f);
    c[ImGuiCol_TableRowBgAlt] = ImVec4(1, 1, 1, 0.022f);
    c[ImGuiCol_TextSelectedBg] = ImVec4(kAccent.x, kAccent.y, kAccent.z, 0.35f);
    c[ImGuiCol_NavCursor] = kAccent;
    s.ScaleAllSizes(scale);
    s.FontSizeBase = 16.0f;
    s.FontScaleMain = 1.0f;
    s.FontScaleDpi = scale;
    appliedScale_ = scale;
}

void UiManager::feedMouse() {
    ImGuiIO& io = ImGui::GetIO();
    ModContext& m = mod();
    const uint64_t now = GetTickCount64();
    const bool gameFresh = now - m.cursor.stampMs.load() < 250;

    // Position: the game's cursor (normalised) when available, else the OS cursor.
    float x = -FLT_MAX, y = -FLT_MAX;
    if (gameFresh) {
        x = m.cursor.x.load() * io.DisplaySize.x;
        y = m.cursor.y.load() * io.DisplaySize.y;
    } else {
        POINT p{};
        if (GetCursorPos(&p) && ScreenToClient(hwnd_, &p)) {
            x = static_cast<float>(p.x);
            y = static_cast<float>(p.y);
        }
    }
    io.AddMousePosEvent(x, y);

    // Buttons: OS state OR the game's cursor accept/cancel controls.
    const bool osLeft = (GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON) & 0x8000) != 0;
    const bool osRight = (GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_LBUTTON : VK_RBUTTON) & 0x8000) != 0;
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, osLeft || (gameFresh && m.cursor.left.load()));
    io.AddMouseButtonEvent(ImGuiMouseButton_Right, osRight || (gameFresh && m.cursor.right.load()));

    // Wheel: window messages if the game delivers them, otherwise the game's scroll controls.
    const int msgWheel = wheelFromMessages_.exchange(0);
    const int gameWheel = m.cursor.wheel.exchange(0);
    if (sawWheelMessage_.load()) {
        if (msgWheel != 0) io.AddMouseWheelEvent(0.0f, static_cast<float>(msgWheel) / WHEEL_DELTA);
    } else if (gameWheel != 0) {
        io.AddMouseWheelEvent(0.0f, static_cast<float>(gameWheel));
    }
}

void UiManager::onPresent(IDXGISwapChain* swapChain) {
    if (!swapChain) return;
    ModContext& m = mod();
    if (!m.ready.load()) return;
    const bool open = m.menuOpen.load();

    std::lock_guard<std::mutex> lock(imguiMutex_);
    // Profile hotkey: handled here so all config/profile access stays on this
    // thread. Ignored while a menu text field has focus (the key is being typed).
    if (m.nextProfileRequested.exchange(false) && !(open && initialised_ && ImGui::GetIO().WantTextInput))
        loadNextProfile(m);
    if (!open) {
        if (wasOpen_ && initialised_) {
            ImGui::GetIO().ClearInputKeys();
            ImGui::GetIO().ClearInputMouse();
        }
        wasOpen_ = false;
        return;  // zero cost while closed
    }
    if (!initialised_) {
        if (initFailed_) return;
        if (!initialise(swapChain)) {
            initFailed_ = true;
            m.menuOpen = false;
            return;
        }
    }
    wasOpen_ = true;

    DXGI_SWAP_CHAIN_DESC desc{};
    if (FAILED(swapChain->GetDesc(&desc))) return;
    const float userScale = m.config ? m.config->app().uiScale : 1.0f;
    const float resScale = std::clamp(static_cast<float>(desc.BufferDesc.Height) / 1080.0f, 0.75f, 3.0f);
    const float scale = resScale * userScale;
    if (std::fabs(scale - appliedScale_) > 0.01f) applyStyle(scale);

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    feedMouse();  // after the backend so our position wins this frame
    ImGui::NewFrame();
    drawMenu(m, scale);
    ImGui::Render();

    ID3D11Texture2D* backBuffer = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;
    if (FAILED(swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&backBuffer))) || !backBuffer)
        return;
    const HRESULT hr = device_->CreateRenderTargetView(backBuffer, nullptr, &rtv);
    backBuffer->Release();
    if (FAILED(hr) || !rtv) return;

    // The DX11 backend restores its own pipeline state but not render targets.
    ID3D11RenderTargetView* oldRtv[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT] = {};
    ID3D11DepthStencilView* oldDsv = nullptr;
    context_->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, oldRtv, &oldDsv);
    context_->OMSetRenderTargets(1, &rtv, nullptr);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    context_->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, oldRtv, oldDsv);
    for (auto*& r : oldRtv) safeRelease(r);
    safeRelease(oldDsv);
    rtv->Release();  // released every frame: never blocks the game's ResizeBuffers
}

}  // namespace gfxl
