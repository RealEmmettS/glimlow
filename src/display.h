#pragma once
#include "renderer.h"
#include "journey.h"

namespace sf {
class Display {
    ComPtr<IDXGISwapChain1> chain;
    ComPtr<ID3D11RenderTargetView> target;
    Size size{};
public:
    HWND hwnd;
    Journey journey;
    explicit Display(HWND handle) : hwnd(handle) {}
    void prepare(Renderer& r, Size s) {
        if (target && size.w==s.w && size.h==s.h) return;
        if (!chain) {
            DXGI_SWAP_CHAIN_DESC1 desc{};
            desc.Width=s.w;desc.Height=s.h;
            desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
            desc.SampleDesc.Count=1;
            desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
            desc.BufferCount=2;
            desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
            desc.Scaling=DXGI_SCALING_STRETCH;
            check(r.factory->CreateSwapChainForHwnd(r.device.Get(),hwnd,&desc,nullptr,nullptr,&chain),
                  "Cannot create display surface");
            r.factory->MakeWindowAssociation(hwnd,DXGI_MWA_NO_ALT_ENTER);
        } else {
            target.Reset();
            check(chain->ResizeBuffers(0,s.w,s.h,DXGI_FORMAT_UNKNOWN,0),"Cannot resize display surface");
        }
        ComPtr<ID3D11Texture2D> back;
        check(chain->GetBuffer(0,IID_PPV_ARGS(&back)),"Cannot access display surface");
        check(r.device->CreateRenderTargetView(back.Get(),nullptr,&target),"Cannot draw on display");
        size=s;
    }
    void draw(Renderer& r,const Frame& data, Art art) {
        r.draw(target.Get(),size,data,art);
    }
    void present() {
        // The message loop paces all outputs together. A busy secondary must not block the others.
        HRESULT hr=chain->Present(1,DXGI_PRESENT_DO_NOT_WAIT);
        if(hr!=DXGI_ERROR_WAS_STILL_DRAWING) check(hr,"Cannot present frame");
    }
    void release() {
        target.Reset();
        chain.Reset();
    }
};
} // namespace sf
