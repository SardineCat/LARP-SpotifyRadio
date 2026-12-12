#pragma once
#include <cstring>
namespace ytmusic_radio {
// A positive percentage is an observed setting. Never guess a button cycle.
inline int volumeLevel(const char* text) {
    char words[128]{};
    unsigned n=0;
    for (;*text && n<sizeof(words)-1;++text) {
        char ch=*text;
        if(ch>='A' && ch<='Z') ch+=32;
        if(ch>='a' && ch<='z') words[n++]=ch;
        else if(n && words[n-1]!=' ') words[n++]=' ';
    }
    if(n && words[n-1]==' ') words[n-1]=0;
    const auto label=std::strstr(words,"volume ");
    if(!label) return 0;
    const auto setting=label+7;
    if(!std::strcmp(setting,"high") || !std::strcmp(setting,"loud")) return 100;
    if(!std::strcmp(setting,"medium") || !std::strcmp(setting,"mid") ||
       !std::strcmp(setting,"normal")) return 60;
    if(!std::strcmp(setting,"low") || !std::strcmp(setting,"quiet")) return 30;
    return 0;
}
}
