#pragma once
// High bits of DesktopBridge.active. Low bits retain the alpha.17 contract.
struct VehiclePlayback {
    enum { Listening=16, RadioOff=32, Exited=64 };
    int state=0;
    bool suppressExterior=false;
    int step(bool seated,bool personal,bool playing,bool off,bool otherStation) {
        if(seated) suppressExterior=false;
        if(!seated && state) suppressExterior=true;
        if(personal) state=0;
        else if(seated && playing) state=Listening;
        else if(state==Listening && !seated) state=Exited;
        else if(state==Listening && off) state=RadioOff;
        else if(seated && otherStation) state=0;
        // Do not convert a temporary engine/retune gap into a stop.
        return state==Listening && !playing ? 0 : state;
    }
};
