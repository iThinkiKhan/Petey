#include "services/BatteryMonitor.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_log.h"

namespace desktop {
namespace {
constexpr int batteryGpio=20;      // BAT_ADC on the Waveshare schematic
constexpr int dividerRatio=3;      // R12 200K over R15 100K
constexpr uint32_t sampleMs=1000,logMs=15000;
}
bool BatteryMonitor::begin() {
    adc_unit_t unit;adc_channel_t channel;
    if(adc_oneshot_io_to_channel(batteryGpio,&unit,&channel)!=ESP_OK) {ESP_LOGE("petey","Battery: GPIO%d is not an ADC pin",batteryGpio);return false;}
    adc_oneshot_unit_handle_t handle=nullptr;
    adc_oneshot_unit_init_cfg_t unitConfig{};unitConfig.unit_id=unit;unitConfig.ulp_mode=ADC_ULP_MODE_DISABLE;
    if(adc_oneshot_new_unit(&unitConfig,&handle)!=ESP_OK) {ESP_LOGE("petey","Battery: ADC unit %d unavailable",int(unit)+1);return false;}
    adc_oneshot_chan_cfg_t channelConfig{};channelConfig.atten=ADC_ATTEN_DB_12;channelConfig.bitwidth=ADC_BITWIDTH_DEFAULT;
    if(adc_oneshot_config_channel(handle,channel,&channelConfig)!=ESP_OK) {ESP_LOGE("petey","Battery: ADC channel setup failed");return false;}
    unit_=handle;channel_=int(channel);
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    adc_cali_handle_t cali=nullptr;
    adc_cali_curve_fitting_config_t caliConfig{};caliConfig.unit_id=unit;caliConfig.chan=channel;
    caliConfig.atten=ADC_ATTEN_DB_12;caliConfig.bitwidth=ADC_BITWIDTH_DEFAULT;
    if(adc_cali_create_scheme_curve_fitting(&caliConfig,&cali)==ESP_OK) cali_=cali;
#endif
    if(!cali_) ESP_LOGW("petey","Battery: no ADC calibration in eFuse; using the nominal scale");
    ESP_LOGI("petey","Battery gauge on GPIO%d (ADC%d channel %d), divider x%d",batteryGpio,int(unit)+1,channel_,dividerRatio);
    return true;
}
void BatteryMonitor::poll(BatterySnapshot &out,uint32_t now) {
    if(!unit_) return;
    if(sampled_ && uint32_t(now-lastSample_)<sampleMs) return;
    lastSample_=now;
    auto *handle=static_cast<adc_oneshot_unit_handle_t>(unit_);
    int sum=0,good=0;
    for(int i=0;i<16;++i) {int raw=0;if(adc_oneshot_read(handle,adc_channel_t(channel_),&raw)==ESP_OK) {sum+=raw;++good;}}
    if(!good) return;
    const int raw=sum/good;
    int pinMv=0;
    if(!cali_ || adc_cali_raw_to_voltage(static_cast<adc_cali_handle_t>(cali_),raw,&pinMv)!=ESP_OK) pinMv=raw*3300/4095;
    lastRaw_=raw;lastPinMv_=pinMv;
    gauge_.add(now,uint32_t(pinMv*dividerRatio));
    out=gauge_.snapshot();
    if(!sampled_ || uint32_t(now-lastLog_)>=logMs) {
        lastLog_=now;
        const int trend=int(gauge_.trend()*10.0f);
        ESP_LOGI("petey","Battery: %u mV filtered, pin %d mV (raw %d), %u%%, trend %s%d.%d mV/min%s%s",unsigned(out.millivolts),lastPinMv_,lastRaw_,unsigned(out.percent),
            trend<0?"-":"+",(trend<0?-trend:trend)/10,(trend<0?-trend:trend)%10,
            out.present?"":", no cell detected",out.charging?", charging":"");
    }
    sampled_=true;
}
}
