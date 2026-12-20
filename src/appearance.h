#pragma once
#include "preference.h"

namespace sf {
// Color and motion are independent of the session's preset and its evolution clock.
struct Appearance {
    double changed=-2, adjusted=0, offset=0;
    float hue=0, shift=0, strength=0, target=0;
    double from=0, to=0, initialRate=0;
    static double rate(double x) {return x<0?.85*x:.18*x;}
    explicit Appearance(Preferences p={}):hue(palettes[p.color].hue/360.f),
        strength(p.color?1.f:0.f),target(strength),from((p.chaos-50)/50.),to(from),initialRate(rate(from)) {}

    Vec4 palette(double t) const {
        float u=float(ease((t-changed)/1.2));
        return {hue+shift*u,strength+(target-strength)*u,0,0};
    }
    void color(double t,int index) {
        auto now=palette(t);
        float next=palettes[index].hue/360.f;
        hue=now.y>0 ? now.x : next;
        // Take the shorter path across the red boundary. Fade Auto without spinning.
        shift=index?std::remainder(next-hue,1.f):0.f;
        strength=now.y; target=index?1.f:0.f; changed=t;
    }

    // Integrate the rate ramp so dragging the slider never jumps to a
    // different point in a long-running animation, even after hours.
    double level(double t) const {
        return from+(to-from)*ease((t-adjusted)/.8);
    }
    double artTime(double t) const {
        double dt=t-adjusted,u=std::clamp(dt/.8,0.,1.);
        double ramp=.8*u*u*u*(1-.5*u)+std::max(0.,dt-.8);
        return t+offset+dt*initialRate+ramp*(rate(to)-initialRate);
    }
    void chaos(double t,int value) {
        offset=artTime(t)-t;
        // A reversal partway across 50 must start at the actual instantaneous
        // rate, which can differ from rate(level(t)) across the two slopes.
        initialRate+=(rate(to)-initialRate)*ease((t-adjusted)/.8);
        from=level(t);to=(value-50)/50.;adjusted=t;
    }
    Frame render(double t,int screen,float aspect,float light=1) const {
        auto f=frame(artTime(t),screen,aspect,light,level(t));
        f.theme=palette(t);
        return f;
    }
};
}
