#include "../src/spatial-radio/OnFoot.h"
#include "../src/spatial-radio/PortablePower.h"
#include "../src/spatial-radio/PortableVolume.h"
#include <cassert>
using namespace ytmusic_radio;
int main(){
    assert(volumeLevel("VOLUME (HIGH)")==100);
    assert(volumeLevel("Volume (Medium)")==60);
    assert(volumeLevel("Volume: Low")==30);
    assert(volumeLevel("Turn Off")==0 && volumeLevel("High")==0);
    PortableSelector resume;
    resume.update(1000,true,false,false);
    assert(!resume.update(2100,true,true,false));
    assert(!resume.update(2700,true,true,false));
    assert(resume.update(2800,true,true,false));
    resume.update(3100,true,false,false);
    assert(resume.update(3200,true,true,false,true));
    assert(resume.active() && !resume.waiting());
    assert(!resume.update(3300,false,true,false,true) && !resume.active());
    PortablePower power;
    assert(!power.sample(true,true,0,true,1500)); // menu not recently seen
    assert(!power.sample(true,true,0,false,5));
    assert(power.sample(true,true,0,true,100));
    assert(power.sample(true,false,0,true,100));
    assert(power.sample(true,false,0,false,600));
    assert(!power.sample(false,false,0,false,0)); // retune
    assert(!power.sample(true,true,2,false,10));
    assert(power.sample(true,true,1,false,1000));
    assert(!power.sample(true,false,2,false,5));
    assert(!power.sample(false,false,1,true,10)); // car or Headgear
    assert(!power.sample(true,true,0,true,1)); // held from outside
    PortableSelector p;
    // Recorded tuner sequence: Headgear on/off twice, then portable UI only.
    p.update(9313203,true,false,false);
    p.update(9348593,false,false,false);
    p.update(9360578,false,true,false);
    p.update(9390890,true,true,false);
    p.update(9399796,false,true,false);
    p.update(9413312,true,true,false);
    p.update(9450000,true,true,false);
    assert(!p.active() && !p.waiting());
    p.update(9463031,true,false,false);
    p.update(9482046,true,true,false);
    assert(p.waiting() && !p.active());
    assert(p.update(9482746,true,true,false));
    assert(!p.update(9483000,true,true,false) && p.active());
    p.update(9483200,true,false,false);
    assert(!p.active());
    p.update(9483300,true,true,false);
    p.update(9483500,true,false,false);
    assert(!p.update(9484500,true,false,false) && !p.active());
    p.update(9484600,true,true,false);
    p.update(9484700,false,true,false);
    assert(!p.active() && !p.waiting());
    p.update(9489000,true,false,false);
    p.update(9490000,true,true,false);
    assert(p.update(9490700,true,true,false));
    p.update(9490800,true,true,true);
    assert(!p.active() && !p.update(9493000,true,true,false));
    OnFoot f;
    using M=FootMode;
    auto tick=[&](bool selected,M key=M::Off,bool retune=false){
        f.step(true,selected,retune,key,{5,0,0});
    };
    tick(false);
    for(int i=0;i<100;i++) tick(true);
    assert(f.current()==M::Off);
    for(int i=0;i<15;i++) tick(false);
    for(int i=0;i<15;i++) tick(true,M::Off,true);
    tick(true);tick(true);assert(f.current()==M::Off);
    tick(true);assert(f.current()==M::Headgear && !f.isManual());
    auto g=f.mix({100,0,0},{},{},35);
    assert(g.left==1 && g.right==1);
    tick(false);assert(f.current()==M::Off);
    tick(false,M::Headgear);tick(false);assert(f.isManual());
    tick(false,M::Headgear);assert(f.current()==M::Off);
    tick(false,M::Portable);tick(false);
    g=f.mix({},{},{1,0,0},35);
    assert(g.left==0 && g.right>0);
    g=f.mix({45,0,0},{},{1,0,0},35);
    assert(g.left==0 && g.right==0);
    f.step(false,true,false,M::Off,{});
    assert(f.current()==M::Off);
}
