#include "devices/MotorScale.h"
#include <cassert>
int main() {
    using MotorScale::compensationCommand;
    assert(compensationCommand(false,50,20,20)==5000);
    assert(compensationCommand(true,50,20,0)==5000);
    assert(compensationCommand(true,50,0,20)==5000);
    assert(compensationCommand(true,50,10,20)==5010);
    assert(compensationCommand(true,80,20,10)==5000);
    using MotorScale::manualLevel;
    using MotorScale::boundedDuty;
    assert(manualLevel(false,100,30,80)==0);
    assert(manualLevel(true,0,30,80)==30);
    assert(manualLevel(true,50,30,80)==55);
    assert(manualLevel(true,100,30,80)==80);
    assert(manualLevel(true,100,30,100)==100);
    assert(boundedDuty(100,80,100,0)==80);
    assert(boundedDuty(100,80,100,20)==60);
    assert(boundedDuty(100,100,100,20)==100);
    assert(boundedDuty(0,80,100,20)==0);
    using MotorScale::level;
    using MotorScale::duty;
    using MotorScale::fullScale;
    assert(level(0,30)==0);
    assert(level(1,30)==31);
    assert(level(5,20)==25);
    assert(level(100,30)==130);
    assert(level(100,20)==120);
    assert(fullScale(30)==130);
    assert(duty(0,30,100)==0);
    assert(duty(1,30,100)==24);
    assert(duty(5,20,100)==21);
    assert(duty(50,30,100)==62);
    assert(duty(100,30,100)==100);
    assert(duty(0,0,100)==0);
    assert(duty(100,100,30)==30);
    assert(duty(0,30,100,true)==0);
    assert(duty(90,30,100,true)==90);
    for(unsigned m=0;m<=100;++m) for(unsigned c=1;c<=100;++c) {
        assert(duty(0,m,c)==0);
        assert(duty(100,m,c)==c);
        for(unsigned p=1;p<=100;++p) {
            assert(level(p,m)==p+m);
            assert(duty(p,m,c)<=c);
            assert(duty(p,m,c)>=duty(p-1,m,c));
        }
    }
}
