#pragma once
#include "audio_meter.h"
#include <memory>

namespace sf {
enum class AudioState { Starting, Listening, Unavailable };
struct AudioFeed {
    AudioMeter meter;
    std::atomic<AudioState> state{AudioState::Starting};
};

// Implemented by the desktop host. A handle owns one stream. Destroying
// it stops capture, including when permission is still pending.
struct AudioStream {
    virtual ~AudioStream()=default;
};
std::unique_ptr<AudioStream> captureOutput(std::shared_ptr<AudioFeed> feed);

// UI thread only. Settings can be closed and reopened without changing
// the session. Neither a preference file nor a saver can initiate capture.
class SystemAudio {
    AudioMode mode=AudioMode::Off;
    std::shared_ptr<AudioFeed> feed;
    std::unique_ptr<AudioStream> stream;
public:
    AudioMode selected() const {return mode;}
    bool failed() const {return feed && feed->state.load()==AudioState::Unavailable;}
    bool starting() const {return feed && feed->state.load()==AudioState::Starting;}
    void stop() {
        mode=AudioMode::Off;
        stream.reset();
        feed.reset();
    }
    void select(AudioMode choice) {
        if(choice==AudioMode::Off) {stop();return;}
        if(!stream || failed()) {
            stop();
            feed=std::make_shared<AudioFeed>();
            try {stream=captureOutput(feed);}
            catch(...) {stream.reset();}
            if(!stream) feed->state=AudioState::Unavailable;
        }
        mode=choice;
    }
    Vec4 sample() const {
        return feed && feed->state.load()==AudioState::Listening ? feed->meter.read(mode) : Vec4{};
    }
};
inline SystemAudio systemAudio;
}
