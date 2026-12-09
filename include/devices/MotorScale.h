#pragma once
namespace MotorScale {
// Zero is OFF, not the additive minimum. Positive pot positions add the
// configured offset. Logical units may exceed 100; electrical PWM cannot.
constexpr unsigned level(unsigned pot,unsigned minimum,bool legacy=false) {
    if(!pot) return 0;
    pot=pot>100?100:pot;
    minimum=minimum>100?100:minimum;
    return legacy?(pot<30?30:pot):minimum+pot;
}
constexpr unsigned fullScale(unsigned minimum,bool legacy=false) {
    return legacy?100:100+(minimum>100?100:minimum);
}
constexpr unsigned duty(unsigned pot,unsigned minimum,unsigned cap,bool legacy=false) {
    cap=cap>100?100:cap;
    const unsigned requested=level(pot,minimum,legacy);
    if(legacy) return requested>cap?cap:requested;
    const unsigned top=fullScale(minimum);
    return (requested*cap+top/2)/top;
}
}
