#pragma once
#include <cstdint>
struct PortablePower {
    bool off=false,held=false;
    int lastPrompt=0;
    bool sample(bool eligible,bool active,int prompt,bool down,uint64_t age) {
        const bool press=down && !held;
        held=down;
        if (!eligible) {off=false;lastPrompt=0;return false;}
        if (prompt==1) off=true; // The action offered is Turn On.
        else if (prompt==2 && lastPrompt==1) off=false;
        else if (active && press && age<=450) off=true;
        lastPrompt=prompt;
        return off;
    }
};
