#include "journey.h"
#include "update.h"
#include <cassert>
#include <numeric>
#include <limits>
#include <fstream>
#include <cstdio>
using namespace sf;
int main(int argc,char **argv) {
    if(argc==5) {
        std::ifstream input(argv[1]);
        auto manifest=std::string(std::istreambuf_iterator<char>(input),{});
        auto offer=update::check(manifest,argv[2],"2.0.0");
        assert(offer.newer==(std::string(argv[4])=="update"));
        assert(offer.url==update::base+"download/v2.0.1/"+argv[2]);
        assert(offer.sha==argv[3]);
        return 0;
    }
    assert(brightness(true,1200)==1 && brightness(false,86400)==1);
    assert(std::abs(brightness(true,1500)-.61)<.001 && std::abs(brightness(true,1800)-.22)<.001);
    for(int bits=0;bits<8;bits++) assert(stayAwake(bits&1,bits&2,bits&4)==(bits==7));
    assert(resolution(3840,2160,1).w==1920 && resolution(600,800,1).h==800);
    Quality q;
    for(int n=0;n<60;n++) q.sample(14);
    assert(q.scale<1);
    for(int n=0;n<550;n++) q.sample(2);
    assert(q.scale==1);
    std::string sha(64,'a');
    auto list="2.0.10 mac.pkg 2.0.10 "+sha+"\n2.0.10 win.msi 2.0.2 "+sha+"\n";
    assert(update::check(list,"mac.pkg","2.0.9").newer);
    auto reused=update::check(list,"win.msi","2.0.2");
    assert(!reused.newer && reused.url==update::base+"download/v2.0.10/win.msi" && reused.sha==sha);
    assert(update::check(list,"win.msi","2.0.1").newer);
    assert(update::hex(std::array<unsigned char,32>{}.data())==std::string(64,'0'));
    assert(!update::check(list,"mac.pkg","2.1.0").newer);
    for(auto bad:{list+list,std::string(""),"2.0.x mac.pkg 2.0.0 "+sha,"2.0.0 mac.pkg 2.0.1 "+sha,
                  "2.0.1 mac.pkg 1.0.0 "+sha,list+"2.0.11 alien 2.0.11 "+sha,std::string("2.0.0 mac.pkg 2.0.0 bad"),"../1.0.0 mac.pkg 1.0.0 "+sha}){
        bool caught=false;
        try{update::check(bad,"mac.pkg","1.0.0");}catch(const std::runtime_error&){caught=true;}
        assert(caught);
    }
    for(auto invalid:{"","Automatic","Mixed","1","Abyss!","prism","Prism "})
        assert(preferredStyle(invalid)==Art::Evolve);
    assert(preferredStyle(std::string_view("Prism\0",6))==Art::Evolve);
    for(int slot=0;slot<=count;slot++) {
        auto saved=styleAt(slot);
        assert(saved==choiceForKey('0'+slot) && preferredStyle(styleName(saved))==saved);
        for(int screen:{0,1,3}) {
            Journey live({saved});
            for(double t:{0.,.5,2.6,450.,1080.,5400.,86400.}) {
                auto data=frame(t,screen,1);
                if(!slot) assert(live.weights(t,screen)==automatic(t,screen));
                else assert(live.prepare(data,t,screen)==saved && live.weights(t,screen)[slot-1]==1);
            }
            live.select(0,screen,live.next(0));
            live.select(.5,screen,Art::Evolve);
            assert(live.weights(4,screen)==automatic(4,screen));
            Journey restarted(Preferences::decode(Preferences{saved}.encode()));
            assert(restarted.target==saved);
        }
    }
    for(auto invalid:{"","Prism","Echo Gold 101","Abyss Blue -1","Bloom Gray 2","Silk Auto 50x"})
        assert(Preferences::decode(invalid)==Preferences{});
    for(int i=0;i<=100;i++) {
        int snapped=snapChaos(i);
        assert(snapped%5==0 && std::abs(snapped-i)<=2);
        assert(Preferences::decode("Silk Blue "+std::to_string(i)).chaos==snapped);
    }
    assert(snapChaos(2.49)==0 && snapChaos(2.5)==5 && snapChaos(99.9)==100);
    for(int color=0;color<paletteCount;color++) for(int level:{0,50,100}) {
        Preferences p{Art::Prism,color,level};
        assert(Preferences::decode(p.encode())==p);
        Journey j(p);
        auto f=j.appearance.render(0,1,1);
        assert(f.theme.y==(color!=0) && f.theme.x==palettes[color].hue/360.f);
        assert(std::abs(j.appearance.artTime(10)-(level==50?10.:level?40.:1.5))<1e-6);
        j.select(10,1,Art::Echo);
        j.apply(11,1,p,Setting::Color);
        j.apply(12,1,p,Setting::Chaos);
        assert(j.target==Art::Echo && j.weights(13,1)[int(Art::Echo)]==1);
        j.apply(14,1,p,Setting::Style);
        assert(j.target==Art::Prism && j.weights(17,1)[int(Art::Prism)]==1);
    }
    Journey interrupted;
    for(int i=0;i<100;i++) {
        double t=86400+i*.057;
        auto before=interrupted.appearance.render(t,1,1);
        Preferences p{Art::Silk,i%paletteCount,i%2?0:100};
        interrupted.apply(t,1,p,Setting::Color);
        interrupted.apply(t,1,p,Setting::Chaos);
        auto after=interrupted.appearance.render(t,1,1);
        assert(std::abs(before.waves.x-after.waves.x)<1e-5);
        assert(std::abs(before.camera.x-after.camera.x)<1e-5);
        assert(before.theme.y==after.theme.y);
        assert(!before.theme.y || before.theme.x==after.theme.x);
        assert(interrupted.weights(t,1)==automatic(t,1));
    }
    Journey a,b;
    for(int n=0;n<2000;n++) {
        double t=n*.17;
        auto old=a.weights(t,0),second=b.weights(t,1);
        auto choice=a.next(t);
        assert(int(choice)==(n+1)%count);
        a.select(t,0,choice);b.select(t,1,choice);
        // ARM may contract a multiply-add in just one of the two inlined evaluations.
        constexpr float tolerance=2*std::numeric_limits<float>::epsilon();
        for(int i=0;i<count;i++) {
            assert(std::abs(a.weights(t,0)[i]-old[i])<=tolerance);
            assert(std::abs(b.weights(t,1)[i]-second[i])<=tolerance);
        }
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
