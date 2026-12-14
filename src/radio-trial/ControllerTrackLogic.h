// SPDX-License-Identifier: GPL-3.0-or-later
// Alpha.35 hysteresis, stable release and last-active controller selection.
#pragma once
#include <cstdint>
namespace controller_track {
// Connected devices are sampled at full speed; absent slots are retried at
// most once per second. No change to trigger thresholds or release timing.
struct DeviceProbe {
    uint64_t retryAt = 0;
    bool due(uint64_t now) const { return now >= retryAt; }
    void result(uint64_t now, bool connected) { retryAt = connected ? 0 : now + 1000; }
};
struct TriggerLatch {
    unsigned held=0;
    unsigned sample(unsigned left,unsigned right) {
        held=(left>=((held&1)?48u:96u)?1u:0u)|(right>=((held&2)?48u:96u)?2u:0u);
        return held;
    }
    void reset(){held=0;}
};
struct TrackEdge {
    bool armed=false,neutral=false,sampled=false;
    uint64_t neutralSince=0,last=0;
    void reset(){armed=neutral=sampled=false;neutralSince=last=0;}
    int sample(unsigned buttons,uint64_t now) {
        if(sampled && (now<last || now-last>200)) reset();
        last=now; sampled=true; buttons&=3;
        if(!buttons){
            if(!neutral){neutral=true;neutralSince=now;}
            else if(now-neutralSince>=100)armed=true;
            return 0;
        }
        neutral=false;
        if(!armed)return 0;
        armed=false;
        return buttons==1?-1:buttons==2?1:0;
    }
};
struct PadChoice {
    unsigned device=UINT32_MAX;
    unsigned pick(unsigned firstXbox,unsigned firstSony,unsigned activeXbox,unsigned activeSony,bool present){
        if(activeSony!=UINT32_MAX)device=activeSony;
        else if(activeXbox!=UINT32_MAX)device=activeXbox;
        else if(!present)device=firstSony!=UINT32_MAX?firstSony:firstXbox;
        return device;
    }
};
inline bool playbackEligible(bool seated,bool selected,bool headgear,bool portable,bool noStation,
    bool audible,bool retuning,bool off,bool paused,bool cinematic){
    if(!audible||retuning||off||paused||cinematic)return false;
    if(seated)return selected;
    if(headgear)return selected;
    return portable&&noStation;
}
}
