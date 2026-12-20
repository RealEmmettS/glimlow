#include "system_audio.h"
#include <pulse/pulseaudio.h>
#include <pulse/rtclock.h>
#include <cstdlib>
#include <stop_token>
#include <thread>

namespace {
// Restrict PulseAudio and PipeWire Pulse to a single local socket. Never
// start a daemon or follow a server list to another machine.
std::string localServer() {
    std::string server;
    if(auto value=std::getenv("PULSE_SERVER")) server=value;
    else if(auto dir=std::getenv("XDG_RUNTIME_DIR")) server=std::string(dir)+"/pulse/native";
    if(server.starts_with('/')) server="unix:"+server;
    if(!server.starts_with("unix:/") || server.find_first_of(" \t\r\n\f\v")!=std::string::npos) return {};
    return server;
}

// All Pulse objects, callbacks and meter writes belong to the worker.
struct Monitor {
    sf::AudioFeed& feed;
    pa_mainloop *loop=pa_mainloop_new();
    pa_context *context=nullptr;
    pa_stream *stream=nullptr;
    uint32_t source=PA_INVALID_INDEX;
    bool failed=false;

    ~Monitor() {
        if(stream) {
            pa_stream_set_state_callback(stream,nullptr,nullptr);
            pa_stream_disconnect(stream);
            pa_stream_unref(stream);
        }
        if(context) {
            pa_context_set_state_callback(context,nullptr,nullptr);
            pa_context_disconnect(context);
            pa_context_unref(context);
        }
        if(loop) pa_mainloop_free(loop);
    }
    void request(pa_operation *operation) {
        if(operation) pa_operation_unref(operation);
        else failed=true;
    }
    static void connected(pa_context *context,void *data) {
        auto& self=*static_cast<Monitor*>(data);
        auto state=pa_context_get_state(context);
        if(!PA_CONTEXT_IS_GOOD(state)) self.failed=true;
        if(state==PA_CONTEXT_READY)
            self.request(pa_context_get_sink_info_by_name(context,"@DEFAULT_SINK@",sink,data));
    }
    static void sink(pa_context *context,const pa_sink_info *info,int end,void *data) {
        auto& self=*static_cast<Monitor*>(data);
        if(end>0 && self.stream) return;
        if(!info || info->monitor_source==PA_INVALID_INDEX || !info->monitor_source_name ||
           !*info->monitor_source_name) {self.failed=true;return;}
        self.source=info->monitor_source;
        pa_sample_spec mono{PA_SAMPLE_FLOAT32NE,48000,1};
        self.stream=pa_stream_new(context,"System audio",&mono,nullptr);
        if(!self.stream) {self.failed=true;return;}
        pa_stream_set_state_callback(self.stream,ready,data);
        pa_stream_set_moved_callback(self.stream,[](pa_stream*,void *p){static_cast<Monitor*>(p)->failed=true;},data);
        pa_stream_set_read_callback(self.stream,read,data);
        // Start paused and check the assigned endpoint before uncorking.
        auto flags=pa_stream_flags_t(PA_STREAM_START_CORKED|PA_STREAM_DONT_MOVE|PA_STREAM_ADJUST_LATENCY);
        pa_buffer_attr attr{UINT32_MAX,UINT32_MAX,UINT32_MAX,UINT32_MAX,480*sizeof(float)};
        if(pa_stream_connect_record(self.stream,info->monitor_source_name,&attr,flags)<0) self.failed=true;
    }
    static void ready(pa_stream *stream,void *data) {
        auto& self=*static_cast<Monitor*>(data);
        auto state=pa_stream_get_state(stream);
        if(!PA_STREAM_IS_GOOD(state)) self.failed=true;
        if(state!=PA_STREAM_READY || self.failed) return;
        if(pa_stream_get_device_index(stream)!=self.source) {self.failed=true;return;}
        self.request(pa_stream_cork(stream,0,[](pa_stream*,int success,void *p){
            auto& monitor=*static_cast<Monitor*>(p);
            if(success && !monitor.failed) monitor.feed.state=sf::AudioState::Listening;
            else monitor.failed=true;
        },data));
    }
    static void read(pa_stream *stream,size_t bytes,void *data) {
        auto& self=*static_cast<Monitor*>(data);
        if(self.failed || pa_stream_get_device_index(stream)!=self.source) {self.failed=true;return;}
        while(bytes) {
            const void *samples;
            size_t size;
            if(pa_stream_peek(stream,&samples,&size)<0) {self.failed=true;return;}
            if(!size) return;
            auto values=static_cast<const float*>(samples);
            for(size_t i=0;i<size/sizeof(float);++i) self.feed.meter.push(values?values[i]:0,48000);
            if(pa_stream_drop(stream)<0) {self.failed=true;return;}
            bytes-=std::min(size,bytes);
        }
    }
    void run(std::stop_token stop,const char *server) {
        if(!loop || stop.stop_requested()) return;
        std::stop_callback wake(stop,[this]{pa_mainloop_wakeup(loop);});
        context=pa_context_new(pa_mainloop_get_api(loop),"Glimlow");
        if(!context) return;
        pa_context_set_state_callback(context,connected,this);
        const auto deadline=pa_rtclock_now()+5*PA_USEC_PER_SEC;
        if(pa_context_connect(context,server,PA_CONTEXT_NOAUTOSPAWN,nullptr)<0) return;
        while(!failed) {
            int timeout=-1;
            if(feed.state==sf::AudioState::Starting) {
                auto now=pa_rtclock_now();
                if(now>=deadline) break;
                timeout=int(deadline-now); // libpulse uses microseconds
            }
            if(pa_mainloop_prepare(loop,timeout)<0) break;
            // prepare clears earlier wakeups. Recheck cancellation before
            // blocking so Off cannot be lost between two iterations.
            if(stop.stop_requested() || pa_mainloop_poll(loop)<0 || stop.stop_requested()) break;
            if(pa_mainloop_dispatch(loop)<0) break;
        }
    }
};

struct PulseOutput final : sf::AudioStream {
    std::jthread worker;
    explicit PulseOutput(std::shared_ptr<sf::AudioFeed> feed)
        : worker([feed,server=localServer()](std::stop_token stop) {
            if(!server.empty()) Monitor{*feed}.run(stop,server.c_str());
            if(!stop.stop_requested()) feed->state=sf::AudioState::Unavailable;
        }) {}
};
}

std::unique_ptr<sf::AudioStream> sf::captureOutput(std::shared_ptr<AudioFeed> feed) {
    return std::make_unique<PulseOutput>(std::move(feed));
}
