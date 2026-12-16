#include "renderer.h"
#include "Vertex.h"
#include "Silk.h"
#include "Prism.h"
#include "Abyss.h"
#include "Bloom.h"
#include "Ember.h"
#include "Echo.h"
#include "Mixed.h"
#include <cstring>

namespace sf {
Renderer::Renderer(bool software) {
    check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"Cannot initialize DXGI");
    ComPtr<IDXGIFactory6> modern;
    factory.As(&modern);
    if(software) {
        check(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,
                                &device,nullptr,&ctx),"Cannot create WARP test device");
        name=L"WARP";
    }
    for (UINT i=0;!software;++i) {
        ComPtr<IDXGIAdapter1> a;
        HRESULT hr = modern ? modern->EnumAdapterByGpuPreference(i,DXGI_GPU_PREFERENCE_MINIMUM_POWER,IID_PPV_ARGS(&a))
                            : factory->EnumAdapters1(i,&a);
        if (FAILED(hr)) break;
        DXGI_ADAPTER_DESC1 desc{};
        if (FAILED(a->GetDesc1(&desc)) || (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) continue;
        D3D_FEATURE_LEVEL levels[]={ D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
        if (SUCCEEDED(D3D11CreateDevice(a.Get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,0,levels,3,
                                       D3D11_SDK_VERSION,&device,nullptr,&ctx))) {
            name=desc.Description;
            break;
        }
    }
    if (!device) throw GraphicsError(E_FAIL,"Glimlow requires a Direct3D 11 graphics driver (feature level 10 or newer).");
    check(device->CreateVertexShader(VertexCode,sizeof VertexCode,nullptr,&vertex),"Cannot load vertex shader");
    check(device->CreatePixelShader(SilkCode,sizeof SilkCode,nullptr,&pixel[0]),"Cannot load Silk");
    check(device->CreatePixelShader(PrismCode,sizeof PrismCode,nullptr,&pixel[1]),"Cannot load Prism");
    check(device->CreatePixelShader(AbyssCode,sizeof AbyssCode,nullptr,&pixel[2]),"Cannot load Abyss");
    check(device->CreatePixelShader(BloomCode,sizeof BloomCode,nullptr,&pixel[3]),"Cannot load Bloom");
    check(device->CreatePixelShader(EmberCode,sizeof EmberCode,nullptr,&pixel[4]),"Cannot load Ember");
    check(device->CreatePixelShader(EchoCode,sizeof EchoCode,nullptr,&pixel[5]),"Cannot load Echo");
    check(device->CreatePixelShader(MixedCode,sizeof MixedCode,nullptr,&pixel[6]),"Cannot load transition shader");
    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth=sizeof(Frame);
    desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    desc.Usage=D3D11_USAGE_DYNAMIC;
    desc.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
    check(device->CreateBuffer(&desc,nullptr,&buffer),"Cannot create frame buffer");
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(vertex.Get(),nullptr,0);
    ctx->PSSetConstantBuffers(0,1,buffer.GetAddressOf());
}
void Renderer::draw(ID3D11RenderTargetView* target, Size size, const Frame& data, Art art) {
    D3D11_MAPPED_SUBRESOURCE map{};
    check(ctx->Map(buffer.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&map),"Cannot update frame");
    std::memcpy(map.pData,&data,sizeof(data));
    ctx->Unmap(buffer.Get(),0);
    D3D11_VIEWPORT vp{0,0,float(size.w),float(size.h),0,1};
    ctx->RSSetViewports(1,&vp);
    ctx->OMSetRenderTargets(1,&target,nullptr);
    ctx->PSSetShader(pixel[int(art)].Get(),nullptr,0);
    ctx->Draw(3,0);
    ctx->OMSetRenderTargets(0,nullptr,nullptr);
}
Timing::Timing(Renderer& r) {
    D3D11_QUERY_DESC range{D3D11_QUERY_TIMESTAMP_DISJOINT,0},stamp{D3D11_QUERY_TIMESTAMP,0};
    for (auto& q:data) {
        if (FAILED(r.device->CreateQuery(&range,&q.range)) ||
            FAILED(r.device->CreateQuery(&stamp,&q.start)) ||
            FAILED(r.device->CreateQuery(&stamp,&q.stop))) {enabled=false;break;}
    }
}
void Timing::begin(Renderer& r) {
    measuring=enabled && write-read<std::size(data);
    if (measuring) {
        auto& q=data[write%std::size(data)];
        r.ctx->Begin(q.range.Get());
        r.ctx->End(q.start.Get());
    }
}
void Timing::end(Renderer& r) {
    if (measuring) {
        auto& q=data[write++%std::size(data)];
        r.ctx->End(q.stop.Get());
        r.ctx->End(q.range.Get());
    }
}
double Timing::result(Renderer& r) {
    if (read==write) return 0;
    auto& q=data[read%std::size(data)];
    D3D11_QUERY_DATA_TIMESTAMP_DISJOINT d{};
    UINT64 a{}, b{};
    constexpr UINT flags=D3D11_ASYNC_GETDATA_DONOTFLUSH;
    if (r.ctx->GetData(q.range.Get(),&d,sizeof d,flags)!=S_OK ||
        r.ctx->GetData(q.start.Get(),&a,sizeof a,flags)!=S_OK ||
        r.ctx->GetData(q.stop.Get(),&b,sizeof b,flags)!=S_OK) return 0;
    ++read;
    return (!d.Disjoint && d.Frequency && b>=a) ? (b-a)*1000.0/d.Frequency : 0;
}
} // namespace sf
