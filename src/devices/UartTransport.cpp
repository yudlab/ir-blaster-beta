#include "UartTransport.h"
#include "config.h"

bool UartTransport::begin(Handler handler) {
    stop();
    handler_=handler;
    Serial0.begin(EquipmentPortConfig::BAUD,SERIAL_8N1,EquipmentPortConfig::PIN_RX,EquipmentPortConfig::PIN_TX);
    open_=true;
    while(Serial0.available()) Serial0.read();
    reader_.reset();
    // HELLO stops any previous session and requests its first fresh challenge.
    if(!send("BTS1 0 H 0")) { stop(); return false; }
    if(handler_) handler_(Event::Connected,nullptr,0);
    return true;
}
bool UartTransport::send(const char* text) {
    if(!open_) return false;
    char frame[UartFrame::MaxFrame];
    const size_t n=UartFrame::encode(frame,text);
    if(!n || Serial0.write(reinterpret_cast<const uint8_t*>(frame),n)!=n) {
        error_="UART write failed"; return false;
    }
    return true;
}
void UartTransport::loop() {
    // Bounded serial servicing; the motor has an independent lease.
    for(unsigned i=0;open_ && i<256 && Serial0.available();++i) {
        const auto result=reader_.feed(char(Serial0.read()));
        if(result==UartFrame::Reader::Invalid) {
            error_="UART frame CRC/format error";
            if(handler_) handler_(Event::Error,nullptr,0);
            return;
        }
        if(result==UartFrame::Reader::Complete && handler_)
            handler_(Event::Text,reinterpret_cast<const uint8_t*>(reader_.data),reader_.size);
    }
}
void UartTransport::stop() {
    if(open_) {
        Serial0.flush(); // ensure the final STOP leaves the transmitter
        Serial0.end();
    }
    open_=false;
    reader_.reset();
    handler_=nullptr;
}
