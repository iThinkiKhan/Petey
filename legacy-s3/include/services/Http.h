#pragma once
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <atomic>
namespace petey {
class Http {
public:
    HTTPClient request;
    bool begin(const String &url,unsigned timeout=3000);
    bool read(uint8_t *out,size_t length,unsigned deadlineMs,const std::atomic<uint32_t> *generation=nullptr,uint32_t expected=0);
    ~Http() { request.end(); }
private:
    WiFiClient plain;
    WiFiClientSecure tls;
};
}
