#pragma once
#include "SpatialMix.h"
#include <cstdint>

namespace ytmusic_radio {
enum class FootMode { Off, Headgear, Portable };

// The portable selector updates its station label without tuning the player.
// Only a fresh rising edge while the player tuner has been idle can arm it.
class PortableSelector {
    bool previous=false, pending=false, playing=false;
    uint64_t idleSince=0, start=0;
public:
    bool active() const {return playing;}
    bool waiting() const {return pending;}
    bool update(uint64_t now,bool idle,bool preview,bool cancel,bool resume=false){
        const bool rising=preview && !previous;
        previous=preview;
        if (!idle || cancel) {
            idleSince=0; pending=playing=false;
            return false;
        }
        if (!idleSince) idleSince=now;
        if (resume && preview && !playing) {
            pending=false; playing=true; return true;
        }
        if (!preview) pending=playing=false;
        else if (rising && now-idleSince>=800) {pending=true; start=now;}
        if (pending && now-start>=650) {
            pending=false; playing=true;
            return true;
        }
        return false;
    }
};

// Do not turn a retained car station into a second, full-volume sound source.
// Auto-start needs a new on-foot tuning transition, never a selector highlight.
class OnFoot {
    bool seenOther=false, manual=false, linked=false;
    unsigned stable=0, otherFrames=0;
    Position anchor{};
    FootMode mode=FootMode::Off;
public:
    FootMode current() const { return mode; }
    bool isManual() const { return manual; }
    void step(bool eligible,bool selected,bool retuning,FootMode key,Position here) {
        if (!eligible) { *this=OnFoot{}; return; }
        if (key!=FootMode::Off) {
            const bool stop=key==mode;
            *this=OnFoot{};
            if (!stop) {
                mode=key; manual=true; linked=selected;
                anchor=here;
            }
            return;
        }
        if (retuning) { stable=0; return; }
        if (!selected) {
            if (linked) *this=OnFoot{};
            if (otherFrames<10) ++otherFrames;
            seenOther=otherFrames>=10; stable=0;
            return;
        }
        otherFrames=0;
        if (mode!=FootMode::Off) { linked=true; return; }
        if (seenOther && ++stable>=3) {
            mode=FootMode::Headgear; linked=true; seenOther=false; stable=0;
        }
    }
    StereoGain mix(Position player,Position camera,Position right,float range) const {
        if (mode==FootMode::Headgear) return {1,1};
        if (mode!=FootMode::Portable) return {};
        return spatialGain(anchor,player,camera,right,false,true,range);
    }
};
}
