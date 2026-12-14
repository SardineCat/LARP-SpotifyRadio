// SPDX-License-Identifier: GPL-3.0-or-later
// Port of SardineCat alpha.35; Sony full HID input report layouts.
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdlib>
namespace controller_track {
inline bool sonyTouchProduct(unsigned vid,unsigned pid){
    return vid==0x054c&&(pid==0x05c4||pid==0x09cc||pid==0x0ce6||pid==0x0df2);
}
struct TouchSample{unsigned count=0,id=0;int x=0,y=0;bool clicked=false;};
inline bool touchCrc(const uint8_t* p,size_t n){
    uint32_t crc=0xffffffffu;
    auto byte=[&](uint8_t b){crc^=b;for(int i=0;i<8;++i)crc=(crc>>1)^((crc&1)?0xedb88320u:0u);};
    byte(0xa1);for(size_t i=0;i<n-4;++i)byte(p[i]);
    uint32_t expected=0;for(unsigned i=0;i<4;++i)expected|=uint32_t(p[n-4+i])<<(8*i);
    return ~crc==expected;
}
inline bool decodeSonyTouch(unsigned pid,const uint8_t* p,size_t n,TouchSample& out){
    if(!p||!n||!sonyTouchProduct(0x054c,pid))return false;
    const bool ds4=pid==0x05c4||pid==0x09cc;
    size_t base=0,offset=0;
    if(p[0]==1&&n==64)base=1;
    else if(n==78&&p[0]==(ds4?0x11:0x31)&&touchCrc(p,n))base=ds4?3:2;
    else return false;
    if(ds4){const unsigned reports=p[base+32];if(!reports||reports>(base==1?3u:4u))return false;offset=base+34+9*(reports-1);}
    else offset=base+32;
    if(offset+8>n)return false;
    out={};out.clicked=(p[base+(ds4?6:9)]&2)!=0;
    for(unsigned i=0;i<2;++i){
        const auto* q=p+offset+4*i;if(q[0]&0x80)continue;
        const int x=q[1]|((q[2]&15)<<8),y=(q[2]>>4)|(q[3]<<4);
        if(x>=1920||y>=(ds4?942:1080))return false;
        ++out.count;out.id=q[0]&127;out.x=x;out.y=y;
    }
    return true;
}
struct SwipeGesture{
    bool ready=false,tracking=false;unsigned id=0;int x0=0,y0=0,x=0,maxY=0;uint64_t start=0,last=0;
    void reset(){ready=tracking=false;start=last=0;}
    int sample(const TouchSample& s,uint64_t now){
        if(last&&(now<last||now-last>200))reset();
        last=now;if(s.clicked||s.count>1){ready=tracking=false;return 0;}
        if(!s.count){
            int result=0;const int dx=x-x0;
            if(tracking&&now-start>=40&&now-start<=850&&std::abs(dx)>=350&&maxY<=200&&std::abs(dx)>=2*maxY)result=dx<0?1:-1;
            tracking=false;ready=true;return result;
        }
        if(!tracking){if(!ready)return 0;ready=false;tracking=true;id=s.id;x0=x=s.x;y0=s.y;maxY=0;start=now;return 0;}
        if(s.id!=id||now-start>850){tracking=false;return 0;}
        x=s.x;const int dy=std::abs(s.y-y0);if(dy>maxY)maxY=dy;return 0;
    }
};
}
