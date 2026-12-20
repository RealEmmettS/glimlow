#pragma once
#include <algorithm>
#include <cmath>
#include <numbers>
#include <array>
#include <string_view>

namespace sf {
enum class Art {
#define PRESET(name) name,
#include "presets.def"
#undef PRESET
    Mixed, Evolve
};
constexpr int count=int(Art::Mixed);
constexpr std::string_view names[]={
#define PRESET(name) #name,
#include "presets.def"
#undef PRESET
};
static_assert(count==15 && std::size(names)==count);
using Weights=std::array<float,count>;
struct Vec4 { float x,y,z,w; };
struct Frame {
    Vec4 view, camera, waves, flow, tint, accents, ui, mix, extra, theme;
    Vec4 groupA, groupB, groupC, motion, sound;
};

inline double ease(double f) {
    f = std::clamp(f, 0.0, 1.0);
    return f*f*(3.0-2.0*f);
}
inline float brightness(bool full, double idleSeconds) {
    return full ? float(1.0 - 0.78 * ease((idleSeconds-1200)/600)) : 1.f;
}
inline bool stayAwake(bool full, bool active, bool ac) {
    return full && active && ac;
}
struct Phase { long long index; float amount; };
inline Phase phase(double seconds, int screen) {
    // Each interval is six minutes of variation and three minutes of morphing.
    // A small long-period modulation changes the dwell without reversing time.
    double shifted=seconds+screen*471.23+37*std::sin(2*std::numbers::pi*std::fmod(seconds,2593.7)/2593.7);
    auto style=static_cast<long long>(shifted/540.);
    double u=(std::fmod(shifted,540.)-360)/180;
    return {style,float(ease(u))};
}
inline Frame frame(double seconds, int screen, float aspect, float light = 1, double chaos = 0) {
    // Keep the clocks in double precision and wrap each independently before conversion.
    auto detail=[=](double period) {
        return float(std::sin(2*std::numbers::pi*(std::fmod(seconds,period)/period+screen*.38196601125)));
    };
    seconds*=.62;
    auto angle = [=](double period) {
        return 2*std::numbers::pi*(std::fmod(seconds,period)/period+screen*0.38196601125);
    };
    auto wave = [&](double period, double offset=0.) {
        double phase=angle(period)+offset+screen*period*.013;
        // Higher complexity lives in the artwork, independent of camera movement.
        return float((1+.72*std::min(0.,chaos))*std::sin(phase));
    };
    double spin = angle(497.17) + .37*wave(179.8);
    double bend = .36 + .15*wave(156.34,.52);
    double turn = angle(274.48);
    return {
        {aspect, light, wave(129.13), wave(341.23,.8)},
        {float(std::cos(spin)),float(std::sin(spin)),.32f*wave(134.27,.34),.22f*wave(93.71,1.9)},
        {wave(85.4,.4),wave(107.18,1.7),wave(148.9,1.3),wave(261.17,3.4)},
        {float(std::cos(bend)),float(std::sin(bend)),float(std::cos(turn)),float(std::sin(turn))},
        {.5f+.5f*wave(228.76,-1.05),.5f+.5f*wave(308.19,.8),.5f+.5f*wave(412.23),wave(75.71)},
        {wave(189.32,1.6),wave(117.87,3.2),wave(368.15,2.5),wave(78.39,.8)},
        {},{},{},{},{},{},{},{float(chaos),detail(32),detail(19),detail(11)},{}
    };
}
// Limit total shading cost at high DPI while preserving the physical aspect ratio.
struct Size { unsigned w,h; };
inline Size resolution(unsigned w, unsigned h, float scale) {
    double s=std::min(1.,std::sqrt(2073600.0 / (double(w)*h)))*scale;
    return {std::max(1u,unsigned(w*s+.5)), std::max(1u,unsigned(h*s+.5))};
}
} // namespace sf
