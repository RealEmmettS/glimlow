#pragma once
#include "scene.h"
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <string>
#include <stdexcept>

namespace sf {
using Microsoft::WRL::ComPtr;
struct GraphicsError : std::runtime_error {
    HRESULT hr;
    explicit GraphicsError(HRESULT code, const char* what) : std::runtime_error(what),hr(code) {}
};
inline void check(HRESULT hr, const char* what) {
    if (FAILED(hr)) throw GraphicsError(hr,what);
}
class Renderer {
    ComPtr<ID3D11VertexShader> vertex;
    ComPtr<ID3D11PixelShader> pixel[count+1];
    ComPtr<ID3D11Buffer> buffer;
public:
    ComPtr<IDXGIFactory2> factory;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> ctx;
    std::wstring name;
    explicit Renderer(bool software=false);
    void draw(ID3D11RenderTargetView* target, Size size, const Frame& data, Art art);
};

// Poll old timestamp queries, never wait for the GPU on the presentation thread.
class Timing {
    struct Sample {
        ComPtr<ID3D11Query> start,stop,range;
    } data[8];
    unsigned write=0,read=0;
    bool enabled=true, measuring=false;
public:
    explicit Timing(Renderer&);
    void begin(Renderer&);
    void end(Renderer&);
    double result(Renderer&);
};
} // namespace sf
