#include "overlay.h"
#include <iostream>
#include <imgui.h>
#include <dxgi.h>

// Forward declare ImGui wndproc handler from imgui_impl_win32.cpp
extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

Overlay::Overlay() : targetHwnd(nullptr), overlayHwnd(nullptr), width(0), height(0), m_pd3dDevice(nullptr), m_pd3dDeviceContext(nullptr), m_pSwapChain(nullptr), m_mainRenderTargetView(nullptr) {}

Overlay::~Overlay() {
    if (m_mainRenderTargetView) m_mainRenderTargetView->Release();
    if (m_pSwapChain) m_pSwapChain->Release();
    if (m_pd3dDeviceContext) m_pd3dDeviceContext->Release();
    if (m_pd3dDevice) m_pd3dDevice->Release();

    if (overlayHwnd) DestroyWindow(overlayHwnd);
}

LRESULT CALLBACK Overlay::WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, uMsg, wParam, lParam))
        return true;

    if (uMsg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        // We do not clear here to prevent flickering, we manage it in StartRender/EndRender
        EndPaint(hwnd, &ps);
        return 0;
    }
    else if (uMsg == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

bool Overlay::Setup(const std::string& targetWindowName) {
    // Ignore the target window and cover the entire primary monitor
    width = GetSystemMetrics(SM_CXSCREEN);
    height = GetSystemMetrics(SM_CYSCREEN);

    WNDCLASSEX wc = { 0 };
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.lpszClassName = "OverlayClass";
    RegisterClassEx(&wc);

    overlayHwnd = CreateWindowEx(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        wc.lpszClassName, "Overlay",
        WS_POPUP,
        0, 0, width, height,
        nullptr, nullptr, wc.hInstance, nullptr
    );

    if (!overlayHwnd) return false;

    SetLayeredWindowAttributes(overlayHwnd, RGB(0, 0, 0), 255, LWA_COLORKEY);
    ShowWindow(overlayHwnd, SW_SHOW);

    // Initialize DirectX 11 for ImGui
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = overlayHwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
    if (D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &m_pSwapChain, &m_pd3dDevice, &featureLevel, &m_pd3dDeviceContext) != S_OK)
        return false;

    ID3D11Texture2D* pBackBuffer;
    m_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    m_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &m_mainRenderTargetView);
    pBackBuffer->Release();

    return true;
}

void Overlay::SetClickThrough(bool clickable) {
    LONG style = GetWindowLong(overlayHwnd, GWL_EXSTYLE);
    if (clickable) {
        SetWindowLong(overlayHwnd, GWL_EXSTYLE, style & ~WS_EX_TRANSPARENT);
        SetForegroundWindow(overlayHwnd);
    } else {
        SetWindowLong(overlayHwnd, GWL_EXSTYLE, style | WS_EX_TRANSPARENT);
    }
}

void Overlay::StartRender() {
    float clear_color[4] = { 0.0f, 0.0f, 0.0f, 0.0f }; // Fully transparent clear
    m_pd3dDeviceContext->OMSetRenderTargets(1, &m_mainRenderTargetView, nullptr);
    m_pd3dDeviceContext->ClearRenderTargetView(m_mainRenderTargetView, clear_color);
}

void Overlay::EndRender() {
    m_pSwapChain->Present(1, 0); // Present swapchain with VSync

    // Process messages to keep window alive
    MSG msg;
    if (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
}
