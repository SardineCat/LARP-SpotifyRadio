// SPDX-License-Identifier: GPL-3.0-or-later
#include <cassert>
#include <cstring>
#include <cstdio>
#include "../src/radio-trial/NativeTrackPrompt.h"
#include "../src/radio-trial/ControllerTrackLogic.h"
#include "../src/radio-trial/SonyTouch.h"
int main(){
    using namespace controller_track;
    char title[192]="Example"; assert(native_track_prompt::prepend(title,true));
    assert(!std::strncmp(title,native_track_prompt::line,sizeof(native_track_prompt::line)-1));
    assert(!std::strcmp(title+sizeof(native_track_prompt::line)-1,"Example"));
    char small[12]="Long title";assert(!native_track_prompt::prepend(small,true));assert(!std::strcmp(small,"Long title"));
    char duplicate[40]="Song - Artist";native_track_prompt::separateArtist(duplicate,"Artist");assert(!std::strcmp(duplicate,"Song"));
    TriggerLatch t;assert(t.sample(95,0)==0);assert(t.sample(96,0)==1);assert(t.sample(60,0)==1);assert(t.sample(47,0)==0);
    TrackEdge e;assert(!e.sample(1,10));assert(!e.sample(0,20));assert(!e.sample(0,120));assert(e.sample(1,130)==-1);
    assert(!e.sample(1,140));assert(!e.sample(0,150));assert(!e.sample(0,250));assert(!e.sample(3,260));assert(!e.sample(2,270));
    assert(playbackEligible(true,true,false,false,false,true,false,false,false,false));
    assert(playbackEligible(false,true,true,false,false,true,false,false,false,false));
    assert(playbackEligible(false,false,false,true,true,true,false,false,false,false));
    assert(!playbackEligible(false,false,false,true,false,true,false,false,false,false));
    assert(!playbackEligible(true,true,false,false,false,true,false,false,true,false));
    assert(sonyTouchProduct(0x054c,0x0df2));assert(!sonyTouchProduct(0x045e,0x0df2));
    uint8_t report[64]{};report[0]=1;report[33]=7;report[34]=0xdc;report[35]=0x05;report[36]=0x19;report[37]=0x80;
    TouchSample a{};assert(decodeSonyTouch(0x0df2,report,64,a)&&a.count==1&&a.x==1500&&a.y==400);
    SwipeGesture g;assert(!g.sample({},100));assert(!g.sample({1,7,1500,400,false},120));
    assert(!g.sample({1,7,900,400,false},200));assert(g.sample({},260)==1);
    assert(!g.sample({1,7,400,400,false},300));assert(!g.sample({1,7,1000,400,false},380));assert(g.sample({},440)==-1);
    puts("Native action formatting, input latch, playback gate and Sony swipe fixtures passed.");
}
