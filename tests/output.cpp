// CI harness for an isolated PulseAudio server with only a null sink.
#include "system_audio.h"
#include <cstdlib>
#include <thread>
#include <cstdio>
int main(int argc,char **argv) {
    using namespace sf;
    using namespace std::chrono_literals;
    const char *server=std::getenv("PULSE_SERVER");
    if(!server || !std::string_view(server).starts_with("unix:/tmp/glimlow-test.")) return 2;
    if(argc==2 && std::string_view(argv[1])=="--stalled") {
        systemAudio.select(AudioMode::Ambient);
        std::this_thread::sleep_for(100ms);
        if(!systemAudio.starting()) return 7;
        auto start=std::chrono::steady_clock::now();
        systemAudio.stop();
        if(std::chrono::steady_clock::now()-start>1s) return 8;
        systemAudio.select(AudioMode::Visualizer);
        for(int i=0;i<350 && systemAudio.starting();i++) std::this_thread::sleep_for(20ms);
        if(!systemAudio.failed()) return 9;
        systemAudio.stop();
        puts("PASS: stalled server cancellation and startup timeout");
        return 0;
    }
    systemAudio.select(AudioMode::Ambient);
    systemAudio.stop();
    systemAudio.select(AudioMode::Visualizer);
    bool detected=false;
    for(int i=0;i<300;i++) {
        std::this_thread::sleep_for(20ms);
        if(systemAudio.failed()) return 3;
        auto value=systemAudio.sample();
        if(value.y>.35f && value.y>value.x && value.y>value.z) {detected=true;break;}
    }
    if(!detected) return 4;
    systemAudio.select(AudioMode::Ambient);
    if(systemAudio.sample().y>.23f) return 5;
    systemAudio.stop();
    if(systemAudio.sample().y!=0) return 6;
    puts("PASS: output monitor, synthetic 780 Hz signal, mode switch and teardown");
}
