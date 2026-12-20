#pragma once
#include "journey.h"
#include <optional>

namespace sf {
// Use logical pixels, positive toward later pages. A wheel detent is one page.
// Some drivers deliver a stream of small deltas without begin/end events.
struct GalleryScroll {
    static constexpr double threshold=32;
    double x=0,y=0,last=0;
    bool turned=false,vertical=false;
    void reset() { *this={}; }
    int move(double dx,double dy,double seconds,bool phased) {
        if(!phased && (seconds-last>.22 || seconds<last)) reset();
        last=seconds;
        if(turned || vertical) return 0;
        x+=dx;
        y+=std::abs(dy);
        if(y>=8 && y>=std::abs(x)) vertical=true;
        if(vertical || std::abs(x)<threshold || std::abs(x)<1.4*y) return 0;
        turned=true;
        return x>0?1:-1;
    }
    bool horizontal() const { return turned || (!vertical && std::abs(x)>1.4*y); }
};

// Editing the list previews Automatic, even when a saved favorite pauses it.
inline Preferences previewChoice(Preferences saved,bool editing) {
    if(editing) saved.style=Art::Evolve;
    return saved;
}

// Borrow the full-screen renderer. A temporary keyboard selection and even
// an interrupted blend must resume at the same point when Settings returns.
struct SettingsPreview {
    std::optional<Journey> previous;
    double pausedAt=0;
    bool active() const { return previous.has_value(); }
    void begin(Journey& scene,double& elapsed,Preferences choice) {
        if(active()) return;
        previous=scene;
        pausedAt=elapsed;
        scene=Journey(choice);
        elapsed=0;
    }
    void end(Journey& scene,double& elapsed) {
        if(!active()) return;
        scene=*previous;
        elapsed=pausedAt;
        previous.reset();
    }
};
} // namespace sf
