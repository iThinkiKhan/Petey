#include "services/I2cBus.h"
#include "Board.h"
#include <driver/i2c_master.h>
#include <driver/gpio.h>
namespace petey {
bool I2cBus::begin() {
    mutex=xSemaphoreCreateRecursiveMutex();
    if(!mutex || !Wire.begin(board::sda,board::scl,i2cClockHz)) return false;
    Wire.setTimeOut(i2cTimeoutMs); Wire.setTimeout(i2cReadTimeoutMs); return true;
}
void I2cBus::settle(uint8_t a) {
    opStarted=selectDone=micros();
    linesBefore=uint8_t(gpio_get_level(gpio_num_t(board::sda))<<1 | gpio_get_level(gpio_num_t(board::scl)));
    const uint32_t wait=settleUs.load();
    if(wait && lastAddress!=0xff && a!=lastAddress) delayMicroseconds(wait);
    lastAddress=a;
}
// Failure steps: S register select (write) refused, Q requestFrom short,
// B readBytes short, W register write refused, w raw write refused, q raw
// requestFrom short, b raw readBytes short.
// Only the first three failures of a run are logged (and each rebuild): the
// rest of a run repeats them.
void I2cBus::note(uint8_t a,uint8_t r,char step,uint8_t code) {
    if(consecutive>=3 && step!='R') return;
    const uint32_t us=micros()-opStarted;
    // SDA and SCL as the pins read them now and half a millisecond later. Both
    // high is an idle bus; a line held low is a device still driving it.
    uint8_t lines=uint8_t(gpio_get_level(gpio_num_t(board::sda))<<1 | gpio_get_level(gpio_num_t(board::scl)));
    delayMicroseconds(500);
    lines|=uint8_t((gpio_get_level(gpio_num_t(board::sda))<<1 | gpio_get_level(gpio_num_t(board::scl)))<<2);
    const uint32_t selectUs=selectDone>=opStarted?selectDone-opStarted:0;
    failureLog[failureLogged++%failureLogSize]={millis(),us,selectUs,a,r,step,code,lines,linesBefore,heldBy};
}
void I2cBus::printFailures(Print &out) const {
    const uint32_t first=failureLogged>failureLogSize?failureLogged-failureLogSize:0;
    out.printf("i2c_failures total=%lu runs_logged=%lu recoveries=%lu clears=%lu released=%lu bus_clear=%s\n",(unsigned long)failureCount.load(),
        (unsigned long)failureLogged,(unsigned long)recoveryCount.load(),(unsigned long)clearCount.load(),
        (unsigned long)clearedCount.load(),busClear.load()?"on":"off");
    for(uint32_t i=first;i<failureLogged;++i) {
        const auto &f=failureLog[i%failureLogSize];
        out.printf("  %8lu ms addr=0x%02X reg=0x%02X step=%c code=%u took=%lu us (select %lu) sda/scl before=%u%u after=%u%u then %u%u holder=%s\n",
            (unsigned long)f.at,f.addr,f.reg,f.step,f.code,(unsigned long)f.us,(unsigned long)f.selectUs,
            (f.before>>1)&1,f.before&1,(f.lines>>1)&1,f.lines&1,(f.lines>>3)&1,(f.lines>>2)&1,f.holder?f.holder:"?");
    }
}
bool I2cBus::read(uint8_t a,uint8_t r,uint8_t *p,size_t n) {
    settle(a);
    Wire.beginTransmission(a); Wire.write(r);
    // The Type-B reference drivers use a STOP between a register select and
    // read.  This also avoids a fragile repeated-start path in the Arduino
    // 3.x I2C wrapper when several board peripherals share the controller.
    const uint8_t code=Wire.endTransmission();
    selectDone=micros();
    bool ok=code==0;
    if(!ok) note(a,r,'S',code);
    else if(Wire.requestFrom(a,n)!=n) {ok=false;note(a,r,'Q');}
    else if(Wire.readBytes(p,n)!=n) {ok=false;note(a,r,'B');}
    observe(ok); return ok;
}
bool I2cBus::write(uint8_t a,uint8_t r,uint8_t v) { return write(a,r,&v,1); }
bool I2cBus::write(uint8_t a,uint8_t r,const uint8_t *p,size_t n) {
    settle(a);
    Wire.beginTransmission(a); Wire.write(r);
    if(n) Wire.write(p,n);
    const uint8_t code=Wire.endTransmission();
    const bool ok=code==0; if(!ok) note(a,r,'W',code);
    observe(ok); return ok;
}
bool I2cBus::writeRaw(uint8_t a,const uint8_t *p,size_t n) {
    settle(a);
    Wire.beginTransmission(a); if(n) Wire.write(p,n);
    const uint8_t code=Wire.endTransmission();
    const bool ok=code==0; if(!ok) note(a,n?p[0]:0xFF,'w',code);
    observe(ok); return ok;
}
bool I2cBus::readRaw(uint8_t a,uint8_t *p,size_t n) {
    settle(a);
    // No register select, so nothing to abandon; still never read past a short
    // requestFrom, which is the sequence that wedges the controller.
    bool ok=true;
    if(Wire.requestFrom(a,n)!=n) {ok=false;note(a,0xFF,'q');}
    else if(Wire.readBytes(p,n)!=n) {ok=false;note(a,0xFF,'b');}
    observe(ok); return ok;
}
// Deliberately not routed through observe(). An address that does not answer is
// the expected result here, not a bus fault, and IDF drives this through a
// separate probe path that resets the controller on its own.
bool I2cBus::probe(uint8_t a) { Wire.beginTransmission(a); return Wire.endTransmission()==0; }
void I2cBus::observe(bool ok) {
    if(ok) { consecutive=0; return; }
    ++failureCount;
    // A run of failures starts when a read from the IMU is cut off mid-byte:
    // the IMU is left holding SDA low, waiting to send the rest, and until it
    // lets go no transfer can start. Every touch write then failed, 60 ms
    // apart, for up to 600 ms. Resetting the controller's state machine did
    // not help (measured): the stuck party is the sensor, not the ESP32. So
    // at the first failure that leaves SDA low, clock the sensor free.
    if(++consecutive==1 && busClear.load() && gpio_get_level(gpio_num_t(board::sda))==0) {
        ++clearCount; if(clearBus()) ++clearedCount;
    }
    if(consecutive<24 || !recoveryEnabled.load()) return;
    // Rebuild no more than once every two seconds, so a genuinely absent device
    // cannot make this thrash a bus the other peripherals are still using.
    const uint32_t now=millis();
    if(recoveredAt && now-recoveredAt<2000) return;
    consecutive=0; recoveredAt=now; ++recoveryCount; note(0,0,'R'); recover();
}
// The standard I2C bus clear. With SCL pulsed, a device part-way through
// sending a byte finishes it, sees no acknowledge (SDA stays high) and stops
// driving; a STOP then returns every device to idle. The controller is torn
// down around it because the pins must be driven by hand.
bool I2cBus::clearBus() {
    Wire.end();
    const int sda=board::sda,scl=board::scl;
    pinMode(sda,INPUT_PULLUP);pinMode(scl,OUTPUT_OPEN_DRAIN);digitalWrite(scl,HIGH);delayMicroseconds(5);
    for(int pulse=0;pulse<18 && !digitalRead(sda);++pulse) {
        digitalWrite(scl,LOW);delayMicroseconds(5);digitalWrite(scl,HIGH);delayMicroseconds(5);
    }
    pinMode(sda,OUTPUT_OPEN_DRAIN);digitalWrite(sda,LOW);delayMicroseconds(5);
    digitalWrite(scl,HIGH);delayMicroseconds(5);digitalWrite(sda,HIGH);delayMicroseconds(5);
    const bool released=digitalRead(sda) && digitalRead(scl);
    lastAddress=0xff;
    if(!Wire.begin(sda,scl,i2cClockHz)) return false;
    Wire.setTimeOut(i2cTimeoutMs); Wire.setTimeout(i2cReadTimeoutMs);
    return released;
}
bool I2cBus::recover() {
    // A transfer the wrapper abandons leaves the controller returning
    // ESP_ERR_INVALID_STATE for every later operation, and its next stale
    // interrupt stores through a cleared buffer and panics the chip. Nothing on
    // the bus recovers from that on its own, so rebuild the controller itself.
    Wire.end(); delay(5);
    if(!Wire.begin(board::sda,board::scl,i2cClockHz)) return false;
    Wire.setTimeOut(i2cTimeoutMs); Wire.setTimeout(i2cReadTimeoutMs); return true;
}
bool I2cBus::resetDisplay() {
    BusLock lock(*this,30,"lcd-reset"); if(!lock) return false;
    const uint8_t bit=1u<<board::lcdResetBit;
    // The expander is powered alongside the display.  On a cold USB reset it
    // can be briefly unavailable even after the ESP32 I2C controller is ready.
    // Retry only during one-time boot initialization; never reset it at runtime.
    delay(25);
    for(uint8_t attempt=0;attempt<4;++attempt) {
        if(attempt) {
            Wire.end(); delay(25);
            if(!Wire.begin(board::sda,board::scl,i2cClockHz)) continue;
            Wire.setTimeOut(i2cTimeoutMs); Wire.setTimeout(i2cReadTimeoutMs);
        }
        uint8_t cfg=0,output=0;
        if(!probe(board::expander) || !read(board::expander,3,&cfg,1)) { delay(25); continue; }
        // Match the Waveshare sequence: make reset an output, then drive it high.
        // Preserve every unrelated expander bit rather than assuming a board state.
        if(!write(board::expander,3,cfg&~bit) || !read(board::expander,1,&output,1) ||
           !write(board::expander,1,output|bit)) { delay(25); continue; }
        delay(10); if(!write(board::expander,1,output&~bit)) { delay(25); continue; }
        delay(10); if(!write(board::expander,1,output|bit)) { delay(25); continue; }
        delay(200); return true;
    }
    return false;
}
}
