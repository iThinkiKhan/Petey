#pragma once
#include "Config.h"
#include <atomic>
#include <stddef.h>
#include <stdint.h>
namespace petey {
class LocalSpeech {
public:
    bool begin();
    const char *recognize(const int16_t *pcm,size_t samples,const std::atomic<uint32_t>& generation,uint32_t expected);
    bool ready() const {return initialized;}
private:
    bool attempted=false,initialized=false;
    void *implementation=nullptr;
};
}
