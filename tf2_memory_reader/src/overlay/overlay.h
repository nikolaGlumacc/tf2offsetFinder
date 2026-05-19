#pragma once
#include <windows.h>
#include <d3d11.h>
#include <string>

class Overlay {
private:
    HWND targetHwnd;
    HWND overlayHwnd;
    int width;
    int height;
    
    // DirectX 11 members
    ID3D11Device* m_pd3dDevice = nullptr;
    ID3D11DeviceContext* m_pd3dDeviceContext = nullptr;
    IDXGISwapChain* m_pSwapChain = nullptr;
    ID3D11RenderTargetView* m_mainRenderTargetView = nullptr;

    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

public:
    HWND GetHwnd() const { return overlayHwnd; }
    ID3D11Device* GetDevice() const { return m_pd3dDevice; }
    ID3D11DeviceContext* GetDeviceContext() const { return m_pd3dDeviceContext; }

    Overlay();
    ~Overlay();

    bool Setup(const std::string& targetWindowName);
    void SetClickThrough(bool clickable);
    void StartRender();
    void EndRender();

    int GetWidth() const { return width; }
    int GetHeight() const { return height; }
};
