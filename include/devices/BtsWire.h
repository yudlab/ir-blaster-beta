#pragma once
// BTS1 wire protocol, shared by both firmware projects.
// Canonical ASCII; one command in flight; one-use server challenge.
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
struct Reader {
    const uint8_t* p;
    size_t n, pos=0;
    bool prefix() {
        if(!p || n<5 || n>=96 || memcmp(p,"BTS1 ",5)!=0) return false;
        pos=5; return true;
    }
    bool space() { if(pos>=n || p[pos]!=' ') return false; ++pos; return true; }
    bool number(uint32_t& out) {
        if(pos>=n || p[pos]<'0' || p[pos]>'9') return false;
        if(p[pos]=='0' && pos+1<n && p[pos+1]>='0' && p[pos+1]<='9') return false;
        out=0;
        while(pos<n && p[pos]>='0' && p[pos]<='9') {
            uint32_t digit=p[pos++]-'0';
            if(out>(UINT32_MAX-digit)/10U) return false;
            out=out*10U+digit;
        }
        return true;
    }
};
inline bool parseCommand(const uint8_t* p,size_t n,Command& c) {
    Reader r{p,n}; uint32_t value=0;
    if(!r.prefix() || !r.number(c.nonce) || !r.space() || r.pos>=n) return false;
    c.action=char(p[r.pos++]);
    if(!r.space() || !r.number(value) || r.pos!=n || value>8020) return false;
    c.value=unsigned(value);
    return (c.action=='S' && c.value==0) ||
        (c.nonce && ((c.action=='Q' && c.value==0) ||
         (c.action=='A' && c.value<=1) || (c.action=='D' && c.value<=100) ||
         (c.action=='C' && c.value/100>=10 && c.value/100<=80 && c.value%100<=20)));
}
inline bool parseStatus(const uint8_t* p,size_t n,Status& s) {
    Reader r{p,n}; uint32_t v[7]={};
    if(!r.prefix() || !r.number(s.nonce) || !s.nonce) return false;
    for(auto& x:v) if(!r.space() || !r.number(x) || x>100) return false;
    if(r.pos!=n) return false;
    s.ready=v[0]; s.armed=v[1]; s.interlock=v[2]; s.reverse=v[3];
    s.target=v[4]; s.actual=v[5]; s.cap=v[6];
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
