#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace desktop {
struct FieldReport {
    bool connected=false, armed=false, lockout=false;
    uint32_t epoch=0, owner=0, robotMs=0, at=0, rejectedClient=0, rejectedSequence=0;
};
struct TrackCommand {
    uint32_t epoch=0, client=0, sequence=0, observedMs=0;
    int operation=0, power=25, left=0, right=0;
};
enum class DrivePhase {Idle, ArmRequested, Confirming, Driving, Stopping};

// Shared by the display and the field worker under the service lock.
struct FieldController {
    FieldReport field{};
    DrivePhase phase=DrivePhase::Idle;
    uint32_t client=1, sequence=0, armSequence=0, armAt=0, touchAt=0, frameAt=0, sessionEpoch=0;
    int power=25, left=0, right=0;
    bool open=false, hasFrame=false;
    bool live(uint32_t now) const {return open && hasFrame && now-frameAt<600;}
    bool linked(uint32_t now) const {return field.connected && now-field.at<250;}
    bool ready(uint32_t now) const {return phase==DrivePhase::Idle && live(now) && linked(now) && !field.armed && !field.lockout;}
    void arm(uint32_t now) {
        if(!ready(now)) return;
        left=right=0;armSequence=0;armAt=now;sessionEpoch=field.epoch;phase=DrivePhase::ArmRequested;
    }
    void stop() {
        left=right=0;
        if(phase==DrivePhase::ArmRequested) phase=DrivePhase::Idle;
        else if(phase!=DrivePhase::Idle) phase=DrivePhase::Stopping;
    }
    void observe(FieldReport next,uint32_t now) {
        if(!next.connected) {
            field.connected=false;stop();return;
        }
        field=next;
        if(phase==DrivePhase::Idle || phase==DrivePhase::Stopping) return;
        if(!linked(now) || field.epoch!=sessionEpoch || field.lockout ||
           (field.armed && field.owner!=client) ||
           (phase==DrivePhase::Driving && !field.armed) ||
           (armSequence && field.rejectedClient==client && field.rejectedSequence>=armSequence)) {
            stop();return;
        }
        if(phase==DrivePhase::Confirming && field.armed && field.owner==client) phase=DrivePhase::Driving;
    }
    bool next(uint32_t now,TrackCommand &out) {
        if(!open || !live(now) || !linked(now) || now-touchAt>=250 ||
           ((phase==DrivePhase::ArmRequested || phase==DrivePhase::Confirming) && now-armAt>=600)) stop();
        if(phase==DrivePhase::Stopping) {
            phase=DrivePhase::Idle;
            if(!field.epoch || field.epoch!=sessionEpoch || (field.armed && field.owner!=client)) return false;
            out={sessionEpoch,client,++sequence,field.robotMs,0,power,0,0};return true;
        }
        if(phase==DrivePhase::ArmRequested) {
            armSequence=++sequence;phase=DrivePhase::Confirming;
            out={sessionEpoch,client,sequence,field.robotMs,1,power,0,0};return true;
        }
        if(phase!=DrivePhase::Driving) return false;
        out={sessionEpoch,client,++sequence,field.robotMs,2,power,left*power/100,right*power/100};return true;
    }
};
struct PilotView {
    const uint8_t *pixels=nullptr;
    uint32_t frame=0;
    unsigned width=0,height=0,stride=0;
    bool live=false,ready=false,driving=false;
    const char *status="Waiting for robot Wi-Fi";
    bool mastReady=false,mastArmed=false;
    const char *mastStatus="Mast off";
};

inline void mixStick(int turn,int throttle,int &left,int &right) {
    const int l=throttle+turn,r=throttle-turn;
    const int scale=std::max({100,l,-l,r,-r});
    left=l*100/scale;right=r*100/scale;
}

inline int mastDirection(int value,int previous) {
    if(value>=20) return 1;
    if(value<=-20) return -1;
    return value>=-10 && value<=10?0:previous;
}

inline bool mastNudge(float angle,float low,float high,int direction,int step,int limit,int &target) {
    if(!std::isfinite(angle) || !std::isfinite(low) || !std::isfinite(high) ||
       low < -limit || high > limit || low > 0 || high < 0 || low>=high ||
       angle < low-0.05f || angle > high+0.05f) return false;
    target=std::clamp(int(std::lround(angle*10))+direction*step,
        int(std::lround(low*10)),int(std::lround(high*10)));
    return true;
}

class PilotActions {
public:
    virtual ~PilotActions()=default;
    virtual void open(bool active)=0;
    virtual void arm()=0;
    virtual void stop()=0;
    virtual void armMast() {}
    virtual void aim(int,int) {}
    virtual PilotView update(int left,int right,int power)=0;
};
}
