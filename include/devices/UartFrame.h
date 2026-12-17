#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>

// Frame: !<BTS1 payload>*<four uppercase CRC16-CCITT hex digits>\n.
// Start markers resynchronize after noise/reset; CRC rejects corrupted commands.
namespace UartFrame {
constexpr size_t MaxPayload=95, MaxFrame=MaxPayload+8;
inline uint16_t crc(const char* p,size_t n) {
    uint16_t v=0xffff;
    while(n--) {
        v ^= uint16_t(uint8_t(*p++))<<8;
        for(uint8_t i=0;i<8;++i) v=uint16_t((v&0x8000)?(v<<1)^0x1021:v<<1);
    }
    return v;
}
inline size_t encode(char (&out)[MaxFrame],const char* payload) {
    const size_t n=strlen(payload);
    if(!n || n>MaxPayload) return 0;
    const int written=snprintf(out,sizeof(out),"!%s*%04X\n",payload,unsigned(crc(payload,n)));
    return written>0 && size_t(written)<sizeof(out)?size_t(written):0;
}
struct Reader {
    enum Result { None, Complete, Invalid };
    char data[MaxPayload+6]{};
    size_t size=0;
    bool receiving=false;
    void reset() { size=0; receiving=false; }
    Result feed(char ch) {
        if(ch=='!') { size=0; receiving=true; return None; }
        if(!receiving) return None;
        if(ch=='\n') {
            receiving=false;
            if(size<6 || data[size-5]!='*') return Invalid;
            uint16_t expected=0;
            for(size_t i=size-4;i<size;++i) {
                const char c=data[i];
                if(c>='0' && c<='9') expected=uint16_t((expected<<4)|(c-'0'));
                else if(c>='A' && c<='F') expected=uint16_t((expected<<4)|(c-'A'+10));
                else return Invalid;
            }
            size-=5;
            if(crc(data,size)!=expected) return Invalid;
            data[size]=0;
            return Complete;
        }
        if(ch<' ' || ch>'~' || size>=sizeof(data)-1) { reset(); return Invalid; }
        data[size++]=ch;
        return None;
    }
};
}
