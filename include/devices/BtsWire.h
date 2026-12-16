#pragma once
// BTS1 wire protocol, shared by both firmware projects.
// Canonical ASCII; one command in flight; one-use server challenge.
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

namespace BtsWire {
constexpr unsigned DefaultPwmHz=22000;
constexpr bool validPwmHz(unsigned hz) { return hz>=100 && hz<=25000; }
struct Command { uint32_t nonce=0; char action=0; unsigned value=0; };
struct Status {
    uint32_t nonce=0;
    unsigned ready=0, armed=0, interlock=0, reverse=0, target=0, actual=0, cap=0;
    // Optional extension. Legacy replies have no advertised sense capability.
    bool extended=false;
    unsigned boostLimit=0, compensation=5000;
    bool dev5=false, dev5Power=false;
    unsigned simulated=0, power1=1, power2=1;
    unsigned pwmHz=0; // zero means legacy peer / no frequency extension
    unsigned buttonsReady=0, buttonsBusy=0, buttonResult=0, mode1=1, level1=0, mode2=1, level2=0;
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
    if(!r.space() || !r.number(value) || r.pos!=n || value>25000) return false;
    c.value=unsigned(value);
    return (c.action=='S' && c.value==0) ||
        (c.nonce && (((c.action=='Q' || c.action=='X') && c.value==0) ||
         (c.action=='A' && c.value<=1) || (c.action=='D' && c.value<=100) ||
         (c.action=='B' && c.value<=5) ||
         (c.action=='F' && validPwmHz(c.value)) ||
         (c.action=='C' && c.value/100>=10 && c.value/100<=80 && c.value%100<=20)));
}
inline bool parseStatus(const uint8_t* p,size_t n,Status& s) {
    s.pwmHz=0;
    if(!p || n>=96) return false;
    // Tagged suffix is independent of optional compensation/Dev5 fields.
    for(size_t i=5;i+3<n;++i) {
        if(p[i]==' ' && p[i+1]=='F' && p[i+2]==' ') {
            Reader tail{p,n,i+3}; uint32_t hz=0;
            if(!tail.number(hz) || tail.pos!=n || !validPwmHz(hz)) return false;
            s.pwmHz=unsigned(hz); n=i; break;
        }
    }
    Reader r{p,n}; uint32_t v[7]={};
    if(!r.prefix() || !r.number(s.nonce) || !s.nonce) return false;
    for(auto& x:v) if(!r.space() || !r.number(x) || x>100) return false;
    s.extended=false; s.boostLimit=0; s.compensation=5000;
    s.dev5=false; s.dev5Power=false; s.simulated=0; s.power1=s.power2=1; s.buttonsReady=s.buttonsBusy=s.buttonResult=0; s.mode1=s.mode2=1; s.level1=s.level2=0;
    if(r.pos!=n) {
        uint32_t limit=0, comp=0;
        if(!r.space() || !r.number(limit) || limit>20 ||
           !r.space() || !r.number(comp) || comp/100<10 || comp/100>80 ||
           comp%100>limit) return false;
        s.extended=true; s.boostLimit=unsigned(limit); s.compensation=unsigned(comp);
        if(r.pos!=n) {
            uint32_t d[7]={};
            for(auto& x:d) if(!r.space() || !r.number(x)) return false;
            if(d[0]>1 || d[1]>1 || d[2]>2 || d[3]<1 || d[3]>8 || d[4]>19 || d[5]<1 || d[5]>8 || d[6]>19 || (!d[0] && d[1])) return false;
            s.dev5=true; s.buttonsReady=d[0]; s.buttonsBusy=d[1]; s.buttonResult=d[2];
            s.mode1=d[3]; s.level1=d[4]; s.mode2=d[5]; s.level2=d[6];
            if(r.pos!=n) {
                uint32_t sim=0,p1=0,p2=0;
                if(!r.space() || !r.number(sim) || !r.space() || !r.number(p1) || !r.space() || !r.number(p2) || r.pos!=n || sim>1 || p1>1 || p2>1 || (!p1 && s.level1) || (!p2 && s.level2)) return false;
                s.dev5Power=true; s.simulated=sim; s.power1=p1; s.power2=p2;
            }
        }
    }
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
    if(s.extended && s.dev5 && s.dev5Power)
        snprintf(out,sizeof(out),"BTS1 %lu %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u",
            (unsigned long)s.nonce,s.ready,s.armed,s.interlock,s.reverse,s.target,s.actual,s.cap,s.boostLimit,s.compensation,
            s.buttonsReady,s.buttonsBusy,s.buttonResult,s.mode1,s.level1,s.mode2,s.level2,s.simulated,s.power1,s.power2);
    else if(s.extended && s.dev5)
        snprintf(out,sizeof(out),"BTS1 %lu %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u",
            (unsigned long)s.nonce,s.ready,s.armed,s.interlock,s.reverse,s.target,s.actual,s.cap,s.boostLimit,s.compensation,
            s.buttonsReady,s.buttonsBusy,s.buttonResult,s.mode1,s.level1,s.mode2,s.level2);
    else if(s.extended)
        snprintf(out,sizeof(out),"BTS1 %lu %u %u %u %u %u %u %u %u %u",
            (unsigned long)s.nonce,s.ready,s.armed,s.interlock,s.reverse,s.target,s.actual,s.cap,s.boostLimit,s.compensation);
    else
        snprintf(out,sizeof(out),"BTS1 %lu %u %u %u %u %u %u %u",
            (unsigned long)s.nonce,s.ready,s.armed,s.interlock,s.reverse,s.target,s.actual,s.cap);
    if(s.pwmHz) {
        const size_t used=strlen(out);
        snprintf(out+used,sizeof(out)-used," F %u",s.pwmHz);
    }
}
}
