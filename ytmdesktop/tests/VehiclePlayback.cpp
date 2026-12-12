#include "../src/spatial-radio/VehiclePlayback.h"
#include <cassert>
#include <cstdio>
int main(){
    VehiclePlayback v;
    // Enter with the receiver enabled but the engine not ready.
    assert(v.step(true,false,false,false,false)==0);
    assert(v.step(true,false,true,false,false)==16);
    // Native index 20 remains selected while receiverEnabled becomes 0.
    assert(v.step(true,false,false,true,false)==32);
    assert(v.step(true,false,false,true,false)==32);
    assert(v.step(true,false,true,false,false)==16);
    // Temporary engine suppression isn't an explicit radio-off.
    assert(v.step(true,false,false,false,false)==0);
    assert(v.step(true,false,true,false,false)==16);
    // Exit starts before on-foot is reported, with a retained car signal.
    assert(v.step(false,false,false,false,false)==64 && v.suppressExterior);
    assert(v.step(false,false,false,true,false)==64);
    assert(v.step(false,true,false,false,false)==0);
    assert(v.step(false,false,false,false,false)==0 && v.suppressExterior);
    assert(v.step(true,false,true,false,false)==16 && !v.suppressExterior);
    assert(v.step(true,false,false,false,true)==0);
    assert(v.step(false,false,false,false,false)==0);
    assert(v.step(true,false,true,false,false)==16);
    assert(v.step(false,true,false,false,false)==0);
    puts("Vehicle off/on, transient engine loss, exit, personal audio takeover, re-entry and stock station PASS");
}
