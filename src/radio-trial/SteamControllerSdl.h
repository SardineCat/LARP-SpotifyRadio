// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <windows.h>
#include <cstdint>
#include "ControllerTrackLogic.h"

namespace controller_track {
// Observe only SDL3 already loaded and initialized by the host. Never load
// another SDL library, open/close host gamepads, pump events, change mappings,
// or write to the controller. No Steamworks DLL or SDK dependency.
class SteamControllerSdl {
    struct Gamepad;
    using Id=uint32_t;
    HMODULE module=nullptr;
    uint32_t (*wasInit)(uint32_t)=nullptr;
    void (*lock)()=nullptr;
    void (*unlock)()=nullptr;
    Id* (*gamepads)(int*)=nullptr;
    void (*freeList)(void*)=nullptr;
    Gamepad* (*fromId)(Id)=nullptr;
    bool (*connected)(Gamepad*)=nullptr;
    uint16_t (*vendor)(Gamepad*)=nullptr;
    const char* (*name)(Gamepad*)=nullptr;
    bool (*hasAxis)(Gamepad*,int)=nullptr;
    int16_t (*axis)(Gamepad*,int)=nullptr;
    bool (*button)(Gamepad*,int)=nullptr;
    bool ready=false;
    uint64_t nextScan=0,nextResolve=0;
    struct Slot { Id id=0; bool present=false; unsigned left=0,right=0,buttons=0; int16_t sticks[4]{}; };
    Slot slots[4]{};
    template<class Fn> bool resolve(Fn& fn,const char* exportName){
        fn=reinterpret_cast<Fn>(GetProcAddress(module,exportName));
        return fn!=nullptr;
    }
    bool bind(uint64_t now){
        if(ready)return true;
        if(now<nextResolve)return false;
        nextResolve=now+1000;
        // Retain the existing host module while calling its exports; no load
        // by filename/path and no change to SDL initialization state.
        if(!module&&!GetModuleHandleExW(0,L"SDL3.dll",&module))return false;
        ready=resolve(wasInit,"SDL_WasInit")&&resolve(lock,"SDL_LockJoysticks")&&
            resolve(unlock,"SDL_UnlockJoysticks")&&resolve(gamepads,"SDL_GetGamepads")&&
            resolve(freeList,"SDL_free")&&resolve(fromId,"SDL_GetGamepadFromID")&&
            resolve(connected,"SDL_GamepadConnected")&&resolve(vendor,"SDL_GetGamepadVendor")&&
            resolve(name,"SDL_GetGamepadName")&&resolve(hasAxis,"SDL_GamepadHasAxis")&&
            resolve(axis,"SDL_GetGamepadAxis")&&resolve(button,"SDL_GetGamepadButton");
        return ready;
    }
    bool recognized(Gamepad* pad)const{
        return pad&&connected(pad)&&valveController(vendor(pad),name(pad))&&hasAxis(pad,4)&&hasAxis(pad,5);
    }
    void discover(){
        int count=0;
        Id* ids=gamepads(&count);
        if(!ids)return;
        // Stable slots by SDL instance ID, not transient enumeration order.
        for(auto& slot:slots)if(slot.id&&!recognized(fromId(slot.id)))slot={};
        for(int i=0;i<count&&i<128;++i){
            if(!ids[i]||!recognized(fromId(ids[i])))continue;
            bool known=false;
            for(const auto& slot:slots)if(slot.id==ids[i])known=true;
            if(known)continue;
            for(auto& slot:slots)if(!slot.id){slot.id=ids[i];break;}
        }
        freeList(ids);
    }
public:
    struct Sample {Id id=0;bool present=false,active=false;unsigned left=0,right=0;};
    SteamControllerSdl()=default;
    SteamControllerSdl(const SteamControllerSdl&)=delete;
    SteamControllerSdl& operator=(const SteamControllerSdl&)=delete;
    ~SteamControllerSdl(){if(module)FreeLibrary(module);}
    void reset(){
        // Keep the discovered identities, but never treat the first sample
        // after loss of focus as activity or an already-armed trigger.
        for(auto& slot:slots)slot.present=false;
    }
    void poll(uint64_t now,Sample (&samples)[4]){
        if(!bind(now)||!(wasInit(0x00002000u)&0x00002000u)){reset();return;}
        // Skip taking SDL's lock on most polls when no Valve pad exists.
        bool any=false;
        for(const auto& slot:slots)if(slot.id)any=true;
        if(!any&&now<nextScan)return;
        lock();
        struct Unlock {void (*fn)();~Unlock(){fn();}} guard{unlock};
        if(now>=nextScan){nextScan=now+1000;discover();}
        for(unsigned i=0;i<4;++i){
            auto& slot=slots[i];
            if(!slot.id)continue;
            Gamepad* pad=fromId(slot.id);
            if(!pad||!connected(pad)){slot={};continue;}
            const unsigned left=sdlTrigger(axis(pad,4)),right=sdlTrigger(axis(pad,5));
            unsigned buttons=0;
            for(int j=0;j<15;++j)if(button(pad,j))buttons|=1u<<j;
            int16_t sticks[4]{};
            bool moved=false;
            for(int j=0;j<4;++j){
                sticks[j]=axis(pad,j);
                const int delta=int(sticks[j])-int(slot.sticks[j]);
                if(delta>4096||delta<-4096)moved=true;
            }
            const auto changed=[](unsigned a,unsigned b){return a>b?a-b>8:b-a>8;};
            samples[i]={slot.id,true,slot.present&&(moved||buttons!=slot.buttons||
                changed(left,slot.left)||changed(right,slot.right)),left,right};
            slot.present=true;slot.left=left;slot.right=right;slot.buttons=buttons;
            for(int j=0;j<4;++j)slot.sticks[j]=sticks[j];
        }
    }
};
}
