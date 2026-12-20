#include "system_audio.h"
#include <windows.h>
#include <mmreg.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <ks.h>
#include <ksmedia.h>
#include <wrl/client.h>
#include <stop_token>
#include <thread>

namespace {
using Microsoft::WRL::ComPtr;

bool supported(const WAVEFORMATEX& format) {
    if(!format.nChannels || format.nSamplesPerSec<8000 || format.nSamplesPerSec>384000 ||
       format.nBlockAlign!=format.nChannels*(format.wBitsPerSample/8)) return false;
    WORD type=format.wFormatTag;
    if(type==WAVE_FORMAT_EXTENSIBLE) {
        if(format.cbSize<sizeof(WAVEFORMATEXTENSIBLE)-sizeof(WAVEFORMATEX)) return false;
        auto& sub=reinterpret_cast<const WAVEFORMATEXTENSIBLE&>(format).SubFormat;
        if(sub==KSDATAFORMAT_SUBTYPE_IEEE_FLOAT) type=WAVE_FORMAT_IEEE_FLOAT;
        else if(sub==KSDATAFORMAT_SUBTYPE_PCM) type=WAVE_FORMAT_PCM;
    }
    return (type==WAVE_FORMAT_IEEE_FLOAT && format.wBitsPerSample==32) ||
           (type==WAVE_FORMAT_PCM && format.wBitsPerSample==16);
}

void mix(const BYTE *data,UINT32 frames,const WAVEFORMATEX& format,sf::AudioMeter& meter) {
    for(UINT32 i=0;i<frames;++i) {
        float sum=0;
        if(data) {
            for(WORD c=0;c<format.nChannels;++c)
                sum+=format.wBitsPerSample==32 ? reinterpret_cast<const float*>(data)[c]
                                               : reinterpret_cast<const short*>(data)[c]/32768.f;
            data+=format.nBlockAlign;
        }
        meter.push(sum/format.nChannels,int(format.nSamplesPerSec));
    }
}

void consume(std::stop_token stop,HANDLE event,IAudioCaptureClient *capture,
             const WAVEFORMATEX& format,sf::AudioFeed& feed) {
    std::stop_callback wake(stop,[event]{SetEvent(event);});
    if(stop.stop_requested()) return;
    feed.state=sf::AudioState::Listening;
    while(!stop.stop_requested()) {
        // Probe periodically even during silence so disconnects surface.
        if(WaitForSingleObject(event,500)==WAIT_FAILED) break;
        while(!stop.stop_requested()) {
            BYTE *data=nullptr;
            UINT32 frames=0;
            DWORD flags=0;
            auto hr=capture->GetBuffer(&data,&frames,&flags,nullptr,nullptr);
            if(hr==AUDCLNT_S_BUFFER_EMPTY) break;
            if(FAILED(hr)) return;
            mix((flags&AUDCLNT_BUFFERFLAGS_SILENT)?nullptr:data,frames,format,feed.meter);
            if(FAILED(capture->ReleaseBuffer(frames))) return;
        }
    }
}

void listen(std::stop_token stop,sf::AudioFeed& feed) {
    std::unique_ptr<void,decltype(&CloseHandle)> event(CreateEventW(nullptr,FALSE,FALSE,nullptr),CloseHandle);
    ComPtr<IMMDeviceEnumerator> devices;
    ComPtr<IMMDevice> output;
    ComPtr<IAudioClient> client;
    ComPtr<IAudioCaptureClient> capture;
    if(!event || stop.stop_requested() ||
       FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,
                               IID_PPV_ARGS(devices.GetAddressOf()))) ||
       FAILED(devices->GetDefaultAudioEndpoint(eRender,eMultimedia,output.GetAddressOf())) ||
       stop.stop_requested() ||
       FAILED(output->Activate(__uuidof(IAudioClient),CLSCTX_INPROC_SERVER,nullptr,
                               reinterpret_cast<void**>(client.GetAddressOf())))) return;
    WAVEFORMATEX *raw=nullptr;
    if(FAILED(client->GetMixFormat(&raw))) return;
    std::unique_ptr<WAVEFORMATEX,decltype(&CoTaskMemFree)> format(raw,CoTaskMemFree);
    constexpr DWORD flags=AUDCLNT_STREAMFLAGS_LOOPBACK|AUDCLNT_STREAMFLAGS_EVENTCALLBACK;
    if(stop.stop_requested() || !format || !supported(*format) ||
       FAILED(client->Initialize(AUDCLNT_SHAREMODE_SHARED,flags,0,0,format.get(),nullptr)) ||
       FAILED(client->SetEventHandle(event.get())) ||
       FAILED(client->GetService(IID_PPV_ARGS(capture.GetAddressOf()))) ||
       stop.stop_requested() || FAILED(client->Start())) return;
    consume(stop,event.get(),capture.Get(),*format,feed);
    client->Stop();
}

struct Loopback final : sf::AudioStream {
    std::shared_ptr<sf::AudioFeed> feed;
    std::jthread worker;
    explicit Loopback(std::shared_ptr<sf::AudioFeed> source)
        : feed(source),worker([source](std::stop_token stop) {
            if(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))) {
                listen(stop,*source);
                CoUninitialize();
            }
            if(!stop.stop_requested()) source->state=sf::AudioState::Unavailable;
        }) {}
    ~Loopback() override {
        worker.request_stop();
        // Device activation is synchronous and can stall in a driver.
        // The worker owns its feed and checks cancellation before Start.
        if(feed->state==sf::AudioState::Starting) worker.detach();
    }
};
}

std::unique_ptr<sf::AudioStream> sf::captureOutput(std::shared_ptr<AudioFeed> feed) {
    return std::make_unique<Loopback>(std::move(feed));
}
