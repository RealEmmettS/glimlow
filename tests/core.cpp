#include "journey.h"
#include <cassert>
#include <numeric>
#include <cstdio>
using namespace sf;
int main() {
    assert(brightness(true,1200)==1 && brightness(false,86400)==1);
    assert(std::abs(brightness(true,1500)-.61)<.001 && std::abs(brightness(true,1800)-.22)<.001);
    for(int bits=0;bits<8;bits++) assert(stayAwake(bits&1,bits&2,bits&4)==(bits==7));
    assert(resolution(3840,2160,1).w==1920 && resolution(600,800,1).h==800);
    Quality q;
    for(int n=0;n<60;n++) q.sample(14);
    assert(q.scale<1);
    for(int n=0;n<550;n++) q.sample(2);
    assert(q.scale==1);
    Journey a,b;
    for(int n=0;n<2000;n++) {
        double t=n*.17;
        auto old=a.weights(t,0),second=b.weights(t,1);
        auto choice=a.next(t);
        assert(int(choice)==(n+1)%count);
        a.select(t,0,choice);b.select(t,1,choice);
        assert(a.weights(t,0)==old && b.weights(t,1)==second);
        assert(a.weights(t+duration,0)[int(choice)]>.9999);
        assert(b.weights(t+duration,1)[int(choice)]>.9999);
        assert(std::abs(std::accumulate(old.begin(),old.end(),0.)-1)<1e-5);
    }
    a.select(400,0,Art::Evolve);
    assert(a.weights(410,0)==automatic(410,0));
    for(int i=0;i<count;i++) assert(dominant(automatic(i*540.+135,0))==i);
    for(int n=0;n<=86400;++n) {
        auto u=automatic(n*5.,0),v=automatic(n*5.+1./30,0);
        for(int i=0;i<count;i++) assert(std::abs(u[i]-v[i])<.001);
    }
    for(double t:{0.,86399.99,31557600.,3155760000.}) {
        auto f=frame(t,0,1),g=frame(t+1./30,0,1),h=frame(t,1,1);
        assert(std::hypot(f.camera.x-g.camera.x,f.camera.y-g.camera.y)<.01);
        assert(f.waves.x!=g.waves.x && f.camera.x!=h.camera.x);
    }
    puts("PASS: all presets, rapid cycling, two displays, long clocks, power, dimming, quality");
}
