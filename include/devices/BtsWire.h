#pragma once
// BTS1 wire protocol, shared by the two firmware projects.
// ASCII text; exactly one command in flight; one-use server challenge.
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

namespace BtsWire {
struct Command { uint32_t nonce=0; char action=0; unsigned value=0; };
struct Status {
    uint32_t nonce=0;
    unsigned ready=0, armed=0, interlock=0, reverse=0, target=0, actual=0, cap=0;
};
inline bool copy(const uint8_t* p,size_t n,char (&out)[96]) {
    if(!p || !n || n>=sizeof(out)) return false;
    for(size_t i=0;i<n;++i) if(p[i]<32 || p[i]>126) return false;
    memcpy(out,p,n); out[n]=0; return true;
}
inline bool parseCommand(const uint8_t* p,size_t n,Command& c) {
    char buf[96]; unsigned long nonce; int end=0;
    if(!copy(p,n,buf) || sscanf(buf,"BTS1 %10lu %c %3u%n",&nonce,&c.action,&c.value,&end)!=3 ||
       size_t(end)!=n || nonce>UINT32_MAX) return false;
    c.nonce=uint32_t(nonce);
    return (c.action=='Q' && c.value==0) || (c.action=='S' && c.value==0) ||
           (c.action=='A' && c.value<=1) || (c.action=='D' && c.value<=100);
}
inline bool parseStatus(const uint8_t* p,size_t n,Status& s) {
    char buf[96]; unsigned long nonce; int end=0;
    if(!copy(p,n,buf) || sscanf(buf,"BTS1 %10lu %1u %1u %1u %1u %3u %3u %3u%n",
       &nonce,&s.ready,&s.armed,&s.interlock,&s.reverse,&s.target,&s.actual,&s.cap,&end)!=8 ||
       size_t(end)!=n || !nonce || nonce>UINT32_MAX) return false;
    s.nonce=uint32_t(nonce);
    return s.ready<=1 && s.armed<=1 && s.interlock<=1 && s.reverse<=1 &&
        s.cap>0 && s.cap<=100 && s.target<=s.cap && s.actual<=s.cap &&
        (s.armed || (!s.target && !s.actual));
}
inline void formatCommand(char (&out)[96],const Command& c) {
    snprintf(out,sizeof(out),"BTS1 %lu %c %u",(unsigned long)c.nonce,c.action,c.value);
}
inline void formatStatus(char (&out)[96],const Status& s) {
    snprintf(out,sizeof(out),"BTS1 %lu %u %u %u %u %u %u %u",
        (unsigned long)s.nonce,s.ready,s.armed,s.interlock,s.reverse,s.target,s.actual,s.cap);
}
}
