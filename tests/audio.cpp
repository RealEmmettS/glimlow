#include "system_audio.h"
#include <cassert>
#include <cstdio>
using namespace sf;
namespace sf {
int streams=0;
std::shared_ptr<AudioFeed> activeFeed;
struct FakeStream final : AudioStream {
    FakeStream(){++streams;}
    ~FakeStream(){--streams;}
};
std::unique_ptr<AudioStream> captureOutput(std::shared_ptr<AudioFeed> feed) {
    activeFeed=feed;
    return std::make_unique<FakeStream>();
}
}
int main() {
    assert(streams==0 && systemAudio.selected()==AudioMode::Off);
    Preferences settings;
    settings.audio=AudioMode::Visualizer;
    assert(Preferences::decode(settings.encode()).audio==AudioMode::Off);
    systemAudio.select(AudioMode::Ambient);
    assert(streams==1 && systemAudio.starting());
    auto pending=activeFeed;
    systemAudio.stop();
    pending->state=AudioState::Listening;
    assert(!streams && systemAudio.selected()==AudioMode::Off);
    systemAudio.select(AudioMode::Visualizer);
    activeFeed->state=AudioState::Unavailable;
    assert(systemAudio.failed() && systemAudio.sample().x==0);
    systemAudio.select(AudioMode::Ambient);
    assert(!systemAudio.failed() && streams==1);
    activeFeed->state=AudioState::Listening;
    for(int i=0;i<4800;i++)activeFeed->meter.push(.1f,48000);
    auto level=systemAudio.sample().x;
    systemAudio.select(AudioMode::Visualizer);
    assert(streams==1 && level>0 && systemAudio.sample().x>level);
    systemAudio.select(AudioMode::Off);
    assert(!streams && systemAudio.sample().x==0);
    for(int rate:{44100,48000,96000}) for(int band=0;band<3;++band) {
        AudioMeter meter;
        auto now=AudioMeter::Clock::now();
        auto muted=meter.read(AudioMode::Visualizer,now);
        assert(muted.x==0 && muted.y==0 && muted.z==0 && muted.w==0);
        int hz=std::array{65,780,9000}[band];
        for(int n=0;n<rate/5;n++)
            meter.push(.22f*float(std::sin(n*2*std::numbers::pi*hz/rate)),rate);
        now=AudioMeter::Clock::now();
        auto strong=meter.read(AudioMode::Visualizer,now);
        auto soft=meter.read(AudioMode::Ambient,now);
        auto off=meter.read(AudioMode::Off,now);
        std::array levels{strong.x,strong.y,strong.z};
        assert(levels[band]>.4f && levels[band]<=1 && strong.w>0);
        assert(levels[band]>levels[(band+1)%3] && levels[band]>levels[(band+2)%3]);
        assert(soft.x+soft.y+soft.z>0 && soft.x+soft.y+soft.z<.35f*(strong.x+strong.y+strong.z));
        assert(off.x==0 && off.y==0 && off.z==0 && off.w==0);
        auto stale=meter.read(AudioMode::Visualizer,now+std::chrono::seconds(2));
        assert(stale.x+stale.y+stale.z+stale.w==0);
        meter.push(NAN,rate);
        for(int n=0;n<2*rate;n++) meter.push(0,rate);
        auto silent=meter.read(AudioMode::Visualizer);
        assert(silent.x+silent.y+silent.z+silent.w<.001f);
    }
    puts("PASS: three bands, sample rates, attacks, mode scaling, no signal and silence");
}
