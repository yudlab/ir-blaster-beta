#include "devices/MotorScale.h"
#include <cassert>
int main() {
    using MotorScale::duty;
    assert(duty(0,30,100)==23);
    assert(duty(50,30,100)==62);
    assert(duty(100,30,100)==100);
    assert(duty(0,0,100)==0);
    assert(duty(100,100,30)==30);
    assert(duty(0,30,100,true)==30);
    assert(duty(90,30,100,true)==90);
    for(unsigned m=0;m<=100;++m) for(unsigned c=1;c<=100;++c) {
        assert(duty(100,m,c)==c);
        for(unsigned p=1;p<=100;++p) {
            assert(duty(p,m,c)<=c);
            assert(duty(p,m,c)>=duty(p-1,m,c));
        }
    }
}
