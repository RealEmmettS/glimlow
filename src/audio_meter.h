#pragma once
#include "preference.h"
#include <atomic>
#include <chrono>

namespace sf {
// One capture writer, any number of render readers. Only four normalized
// envelopes and their freshness cross the boundary. No PCM queue or I/O.
class AudioMeter {
public:
    using Clock=std::chrono::steady_clock;
private:
    std::atomic<float> levels[4]{};
    std::atomic<Clock::rep> updated{};
    int rate=0, window=0, used=0;
    float bass=0, body=0, low=0, high=0, previous=0;
    float squares[3]{}, response[4]{};
public:
    void push(float sample,int sampleRate) noexcept {
        if(sampleRate<8000 || sampleRate>384000) return;
        if(rate!=sampleRate) {
            rate=sampleRate;
            window=rate/100;
            low=1-std::exp(-2*std::numbers::pi_v<float>*180/rate);
            high=1-std::exp(-2*std::numbers::pi_v<float>*2700/rate);
        }
        sample=std::isfinite(sample)?std::clamp(sample,-1.f,1.f):0;
        bass+=low*(sample-bass);
        body+=high*(sample-body);
        float bands[]={bass,body-bass,sample-body};
        for(int i=0;i<3;++i) squares[i]+=bands[i]*bands[i];
        if(++used<window) return;
        float energy=0;
        for(int i=0;i<3;++i) {
            float rms=std::sqrt(squares[i]/used);
            squares[i]=0;
            float value=1-std::exp(-9*std::max(0.f,rms-.001f));
            energy+=value;
            response[i]+=(value-response[i])*(value>response[i]?.34f:.057f);
        }
        used=0;
        // Fast positive changes trigger a brief accent. A held note settles.
        response[3]=std::max(response[3]*.89f,std::clamp((energy-previous)*1.6f,0.f,1.f));
        previous=energy;
        for(int i=0;i<4;++i) levels[i].store(response[i],std::memory_order_relaxed);
        updated.store(Clock::now().time_since_epoch().count(),std::memory_order_release);
    }
    Vec4 read(AudioMode mode,Clock::time_point now=Clock::now()) const noexcept {
        auto stamp=updated.load(std::memory_order_acquire);
        if(mode==AudioMode::Off || !stamp) return {};
        double age=std::chrono::duration<double>(now.time_since_epoch()-Clock::duration(stamp)).count();
        float gain=float(1-ease((age-.08)/.55))*(mode==AudioMode::Ambient?.22f:1.f);
        auto get=[&](int i){return levels[i].load(std::memory_order_relaxed)*gain;};
        return {get(0),get(1),get(2),get(3)};
    }
};
} // namespace sf
