#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
namespace desktop {
// Hands-free wake word, entirely on the P4. Espressif's audio front end
// combines both microphones (speech enhancement), and a WakeNet neural model
// listens for the phrase. No audio leaves the board until Petey has been woken.
//
// The assistant worker feeds blocks while it is idle; a small task on core 1
// runs the model and raises `detected`.
class WakeEngine {
public:
    bool begin();                                  // false when the build or flash has no model
    bool ready() const {return ready_;}
    const char *phrase() const {return phrase_;}
    size_t blockFrames() const {return block_;}    // stereo frames per feed()
    void feed(const int16_t *stereo);              // exactly blockFrames() interleaved frames
    void reset();                                  // drop buffered audio after a gap in feeding
    bool detected() {return detected_.exchange(false);}
private:
    bool ready_=false;
    size_t block_=0;
    char phrase_[24]{};
    std::atomic<bool> detected_{false};
    std::atomic<unsigned> fedFrames_{0};
    unsigned fetchFrames_=0;
    void *task_=nullptr;
    const void *interface_=nullptr;
    void *engine_=nullptr;
    void run();
};
}
