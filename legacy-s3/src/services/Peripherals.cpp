#include "services/Peripherals.h"
#include "Board.h"
#include "Config.h"
#include "core/Utc.h"
#include <XPowersLib.h>
#include <SensorQMI8658.hpp>
#include <SensorPCF85063.hpp>
#include <SD_MMC.h>
#include <sys/time.h>
#include <esp_sntp.h>
#include <atomic>
namespace petey {
namespace {
std::atomic<bool> synced{false}; void timeSync(struct timeval*) { synced=true; }
// The sensor libraries drive Wire themselves and discard what
// endTransmission() and requestFrom() returned, so a single refused transfer
// is followed by a receive that was never set up. Measured on the board, that
// wedges the ESP32 I2C controller and the next touch transfer fails: with this
// traffic silenced the touch sampler ran two 30-second windows with zero
// errors, and with it restored the faults came straight back. Route every
// sensor register through I2cBus, which checks each step and stops.
I2cBus *sensorBus=nullptr;
// writeReg distinguishes a register-addressed transfer from a raw buffer one;
// isWrite gives the direction. Both register-less forms are real transfers, not
// probes: SensorLib uses them for its writeBuffer/writeThenRead paths.
bool sensorTransfer(uint8_t addr,uint8_t reg,uint8_t *buf,size_t len,bool writeReg,bool isWrite) {
    if(!sensorBus) return false;
    if(isWrite) return writeReg ? sensorBus->write(addr,reg,buf,len) : sensorBus->writeRaw(addr,buf,len);
    return writeReg ? sensorBus->read(addr,reg,buf,len) : sensorBus->readRaw(addr,buf,len);
}
int powerRead(uint8_t addr,uint8_t reg,uint8_t *data,uint8_t len) {
    return sensorBus && sensorBus->read(addr,reg,data,len) ? 0 : -1;
}
int powerWrite(uint8_t addr,uint8_t reg,uint8_t *data,uint8_t len) {
    return sensorBus && sensorBus->write(addr,reg,data,len) ? 0 : -1;
}
uint32_t sensorHal(SensorCommCustomHal::Operation op,void *first,void *) {
    switch(op) {
        case SensorCommCustomHal::OP_MILLIS: return millis();
        case SensorCommCustomHal::OP_DELAY: delay(uint32_t(reinterpret_cast<uintptr_t>(first))); return 0;
        case SensorCommCustomHal::OP_DELAYMICROSECONDS: delayMicroseconds(uint32_t(reinterpret_cast<uintptr_t>(first))); return 0;
        default: return 0; // No sensor GPIO is wired on this board; IRQ pins are unused.
    }
}
}
bool Peripherals::begin(I2cBus &b) {
    bus=&b; queue=xQueueCreate(1,sizeof(HardwareState));
    if(!queue) return false;
    HardwareState initial; xQueueOverwrite(queue,&initial);
    if(xTaskCreate(task,"petey-sensors",6144,this,1,nullptr)!=pdPASS) { vQueueDelete(queue);queue=nullptr;return false; }
    return true;
}
void Peripherals::task(void *p) { static_cast<Peripherals*>(p)->run(); }
void Peripherals::run() {
    HardwareState s;
    XPowersPMU power;
    SensorQMI8658 imu;
    SensorPCF85063 rtc;
    setenv("TZ",PETEY_TIMEZONE,1); tzset();
    sntp_set_time_sync_notification_cb(timeSync);
    {
        BusLock lock(*bus,2000,"sensor-init");
        if(lock) {
            sensorBus=bus;
            s.power.present=power.begin(board::pmic,powerRead,powerWrite);
            if(s.power.present) {
                // Preserve the board's rail and charging configuration. No assumed LiPo capacity.
                power.enableBattDetection(); power.enableBattVoltageMeasure(); power.enableVbusVoltageMeasure();
                // The AXP2101 handles its PWRON key even when the ESP32 is busy.
                // 0x22[1] enables a long-press shutdown; [0]=0 selects OFF,
                // not restart. 0x27[3:2]=01 makes OFFLEVEL six seconds.
                // Change only those fields and verify both writes. A short
                // press still starts the board from battery power.
                uint8_t off=0,timing=0;
                if(bus->read(board::pmic,XPOWERS_AXP2101_PWROFF_EN,&off,1) &&
                   bus->read(board::pmic,XPOWERS_AXP2101_IRQ_OFF_ON_LEVEL_CTRL,&timing,1)) {
                    const uint8_t desiredOff=(off|0x02u)&~0x01u;
                    const uint8_t desiredTiming=(timing&~0x0Cu)|0x04u;
                    bool wrote=(off==desiredOff || bus->write(board::pmic,XPOWERS_AXP2101_PWROFF_EN,&desiredOff,1)) &&
                               (timing==desiredTiming || bus->write(board::pmic,XPOWERS_AXP2101_IRQ_OFF_ON_LEVEL_CTRL,&desiredTiming,1));
                    uint8_t actualOff=0,actualTiming=0;
                    s.power.buttonOffReady=wrote &&
                        bus->read(board::pmic,XPOWERS_AXP2101_PWROFF_EN,&actualOff,1) &&
                        bus->read(board::pmic,XPOWERS_AXP2101_IRQ_OFF_ON_LEVEL_CTRL,&actualTiming,1) &&
                        (actualOff&0x03u)==0x02u && (actualTiming&0x0Cu)==0x04u;
                }
                if(!s.power.buttonOffReady) Serial.println("POWER: PWR key shutdown configuration could not be verified");
            }
            s.motion.present=imu.begin(sensorTransfer,sensorHal,board::imu);
            if(s.motion.present) {
                imu.configAccelerometer(SensorQMI8658::ACC_RANGE_4G,SensorQMI8658::ACC_ODR_62_5Hz,SensorQMI8658::LPF_MODE_0);
                imu.configGyroscope(SensorQMI8658::GYR_RANGE_256DPS,SensorQMI8658::GYR_ODR_56_05Hz,SensorQMI8658::LPF_MODE_0);
                imu.enableAccelerometer(); imu.enableGyroscope();
                // A known state: no SyncSample, AHB clock gating at its default.
                // The gating is set by command rather than a register, and a
                // soft reset may not undo it; the IMU keeps power across the
                // ESP32's resets and reflashes.
                imu.disableLockingMechanism();
            }
            s.rtc=rtc.begin(sensorTransfer);
            s.rtcValid=s.rtc && rtc.isClockIntegrityGuaranteed();
            if(s.rtcValid) {
                auto d=rtc.getDateTime();
                // RTC stores UTC. Do not use local mktime or overwrite with build time.
                const auto epoch=utcEpoch(d.getYear(),d.getMonth(),d.getDay(),d.getHour(),d.getMinute(),d.getSecond());
                if(epoch) {
                    timeval tv{time_t(epoch),0};
                    if(time(nullptr)<1704067200) settimeofday(&tv,nullptr);
                } else s.rtcValid=false;
            }
            Wire.setClock(i2cClockHz); Wire.setTimeOut(i2cTimeoutMs); Wire.setTimeout(i2cReadTimeoutMs);
        }
    }
    xQueueOverwrite(queue,&s);
    // Built-in assets remain usable without a card. Never format, write test files, or scan it at boot.
    s.sd=SD_MMC.setPins(board::sdClock,board::sdCommand,board::sdData) && SD_MMC.begin("/sdcard",true,false,20000);
    if(s.sd) s.sdMegabytes=SD_MMC.cardSize()/(1024*1024);
    uint32_t powerAt=millis()-2000;
    const bool pmicDetected=s.power.present;
    unsigned pmicMisses=0;
    for(;;) {
        const uint32_t now=millis();
        if(!busWanted.load()) { vTaskDelay(pdMS_TO_TICKS(100)); continue; }
        // One device operation per lock. Holding the bus across a whole sensor
        // sweep let a single slow transfer starve the 8 ms touch sampler, and
        // this task can be preempted for a long time by the radios while it
        // owns a lock that touch is waiting on.
        if(s.motion.present) {
            bool fresh=false;
            { BusLock lock(*bus,3,"imu-ready"); if(lock) fresh=imu.getDataReady(); }
            IMUdata a{},g{};
            bool ok=false;
            // Accelerometer and gyroscope in one 12-byte read (0x35 AX_L to
            // 0x40 GZ_H): one transfer on the shared bus instead of two. About
            // 6% of IMU data reads are cut off mid-byte with the IMU left
            // holding SDA low (I2cBus clears it); see VALIDATION.md for what
            // was ruled out.
            if(fresh) {
                uint8_t raw[12];
                { BusLock lock(*bus,3,"imu-motion"); ok=lock && bus->read(board::imu,0x35,raw,sizeof(raw)); }
                if(ok) {
                    auto word=[&](int i){return float(int16_t(uint16_t(raw[2*i+1])<<8|raw[2*i]));};
                    const float as=imu.getAccelerometerScales(),gs=imu.getGyroscopeScales();
                    a.x=word(0)*as;a.y=word(1)*as;a.z=word(2)*as;g.x=word(3)*gs;g.y=word(4)*gs;g.z=word(5)*gs;
                }
            }
            if(ok) {
                s.motion.x=a.x;s.motion.y=a.y;s.motion.z=a.z;
                s.motion.gx=g.x;s.motion.gy=g.y;s.motion.gz=g.z;s.motion.at=now;s.motion.valid=true;
            }
        }
        if(now-powerAt>=5000) {
            powerAt=now;
            // Housekeeping waits patiently for the bus but never holds it long.
            // Each XPowersLib call is several register reads with no error
            // channel, so a whole sweep under one lock could own the bus for
            // over a second on a bad day while touch sampled nothing.
            const auto step=[&](const char *what,auto &&operation) { BusLock lock(*bus,20,what); if(lock) operation(); };
            if(pmicDetected) {
                // Read the chip identity first, so a missing PMIC cannot be
                // reported as a charged battery. This used to call probe(), but
                // IDF's bare-address probe is the operation the shared bus was
                // crashing inside; an ordinary register read answers the same
                // question over the path every other device uses.
                uint8_t identity=0; bool alive=false;
                step("pmic-id",[&]{ alive=bus->read(board::pmic,XPOWERS_AXP2101_IC_TYPE,&identity,1); });
                // One refused read is bus noise, not a PMIC that fell off the
                // board. Reporting absent on the first miss made the power
                // readout blink to "--" every few minutes for no real reason.
                pmicMisses=alive?0:pmicMisses+1;
                if(alive) {
                    s.power.present=true;
                    step("pmic-batt",[&]{ s.power.battery=power.isBatteryConnect(); });
                    step("pmic-usb",[&]{ s.power.usb=power.isVbusIn(); });
                    step("pmic-charge",[&]{ s.power.charging=power.isCharging(); });
                    step("pmic-percent",[&]{ s.power.percent=s.power.battery?power.getBatteryPercent():-1; });
                    step("pmic-volts",[&]{ s.power.millivolts=s.power.battery?power.getBattVoltage():0; });
                    if(s.power.percent>100 || s.power.percent<0) s.power.percent=-1;
                } else if(pmicMisses>=3) s.power={};
                // Between one miss and three, keep the last good reading rather
                // than re-reading registers that are about to fail the same way
                // and overwrite a real battery percentage with a failure default.
            }
            if(s.rtc && synced.exchange(false)) {
                step("rtc-set",[&]{
                    time_t t=time(nullptr);struct tm utc{};gmtime_r(&t,&utc);
                    rtc.setDateTime(utc);s.rtcValid=rtc.isClockIntegrityGuaranteed();
                });
            }
        }
        if(now-s.motion.at>1000) s.motion.valid=false;
        // The UI consumes motion at 10 Hz. Polling the shared I2C bus at
        // ~31 Hz only starves brief touch samples without improving the face.
        xQueueOverwrite(queue,&s);vTaskDelay(pdMS_TO_TICKS(periodMs.load()));
    }
}
}
