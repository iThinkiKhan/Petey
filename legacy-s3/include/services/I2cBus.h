#pragma once
#include <Wire.h>
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
namespace petey {
// A transfer that the Arduino wrapper abandons mid-flight leaves the IDF
// master driver holding a stale receive pointer, and the next interrupt for
// that transfer stores through it and panics the chip. Allow enough time for
// any device on this board to finish; a healthy transfer takes under a
// millisecond, so this bound is only ever reached by a transfer already lost.
inline constexpr uint16_t i2cTimeoutMs = 50;
// Two different timeouts with nearly the same name govern one Wire call.
// setTimeOut() bounds the I2C transaction above; setTimeout() is the inherited
// Stream one that bounds readBytes(), and it defaults to a full second.
// XPowersLib and SensorLib both ignore what requestFrom() returned and call
// readBytes() anyway, so a single failed sensor register read sat on the shared
// bus for 1023 ms with the touch sampler waiting behind it. Measured on the
// board: that is where multi-second gaps between touch samples came from.
inline constexpr uint16_t i2cReadTimeoutMs = 10;
// Measured on the board: 100 kHz did not reduce the controller errors at all
// and doubled the share of touch samples lost waiting for the bus, because
// every transfer occupies it four times as long.
inline constexpr uint32_t i2cClockHz = 400000;
class I2cBus {
public:
    bool begin();
    bool take(uint32_t ms=30,const char *what="?") {
        if(!mutex) return false;
        if(xSemaphoreTakeRecursive(mutex,pdMS_TO_TICKS(ms))!=pdTRUE) {
            // Name whoever we gave up waiting behind. A starved touch sampler
            // should say which task it lost the bus to, not just that it did.
            TaskHandle_t holder=xSemaphoreGetMutexHolder(mutex);
            blocker=holder?pcTaskGetName(holder):"none";
            return false;
        }
        if(++depth==1) { heldFrom=millis(); heldBy=what; }
        return true;
    }
    void give() {
        // Longest uninterrupted ownership, and the operation that did it. A
        // touch sampler that cannot get the bus is being starved by this.
        if(depth && --depth==0) {
            const uint32_t held=millis()-heldFrom;
            if(held>maxHoldMs.load()) { maxHoldMs=held; worst=heldBy; }
        }
        xSemaphoreGiveRecursive(mutex);
    }
    const char *longestHolder() const { return worst.load(); }
    uint32_t longestHoldMs() const { return maxHoldMs.load(); }
    // Clears the hold peak so a reading can exclude one-time boot initialization.
    void resetPeak() { maxHoldMs=0; worst="none"; }
    const char *lastBlocker() const { return blocker.load(); }
    bool read(uint8_t addr,uint8_t reg,uint8_t *data,size_t n);
    bool write(uint8_t addr,uint8_t reg,uint8_t value);
    // Register write carrying a payload, and the two register-less forms the
    // sensor drivers need. Every one checks each step and abandons the transfer
    // rather than issuing a receive for a write that never happened.
    bool write(uint8_t addr,uint8_t reg,const uint8_t *data,size_t n);
    bool readRaw(uint8_t addr,uint8_t *data,size_t n);
    bool writeRaw(uint8_t addr,const uint8_t *data,size_t n);
    bool probe(uint8_t addr);
    bool resetDisplay();
    // Records the outcome of one completed bus operation and rebuilds the
    // controller after a sustained run of failures. Callers that drive Wire
    // directly report through here too, so one wedged device is recovered no
    // matter which task noticed. Call it with the lock held.
    void observe(bool ok);
    // Controller rebuild is a big hammer on a bus five other devices share.
    // Toggleable so the maintenance console can prove it helps rather than hurts.
    void allowRecovery(bool on) { recoveryEnabled=on; }
    // Clock a sensor that is holding SDA low free at the first failure of a
    // run; see observe(). Toggleable for A/B windows on the maintenance console.
    void allowBusClear(bool on) { busClear=on; }
    // Arduino's i2c-ng wrapper has i2c_master_bus_wait_all_done() commented out
    // after every transfer, with the note "is it needed with sync transactions?".
    // Measured on the board, it is: touch alone runs clean indefinitely, and
    // adding any second device address produces controller faults. This is the
    // settle time inserted when the target address changes.
    void settleTime(uint32_t us) { settleUs=us>2000?2000:us; }
    uint32_t settleTime() const { return settleUs.load(); }
    uint32_t failures() const { return failureCount.load(); }
    uint32_t recoveries() const { return recoveryCount.load(); }
    // The most recent failures, oldest first: when, which device and register,
    // which step (see I2cBus.cpp), Wire's code, and who held the lock. Counts
    // alone never said which device starts a burst of faults.
    void printFailures(Print &out) const;
private:
    // A failure's duration and the SDA/SCL levels just after it tell a refusal
    // (fast, lines high) from a device holding the bus (slow, a line low).
    struct Failure { uint32_t at,us,selectUs; uint8_t addr,reg; char step; uint8_t code,lines,before; const char *holder; };
    static constexpr unsigned failureLogSize=32;
    Failure failureLog[failureLogSize]{};uint32_t failureLogged=0,opStarted=0,selectDone=0;uint8_t linesBefore=3;
    void note(uint8_t addr,uint8_t reg,char step,uint8_t code=0);
    // Re-initializes the controller after it latches an error state. This tears
    // the bus down for everyone, so only observe() is allowed to call it.
    bool recover();
    bool clearBus();
    std::atomic<bool> busClear{true};std::atomic<uint32_t> clearCount{0},clearedCount{0};
    SemaphoreHandle_t mutex=nullptr;
    // Serialises the address change; see settleTime().
    void settle(uint8_t addr);
    std::atomic<bool> recoveryEnabled{true};
    std::atomic<uint32_t> settleUs{0};
    uint8_t lastAddress=0xff;
    std::atomic<uint32_t> failureCount{0},recoveryCount{0},maxHoldMs{0};
    std::atomic<const char*> blocker{"none"},worst{"none"};
    const char *heldBy="?";
    uint32_t consecutive=0,recoveredAt=0,heldFrom=0,depth=0;
};
struct BusLock {
    I2cBus &bus; bool held;
    explicit BusLock(I2cBus &b,uint32_t ms=30,const char *what="?"):bus(b),held(b.take(ms,what)) {}
    ~BusLock() { if(held) bus.give(); }
    explicit operator bool() const { return held; }
};
}
