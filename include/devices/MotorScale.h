#pragma once
namespace MotorScale {
// Settings can be saved while disabled; they must not affect manual control.
constexpr unsigned compensationCommand(bool enabled,unsigned onset,unsigned boost,unsigned limit) {
    return enabled && onset>=10 && onset<=80 && boost>0 && boost<=20 && boost<=limit ? onset*100+boost : 5000;
}
// Manual mode: OFF is a separate state, zero knob means minimum when running.
constexpr unsigned manualLevel(bool running,unsigned pot,unsigned minimum,unsigned maximum) {
    maximum=maximum>100?100:maximum;
    minimum=minimum>maximum?maximum:minimum;
    pot=pot>100?100:pot;
    return running?minimum+((maximum-minimum)*pot+50)/100:0;
}
// Reserve compensation headroom when the requested ceiling is below the
// receiver's hard cap, including during replay. Never exceed the ceiling.
constexpr unsigned boundedDuty(unsigned requested,unsigned ceiling,unsigned receiverCap,unsigned boost) {
    const unsigned cap=ceiling<receiverCap?ceiling:receiverCap;
    const unsigned base=cap<receiverCap?(cap>boost?cap-boost:0):cap;
    return requested<base?requested:base;
}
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
