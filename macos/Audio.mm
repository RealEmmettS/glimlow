#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include "system_audio.h"

namespace {
// Ask ScreenCaptureKit for a mono mix. Borrow the buffer only for this callback.
bool mix(CMSampleBufferRef sample,sf::AudioMeter& meter) {
    auto format=CMSampleBufferGetFormatDescription(sample);
    auto pcm=format?CMAudioFormatDescriptionGetStreamBasicDescription(format):nullptr;
    if(!pcm || pcm->mFormatID!=kAudioFormatLinearPCM || !(pcm->mFormatFlags&kAudioFormatFlagIsFloat)
       || pcm->mChannelsPerFrame!=1 || pcm->mBitsPerChannel!=32 || pcm->mBytesPerFrame!=sizeof(float)
       || pcm->mSampleRate!=48000) return false;
    AudioBufferList list{};
    CMBlockBufferRef block=nullptr;
    auto result=CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(
        sample,nullptr,&list,sizeof list,nullptr,nullptr,0,&block);
    const auto& buffer=list.mBuffers[0];
    bool valid=result==noErr && list.mNumberBuffers==1 && buffer.mData;
    if(valid) {
        auto values=static_cast<const float*>(buffer.mData);
        for(size_t i=0;i<buffer.mDataByteSize/sizeof(float);++i) meter.push(values[i],48000);
    }
    if(block) CFRelease(block);
    return valid;
}
}

// All stream access and sample delivery share one serial queue. Off can
// invalidate a pending permission request or start from the UI thread.
@interface GLOutput : NSObject<SCStreamOutput,SCStreamDelegate> {
    std::shared_ptr<sf::AudioFeed> _feed;
    std::atomic<bool> _stopped;
    dispatch_queue_t _queue;
    SCStream *_stream;
}
-(void)begin:(std::shared_ptr<sf::AudioFeed>)feed;
-(void)stop;
@end

@implementation GLOutput
-(void)stop {
    if(_stopped.exchange(true)) return;
    dispatch_async(_queue,^{
        [self->_stream removeStreamOutput:self type:SCStreamOutputTypeAudio error:nil];
        [self->_stream stopCaptureWithCompletionHandler:nil];
        self->_stream=nil;
    });
}
-(void)fail {
    if(!_stopped) _feed->state=sf::AudioState::Unavailable;
    [self stop];
}
-(void)start:(SCDisplay*)display {
    if(_stopped) return;
    if(!display) return [self fail];
    SCContentFilter *filter=[[SCContentFilter alloc] initWithDisplay:display excludingWindows:@[]];
    SCStreamConfiguration *config=[SCStreamConfiguration new];
    config.capturesAudio=YES;
    config.sampleRate=48000;
    config.channelCount=1;
    // ScreenCaptureKit requires a display filter even for audio alone.
    config.width=2;
    config.height=2;
    config.minimumFrameInterval=CMTimeMake(1,1);
    SCStream *stream=[[SCStream alloc] initWithFilter:filter configuration:config delegate:self];
    if(![stream addStreamOutput:self type:SCStreamOutputTypeAudio sampleHandlerQueue:_queue error:nil])
        return [self fail];
    _stream=stream;
    if(_stopped) return;
    [stream startCaptureWithCompletionHandler:^(NSError *error){
        dispatch_async(self->_queue,^{
            if(self->_stopped) {
                // A stop sent before start completed may have been rejected.
                if(!error) [stream stopCaptureWithCompletionHandler:nil];
            } else if(error) [self fail];
            else self->_feed->state=sf::AudioState::Listening;
        });
    }];
}
-(void)begin:(std::shared_ptr<sf::AudioFeed>)feed {
    _feed=std::move(feed);
    _queue=dispatch_queue_create("com.realemmetts.glimlow.output",DISPATCH_QUEUE_SERIAL);
    dispatch_async(_queue,^{
        if(self->_stopped) return;
        __weak GLOutput *pending=self;
        [SCShareableContent getShareableContentExcludingDesktopWindows:YES onScreenWindowsOnly:YES
            completionHandler:^(SCShareableContent *content,NSError *error){
                GLOutput *output=pending;
                if(!output) return;
                dispatch_async(output->_queue,^{[output start:error?nil:content.displays.firstObject];});
            }];
    });
}
-(void)stream:(SCStream*)stream didStopWithError:(NSError*)error {
    dispatch_async(_queue,^{[self fail];});
}
-(void)stream:(SCStream*)stream didOutputSampleBuffer:(CMSampleBufferRef)sample ofType:(SCStreamOutputType)type {
    if(_stopped || type!=SCStreamOutputTypeAudio || !CMSampleBufferDataIsReady(sample)) return;
    if(!mix(sample,_feed->meter)) [self fail];
}
@end

std::unique_ptr<sf::AudioStream> sf::captureOutput(std::shared_ptr<AudioFeed> feed) {
    struct DesktopAudio final : AudioStream {
        GLOutput *output=[GLOutput new];
        ~DesktopAudio() override {[output stop];}
    };
    auto stream=std::make_unique<DesktopAudio>();
    [stream->output begin:std::move(feed)];
    return stream;
}
