#pragma once
namespace MotorScale {
// Additive control units, normalized to the remote's physical PWM cap.
constexpr unsigned duty(unsigned pot,unsigned minimum,unsigned cap,bool legacy=false) {
    pot=pot>100?100:pot;
    minimum=minimum>100?100:minimum;
    cap=cap>100?100:cap;
    if(legacy) {
        const unsigned floor=pot<30?30:pot;
        return floor>cap?cap:floor;
    }
    return ((minimum+pot)*cap+(100+minimum)/2)/(100+minimum);
}
}
