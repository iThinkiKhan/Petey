#include "services/HttpTransport.h"
#include "esp_http_client.h"
#include "esp_timer.h"
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <strings.h>

namespace desktop {
namespace {
struct Headers {char type[80]{};bool invalid=false;};
esp_err_t header(esp_http_client_event_t *event) {
    if(event->event_id==HTTP_EVENT_ON_HEADER && event->header_key && event->header_value) {
        auto &headers=*static_cast<Headers*>(event->user_data);
        if(!strcasecmp(event->header_key,"Content-Type")) {
            if(std::strlen(event->header_value)>=sizeof(headers.type)) headers.invalid=true;
            else std::snprintf(headers.type,sizeof(headers.type),"%s",event->header_value);
        }
    }
    return ESP_OK;
}
bool mediaType(const char *actual,const char *expected) {const size_t n=std::strcspn(actual,";");return std::strlen(expected)==n && !strncasecmp(actual,expected,n);}
}
bool HttpTransport::exchange(const char *method,const char *url,const char *type,const uint8_t *body,size_t size,
    uint8_t *out,size_t capacity,HttpResult &result,const std::atomic<uint32_t> &generation,uint32_t token,
    unsigned timeoutMs,bool deferred,bool cleanup) {
    result={};
    if(!method || !url || !*url || std::strlen(url)>=384 || !out || !capacity || (size && !body) || (authenticated_ && !token_[0])) return false;
    const bool secure=!std::strncmp(url,"https://",8);
    if((!secure && std::strncmp(url,"http://",7)) || (secure && !rootCa_[0])) return false;
    for(const char *c=url;*c;++c) if(static_cast<unsigned char>(*c)<=32 || *c==127) return false;
    for(const char *c=token_;*c;++c) if(static_cast<unsigned char>(*c)<33 || *c>126) return false;
    char authorization[384]{};
    if(std::strlen(token_)+8>=sizeof(authorization)) return false;
    std::snprintf(authorization,sizeof(authorization),"Bearer %s",token_);
    Headers headers;
    esp_http_client_config_t cfg{};cfg.url=url;cfg.timeout_ms=timeoutMs;cfg.disable_auto_redirect=true;
    cfg.cert_pem=secure?rootCa_:nullptr;cfg.event_handler=header;cfg.user_data=&headers;
    cfg.buffer_size=1024;cfg.buffer_size_tx=1024;
    auto client=esp_http_client_init(&cfg);
    if(!client) {std::memset(authorization,0,sizeof(authorization));return false;}
    const auto start=esp_timer_get_time();
    auto current=[&](){return (cleanup || generation.load()==token) && esp_timer_get_time()-start<int64_t(timeoutMs)*1000;};
    auto finish=[&](bool ok){esp_http_client_close(client);esp_http_client_cleanup(client);std::memset(authorization,0,sizeof(authorization));return ok;};
    esp_http_client_set_method(client,!std::strcmp(method,"POST")?HTTP_METHOD_POST:!std::strcmp(method,"DELETE")?HTTP_METHOD_DELETE:HTTP_METHOD_GET);
    if(authenticated_) esp_http_client_set_header(client,"Authorization",authorization);
    esp_http_client_set_header(client,"Accept",!std::strcmp(type,"text/plain")?"audio/wav":"application/json");
    esp_http_client_set_header(client,"Connection","close");
    char identifier[16];std::snprintf(identifier,sizeof(identifier),"%lu",static_cast<unsigned long>(token));
    esp_http_client_set_header(client,"X-Petey-Request-ID",identifier);
    if(*type) esp_http_client_set_header(client,"Content-Type",type);
    if(deferred) esp_http_client_set_header(client,"Prefer","respond-async");
    if(!current() || esp_http_client_open(client,static_cast<int>(size))!=ESP_OK) return finish(false);
    size_t at=0;
    while(at<size && current()) {
        const int n=esp_http_client_write(client,reinterpret_cast<const char*>(body+at),static_cast<int>(std::min<size_t>(1024,size-at)));
        if(n<=0) return finish(false);
        at+=static_cast<size_t>(n);
    }
    if(at!=size || !current()) return finish(false);
    const int64_t length=esp_http_client_fetch_headers(client);result.status=esp_http_client_get_status_code(client);
    if(!current() || headers.invalid || esp_http_client_is_chunked_response(client)) return finish(false);
    if(result.status==204 && cleanup) return finish(true);
    if(result.status!=200 && result.status!=202) return finish(false);
    const char *expected=!std::strcmp(type,"text/plain")?"audio/wav":"application/json";
    if(length<=0 || uint64_t(length)>capacity || !mediaType(headers.type,expected)) return finish(false);
    // Header wait uses the service budget; body reads check cancellation at most
    // once per bounded read timeout. No redirects or unbounded chunked bodies.
    esp_http_client_set_timeout_ms(client,1000);at=0;
    while(at<static_cast<size_t>(length) && current()) {
        const int n=esp_http_client_read(client,reinterpret_cast<char*>(out+at),static_cast<int>(std::min<size_t>(1024,static_cast<size_t>(length)-at)));
        if(n<=0) return finish(false);
        at+=static_cast<size_t>(n);
    }
    if(at!=static_cast<size_t>(length) || !current() || !esp_http_client_is_complete_data_received(client)) return finish(false);
    result.bytes=at;return finish(true);
}
}
