#pragma once
#include "journey.h"
#include "options.h"
#include "system_audio.h"
#include <wtsapi32.h>
#include <utility>

namespace sf {
inline std::pair<Frame,Art> playbackFrame(const Journey& journey,Mode mode,double elapsed,int screen,float aspect,float light) {
    auto data=journey.appearance.render(elapsed,screen,aspect,light);
    auto style=journey.prepare(data,elapsed,screen);
    if(mode==Mode::App) data.sound=systemAudio.sample();
    return {data,style};
}

struct PlaybackPower {
    static bool onAC() {
        SYSTEM_POWER_STATUS status{};
        return GetSystemPowerStatus(&status) && status.ACLineStatus==1;
    }
    bool locked=false,screenOff=false,minimized=false,awake=true,ac=onAC();
    bool active() const {return !locked && !screenOff && !minimized && awake;}
    void notify(UINT msg,WPARAM w,LPARAM l) {
        if(msg==WM_SIZE) minimized=w==SIZE_MINIMIZED;
        if(msg==WM_WTSSESSION_CHANGE) {
            if(w==WTS_SESSION_LOCK) locked=true;
            if(w==WTS_SESSION_UNLOCK) {locked=false;ac=onAC();}
        }
        if(msg==WM_POWERBROADCAST) {
            if(w==PBT_APMSUSPEND) awake=false;
            if(w==PBT_APMRESUMEAUTOMATIC || w==PBT_APMRESUMESUSPEND) {
                awake=true;ac=onAC();screenOff=false;
            }
            if(w==PBT_APMPOWERSTATUSCHANGE) ac=onAC();
            if(w==PBT_POWERSETTINGCHANGE && l) {
                const auto* change=reinterpret_cast<POWERBROADCAST_SETTING*>(l);
                DWORD value=0;
                if(change->DataLength==sizeof value) {
                    memcpy(&value,change->Data,sizeof value);
                    if(change->PowerSetting==GUID_ACDC_POWER_SOURCE) ac=value==0;
                    if(change->PowerSetting==GUID_SESSION_DISPLAY_STATUS) screenOff=value==0;
                }
            }
        }
        // A modal loop may deliver both lock and unlock before rendering resumes.
        if(!active()) systemAudio.stop();
    }
};
}
