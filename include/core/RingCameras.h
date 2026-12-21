#pragma once
#include <cstdint>

namespace desktop {
enum class RingStatus {Unconfigured, Offline, Finding, Empty, Connecting, Live, SignIn, Denied, Unavailable, Ended};
struct RingView {
    static constexpr unsigned maxCameras=32, width=512, height=288;
    RingStatus status=RingStatus::Unconfigured;
    unsigned count=0;
    int selected=-1;
    char name[64]{};
    const uint8_t *pixels=nullptr;
    uint32_t frame=0;
};

class RingActions {
public:
    virtual void open(bool active)=0;
    virtual void select(unsigned index)=0;
    virtual RingView view()=0;
};
}
