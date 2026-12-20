#pragma once
#include "appearance.h"
#include <chrono>
#include <random>

namespace sf {
constexpr double duration=2.6;
struct Rotation {
    unsigned seed;
    bool shuffle=false;
    int size=0;
    std::array<int,count> included{};
    explicit Rotation(Preferences p={},unsigned value=0):seed(value) {
        configure(p);
    }
    void configure(Preferences p) {
        shuffle=p.shuffle;
        size=0;
        for(int i=0;i<count;i++) if(p.enabled&(1u<<i)) included[size++]=i;
        if(!size) included[size++]=0;
    }
    // Reconstruct any cycle from its index so previews, multiple displays
    // and interrupted fades can sample the same order without consuming it.
    auto order(unsigned cycle) const {
        auto result=included;
        std::minstd_rand random(seed+cycle*0x9e3779b9u);
        std::shuffle(result.begin(),result.begin()+size,random);
        return result;
    }
    int at(long long slot) const {
        int pos=int(slot%size);
        if(!shuffle || size==1) return included[pos];
        unsigned cycle=size==2 ? 0 : unsigned(slot/size);
        auto list=order(cycle);
        // Swapping the first two never changes the preceding cycle's tail.
        if(cycle && pos<2 && list[0]==order(cycle-1)[size-1]) std::swap(list[0],list[1]);
        return list[pos];
    }
    Weights sample(double time,int screen) const {
        auto [index,amount]=phase(time,screen);
        Weights weights{};
        weights[at(index)]=1-amount;
        weights[at(index+1)]+=amount;
        return weights;
    }
};
inline Weights automatic(double time,int screen) {
    return Rotation{}.sample(time,screen);
}
inline int dominant(const Weights& w) {
    return int(std::max_element(w.begin(),w.end())-w.begin());
}
inline Art setWeights(Frame& f,const Weights& w) {
    f.mix={w[0],w[1],w[2],0};
    f.extra={w[3],w[4],w[5],0};
    f.groupA={w[6],w[7],w[8],0};
    f.groupB={w[9],w[10],w[11],0};
    f.groupC={w[12],w[13],w[14],0};
    int index=dominant(w);
    return w[index]==1 ? Art(index) : Art::Mixed;
}
static_assert(sizeof(Frame)==15*16);

// A single bounded history per display. Sampling before changing the target
// makes rapid key presses continuous, even halfway through an automatic morph.
struct Journey {
    double started=-duration;
    Weights source{};
    Art target;
    // Startup has no previous frame to blend from. Only live changes use select().
    Appearance appearance;
    Rotation rotation;
    explicit Journey(Preferences initial={},unsigned seed=unsigned(std::chrono::high_resolution_clock::now().time_since_epoch().count()))
        :target(initial.style),appearance(initial),rotation(initial,seed) {}
    void apply(double t,int screen,Preferences p,Setting setting) {
        if(setting==Setting::Rotation) {
            if(target==Art::Evolve) select(t,screen,Art::Evolve);
            rotation.configure(p);
        }
        if(setting==Setting::Style) select(t,screen,p.style);
        if(setting==Setting::Color) appearance.color(t,p.color);
        if(setting==Setting::Chaos) appearance.chaos(t,p.chaos);
    }
    Weights weights(double t,int screen) const {
        Weights w{};
        if(target==Art::Evolve) w=rotation.sample(t,screen);
        else w[int(target)]=1;
        if(t-started<duration) {
            float u=float(ease((t-started)/duration));
            for(int i=0;i<count;i++) w[i]=source[i]*(1-u)+w[i]*u;
        }
        return w;
    }
    Art next(double t) const {
        int index=target==Art::Evolve ? dominant(weights(t,0)) : int(target);
        return Art((index+1)%count);
    }
    void select(double t,int screen,Art choice) {
        source=weights(t,screen);
        target=choice;
        started=t;
    }
    Art prepare(Frame& data,double t,int screen) const {
        return setWeights(data,weights(t,screen));
    }
};

struct Quality {
    float scale=1;
    double average=0;
    int slow=0,fast=0;
    void sample(double ms) {
        if(!(ms>0) || !std::isfinite(ms)) return;
        average=average?average*.94+ms*.06:ms;
        slow=average>8?slow+1:0;
        fast=average<3.8?fast+1:0;
        if(slow>=60 && scale>.36f) {
            scale=std::max(.36f,scale*.82f);slow=0;
        } else if(fast>=450 && scale<1) {
            scale=std::min(1.f,scale/.82f);fast=0;
        }
    }
};

inline bool presetKey(int key) {return key>='0' && key<='9';}
inline Art choiceForKey(int key) {return styleAt(key-'0');}
inline float idleLight(bool full,double now,double lastInput) {
    return brightness(full,std::max(0.,now-lastInput));
}
} // namespace sf
