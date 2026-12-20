// CI harness for an isolated PulseAudio server with only a null sink.
#include "system_audio.h"
#include <cstdlib>
#include <thread>
#include <cstdio>
int main() {
    using namespace sf;
    using namespace std::chrono_literals;
    const char *server=std::getenv("PULSE_SERVER");
    if(!server || !std::string_view(server).starts_with("unix:/tmp/glimlow-test.")) return 2;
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
