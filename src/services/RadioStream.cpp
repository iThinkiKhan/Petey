#include "services/RadioStream.h"
#include "ServiceConfig.h"

namespace desktop {
void RadioStream::disconnect() {
    if(client_) {esp_http_client_cleanup(client_);client_=nullptr;}
    have_=0;
}

void RadioStream::close() {
    disconnect();khz_=retryAt_=0;status_=RadioStatus::Stopped;
}

bool RadioStream::connect(uint32_t khz) {
    status_=RadioStatus::Offline;
    char url[220],authorization[144];
    const auto channel=radioChannel(khz);
    if(!validRadioChannel(channel) || !PETEY_RADIO_URL[0] || !PETEY_RADIO_TOKEN[0]) {
        status_=RadioStatus::Configuration;return false;
    }
    const auto &band=radioBands[unsigned(channel.mode)];
    const int length=std::snprintf(url,sizeof(url),"%s/v1/listen?khz=%lu&mode=%s",PETEY_RADIO_URL,(unsigned long)khz,band.wire);
    const int authLength=std::snprintf(authorization,sizeof(authorization),"Bearer %s",PETEY_RADIO_TOKEN);
    if(length<0 || size_t(length)>=sizeof(url) || authLength<0 || size_t(authLength)>=sizeof(authorization)) {
        status_=RadioStatus::Configuration;return false;
    }
    esp_http_client_config_t config{};
    config.url=url;config.timeout_ms=2400;config.buffer_size=1536;config.disable_auto_redirect=true;
    client_=esp_http_client_init(&config);
    if(!client_ || esp_http_client_set_header(client_,"Authorization",authorization)!=ESP_OK ||
       esp_http_client_open(client_,0)!=ESP_OK || esp_http_client_fetch_headers(client_)<0) return false;
    switch(esp_http_client_get_status_code(client_)) {
    case 200:esp_http_client_set_timeout_ms(client_,650);status_=RadioStatus::Connecting;return true;
    case 202:status_=RadioStatus::Connecting;break;
    case 409:status_=RadioStatus::Busy;break;
    case 503:status_=RadioStatus::NoReceiver;break;
    case 401:case 403:status_=RadioStatus::Configuration;break;
    default:break;
    }
    return false;
}

bool RadioStream::read(uint32_t khz,uint32_t now) {
    if(khz_!=khz) {close();khz_=khz;}
    if(!client_) {
        if(retryAt_ && int32_t(now-retryAt_)<0) return false;
        if(!connect(khz)) {disconnect();retryAt_=now+(status_==RadioStatus::Connecting?1000:4500);return false;}
    }
    const int n=esp_http_client_read(client_,reinterpret_cast<char*>(frame_.data()+have_),frame_.size()-have_);
    if(n<=0) {
        status_=RadioStatus::NoSignal;disconnect();retryAt_=now+3000;return false;
    }
    have_+=size_t(n);
    if(have_!=frame_.size()) return false;
    have_=0;++serial_;status_=RadioStatus::Playing;return true;
}

void RadioStream::spectrum(RadioSignal &out) const {
    std::copy_n(frame_.begin(),RadioSignal::bins,out.levels.begin());
    out.serial=serial_;
}
}
