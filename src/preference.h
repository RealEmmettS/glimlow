#pragma once
#include "scene.h"
#include <charconv>
#include <string>

namespace sf {
// Slot zero is Automatic. Persist names so a reordered gallery won't
// silently change a user's favorite.
constexpr Art styleAt(int slot) {
    return slot>0 && slot<=count ? Art(slot-1) : Art::Evolve;
}
constexpr std::string_view styleName(Art style) {
    return unsigned(style)<count ? names[int(style)] : "Automatic";
}
constexpr Art preferredStyle(std::string_view name) {
    for(int i=0;i<count;i++) if(name==names[i]) return Art(i);
    return Art::Evolve;
}
struct Palette {
    const char *name;
    float hue; // degrees around the color wheel
};
inline constexpr Palette palettes[]={
    {"Auto",0},{"Red",0},{"Orange",26},{"Gold",48},{"Green",133},{"Teal",170},
    {"Blue",214},{"Violet",265},{"Pink",329}
};
constexpr int paletteCount=int(std::size(palettes));
constexpr int chaosStep=5;
inline int snapChaos(double value) {
    return chaosStep*int(std::round(std::clamp(value,0.,100.)/chaosStep));
}
enum class Setting { Style, Color, Chaos, Rotation, Audio };
enum class AudioMode { Off, Ambient, Visualizer };
constexpr unsigned allStyles=(1u<<count)-1;

struct Preferences {
    Art style=Art::Evolve;
    int color=0;
    int chaos=50;
    bool shuffle=false;
    unsigned enabled=allStyles;
    // For the live settings callback only. Never written to the playback file.
    AudioMode audio=AudioMode::Off;
    bool operator==(const Preferences&) const = default;
    std::string encode() const {
        return std::string(styleName(style))+" "+palettes[color].name+" "+std::to_string(chaos)
            +(shuffle?" 1 ":" 0 ")+std::to_string(enabled);
    }
    static Preferences decode(std::string_view text) {
        if(text.size()>=64) return {};
        auto first=text.find(' '),last=text.rfind(' ');
        if(first==last) return {};
        bool shuffle=false;
        unsigned enabled=allStyles;
        // Before 2.2 the record ended after Chaos.
        auto split=text.find(' ',first+1);
        if(split!=last) {
            auto end=text.find(' ',split+1);
            if(end==std::string_view::npos || end+2!=last || (text[end+1]!='0' && text[end+1]!='1')) return {};
            shuffle=text[end+1]=='1';
            auto mask=text.substr(last+1);
            auto parsed=std::from_chars(mask.data(),mask.data()+mask.size(),enabled);
            if(parsed.ec!=std::errc{} || parsed.ptr!=mask.data()+mask.size() || !enabled || enabled>allStyles) return {};
            text=text.substr(0,end);
            last=split;
        }
        auto name=text.substr(first+1,last-first-1);
        auto number=text.substr(last+1);
        int level=0;
        auto result=std::from_chars(number.data(),number.data()+number.size(),level);
        if(result.ec!=std::errc{} || result.ptr!=number.data()+number.size() || level<0 || level>100) return {};
        for(int i=0;i<paletteCount;i++)
            if(name==palettes[i].name) return {preferredStyle(text.substr(0,first)),i,snapChaos(level),shuffle,enabled};
        return {};
    }
};
}
