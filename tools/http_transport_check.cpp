#include "services/HttpTransport.h"
#include "esp_http_client.h"
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstring>
#include <map>
#include <string>
#include <cstdio>

namespace {
struct Fake {
    esp_http_client_config_t config{};esp_http_client_method_t method=HTTP_METHOD_GET;
    std::map<std::string,std::string> headers;
    std::string body="{}",media="application/json",sent;
    int status=200,declared=2,cleanup=0,opens=0;size_t at=0;
    bool chunked=false,cancelWrite=false;std::atomic<uint32_t> *generation=nullptr;
} fake;
}
int64_t esp_timer_get_time(){return 1000;}
esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *config){fake.config=*config;return &fake;}
esp_err_t esp_http_client_set_method(esp_http_client_handle_t,esp_http_client_method_t method){fake.method=method;return ESP_OK;}
esp_err_t esp_http_client_set_header(esp_http_client_handle_t,const char *key,const char *value){fake.headers[key]=value;return ESP_OK;}
esp_err_t esp_http_client_open(esp_http_client_handle_t,int length){++fake.opens;fake.headers["Write-Length"]=std::to_string(length);return ESP_OK;}
int esp_http_client_write(esp_http_client_handle_t,const char *body,int size){fake.sent.append(body,size);if(fake.cancelWrite) ++*fake.generation;return size;}
int64_t esp_http_client_fetch_headers(esp_http_client_handle_t){
    char key[]="Content-Type";
    esp_http_client_event_t event{HTTP_EVENT_ON_HEADER,key,fake.media.data(),fake.config.user_data};fake.config.event_handler(&event);return fake.declared;
}
int esp_http_client_get_status_code(esp_http_client_handle_t){return fake.status;}
bool esp_http_client_is_chunked_response(esp_http_client_handle_t){return fake.chunked;}
esp_err_t esp_http_client_set_timeout_ms(esp_http_client_handle_t,int){return ESP_OK;}
int esp_http_client_read(esp_http_client_handle_t,char *out,int size){size=std::min<int>(size,static_cast<int>(fake.body.size()-fake.at));std::memcpy(out,fake.body.data()+fake.at,size);fake.at+=size;return size;}
bool esp_http_client_is_complete_data_received(esp_http_client_handle_t){return fake.at==fake.body.size();}
esp_err_t esp_http_client_close(esp_http_client_handle_t){return ESP_OK;}
esp_err_t esp_http_client_cleanup(esp_http_client_handle_t){++fake.cleanup;return ESP_OK;}

int main() {
    desktop::HttpTransport transport;transport.configure("test-token","");
    std::atomic<uint32_t> generation{7};desktop::HttpResult result;uint8_t response[64]{};
    auto request=[&](const char *url="http://fixture/v1/transcribe",const char *method="POST",bool cleanup=false){return transport.exchange(method,url,"audio/wav",reinterpret_cast<const uint8_t*>("1234"),4,response,sizeof(response),result,generation,7,8000,true,cleanup);};
    assert(request());assert(fake.sent=="1234" && fake.headers["Write-Length"]=="4");
    assert(fake.headers["Authorization"]=="Bearer test-token" && fake.headers["X-Petey-Request-ID"]=="7" && fake.headers["Prefer"]=="respond-async");
    assert(fake.config.disable_auto_redirect && fake.cleanup==1 && result.bytes==2);
    fake={};fake.status=302;assert(!request());assert(fake.cleanup==1);
    fake={};fake.declared=65;assert(!request());assert(!fake.at);
    fake={};fake.declared=-1;assert(!request());
    fake={};fake.chunked=true;assert(!request());
    fake={};fake.media="text/html";assert(!request());
    fake={};fake.body="{";assert(!request()); // truncated fixed-length body
    fake={};fake.cancelWrite=true;fake.generation=&generation;assert(!request());assert(generation==8 && !fake.at);
    fake={};fake.status=204;fake.declared=0;assert(request("http://fixture/jobs/retire","DELETE",true));assert(result.status==204);
    fake={};assert(!request("https://fixture/v1/transcribe"));assert(!fake.opens); // no root CA
    generation=7;fake={};assert(!request("http://fixture/\r\ninjected"));assert(!fake.opens);
    fake={};transport.configure("","");assert(!request());assert(!fake.opens);
    fake={};transport.configure("","",false);assert(request());assert(!fake.headers.count("Authorization"));
    std::puts("PASS: actual ESP HTTP adapter headers/auth/request IDs, fixed lengths, redirect refusal, truncation, caps, cancellation, retirement and TLS configuration");
}
