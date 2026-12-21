#pragma once
#include <cstdint>
namespace desktop {
// Petey's 103665 3000 mAh lithium cell, as seen through the board's divider.
// Waveshare ESP32-P4-WIFI6-Touch-LCD-4.3 schematic: BAT -> R12 200K -> BAT_ADC
// (GPIO20, ADC1) -> R15 100K -> GND, so the cell is three times the pin.
// The ETA6098 charger's STAT pin only drives an LED, so charging is inferred
// from the voltage: it jumps when USB power arrives and climbs while charging.
struct BatterySnapshot {
    bool valid=false;      // a measurement exists (false on the host and before the first sample)
    bool present=false;    // a plausible cell voltage
    bool charging=false;   // inferred: voltage stepped up, is climbing, or sits at the charger's 4.2 V
    uint16_t millivolts=0; // filtered cell voltage
    uint8_t percent=0;
};
// Resting-voltage curve for a single Li-ion/LiPo cell (mV -> %).
inline uint8_t batteryPercent(uint32_t mv) {
    static constexpr uint16_t volts[]={3400,3610,3690,3710,3730,3750,3770,3790,3800,3820,3840,3850,3870,3910,3950,3980,4020,4080,4110,4150,4200};
    static constexpr uint8_t level[]={0,5,10,15,20,25,30,35,40,45,50,55,60,65,70,75,80,85,90,95,100};
    constexpr unsigned n=sizeof(volts)/sizeof(volts[0]);
    if(mv<=volts[0]) return 0;
    if(mv>=volts[n-1]) return 100;
    for(unsigned i=1;i<n;++i) if(mv<volts[i])
        return uint8_t(level[i-1]+(mv-volts[i-1])*(level[i]-level[i-1])/(volts[i]-volts[i-1]));
    return 100;
}
// Turns raw once-a-second cell readings into a steady gauge.
// Charging is inferred two ways:
//  - a step between 30 s samples: USB arriving or leaving moves the cell by the
//    charge current times its resistance;
//  - a slow trend: on 2026-12-02, on USB with the charge LED lit at 72%, the cell
//    rose only about 1.2 mV a minute, because Petey uses most of the charge current.
//    On battery it falls steadily. So the trend needs six to ten minutes to decide.
class BatteryGauge {
public:
    static constexpr uint32_t bucketMs=30000;   // trend sample spacing
    static constexpr unsigned buckets=21;       // ten minutes of trend
    static constexpr unsigned minBuckets=13;    // decide on at least six minutes
    static constexpr int stepMv=30;             // jump between samples = plug in / pull out
    static constexpr float rateMvPerMin=0.5f;   // sustained rise = charging, fall = on battery
    static constexpr uint32_t fullMv=4180;      // only reachable with the charger holding it up
    static constexpr uint32_t minMv=2800,maxMv=4500;
    void add(uint32_t now,uint32_t mv) {
        if(!seeded_) {filtered_=float(mv);seeded_=true;bucketAt_=now;push(mv);}
        else filtered_+=(float(mv)-filtered_)*0.1f; // about a 10 s time constant at 1 Hz
        if(uint32_t(now-bucketAt_)>=bucketMs) {bucketAt_=now;push(uint32_t(filtered_+0.5f));}
        const uint32_t v=uint32_t(filtered_+0.5f);
        snap_.valid=true;
        snap_.present=v>=minMv && v<=maxMv;
        snap_.millivolts=uint16_t(v>65535?65535:v);
        snap_.percent=snap_.present?batteryPercent(v):0;
        if(!snap_.present) {snap_.charging=false;return;}
        if(count_>=2) {
            const int step=int(at(count_-1))-int(at(count_-2));
            if(step>=stepMv) charging_=true;
            else if(step<=-stepMv) charging_=false;
        }
        if(count_>=minBuckets) {
            if(rate_>=rateMvPerMin) charging_=true;
            else if(rate_<=-rateMvPerMin && v<fullMv) charging_=false;
        }
        snap_.charging=charging_ || v>=fullMv;
    }
    const BatterySnapshot &snapshot() const {return snap_;}
    // mV per minute over the trend window; 0 until there are six minutes of it.
    float trend() const {return count_>=minBuckets?rate_:0.0f;}
private:
    // i-th oldest bucket in the window.
    uint16_t at(unsigned i) const {return trend_[(head_+buckets-count_+i)%buckets];}
    void push(uint32_t mv) {
        trend_[head_]=uint16_t(mv);head_=(head_+1)%buckets;if(count_<buckets) ++count_;
        if(count_>=minBuckets) {
            // Average three samples at each end against the ADC's last-bit noise.
            const float first=(at(0)+at(1)+at(2))/3.0f,last=(at(count_-1)+at(count_-2)+at(count_-3))/3.0f;
            rate_=(last-first)/(float(count_-3)*bucketMs/60000.0f);
        }
    }
    BatterySnapshot snap_;
    float filtered_=0,rate_=0;bool seeded_=false,charging_=false;
    uint32_t bucketAt_=0;
    uint16_t trend_[buckets]{};unsigned head_=0,count_=0;
};
}
