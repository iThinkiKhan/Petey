#pragma once
#include "core/Radio.h"
#include "esp_http_client.h"

namespace desktop {
// The audio worker owns the HTTP connection and delivers only complete frames.
class RadioStream {
public:
    static constexpr size_t audioBytes=640;
    bool read(uint32_t khz,uint32_t now);
    void close();
    RadioStatus status() const {return status_;}
    const uint8_t *pcm() const {return frame_.data()+RadioSignal::bins;}
    void spectrum(RadioSignal &out) const;
private:
    esp_http_client_handle_t client_=nullptr;
    uint32_t khz_=0,retryAt_=0,serial_=0;
    size_t have_=0;
    RadioStatus status_=RadioStatus::Stopped;
    std::array<uint8_t,RadioSignal::bins+audioBytes> frame_{};
    void disconnect();
    bool connect(uint32_t khz);
};
}
