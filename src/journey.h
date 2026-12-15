#pragma once
#include "scene.h"
namespace sf {
// Each display retains at most one in-flight shuffle. Sample the current equation
// when interrupted so repeated presses never require a chain of saved frames.
class Journey {
    using Weights=std::array<float,3>;
    static constexpr double duration=2.6;
    double started=-1,offset=0;
    Weights source{};
    Phase scheduled(double t,int screen,Art choice) const {
        if(choice!=Art::Evolve) return {choice,0};
        return started<0?phase(t,screen):phase(t-started+offset,0);
    }
public:
    Weights weights(double t,int screen,Art choice) const {
        auto stage=scheduled(t,screen,choice);
        Weights w{};
        int index=int(stage.art)%3;
        w[index]=1-stage.amount;
        w[(index+1)%3]=stage.amount;
        if(started>=0 && t-started<duration) {
            float u=float(ease((t-started)/duration));
            for(int i=0;i<3;++i) w[i]=std::lerp(source[i],w[i],u);
        }
        return w;
    }
    int shuffle(double t,int screen,Art choice,std::mt19937& gen,int previous) {
        source=weights(t,screen,choice);
        int current=int(std::max_element(source.begin(),source.end())-source.begin());
        int target=(current+std::uniform_int_distribution<int>(1,2)(gen))%3;
        if(target==previous) target=3-current-target;
        started=t;
        offset=target*540.+std::uniform_real_distribution<double>(45,200)(gen);
        return target;
    }
    Art apply(Frame& data,double t,int screen,Art choice) const {
        if(started>=0 && t-started<duration) {
            auto w=weights(t,screen,choice);
            data.mix={w[0],w[1],w[2],0};
            return Art::Mixed;
        }
        auto stage=scheduled(t,screen,choice);
        data.mix.x=stage.amount;
        return stage.art;
    }
};
} // namespace sf
