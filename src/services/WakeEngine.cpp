#include "services/WakeEngine.h"
#include "sdkconfig.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#if __has_include("esp_afe_sr_models.h")
#include "esp_afe_sr_models.h"
#include "esp_afe_config.h"
#include "esp_wn_models.h"
#include "model_path.h"
#define PETEY_WAKE_BUILT 1
#else
#define PETEY_WAKE_BUILT 0
#endif

namespace desktop {
#if PETEY_WAKE_BUILT
bool WakeEngine::begin() {
    srmodel_list_t *models=esp_srmodel_init("model");
    char *wakeModel=models?esp_srmodel_filter(models,ESP_WN_PREFIX,nullptr):nullptr;
    if(!wakeModel) {ESP_LOGW("petey","Wake word: no model in the 'model' partition; tap to talk still works");return false;}
    // "MM": two microphones, no playback reference. Petey doesn't listen while
    // he speaks, so echo cancellation is not needed.
    afe_config_t *config=afe_config_init("MM",models,AFE_TYPE_SR,AFE_MODE_HIGH_PERF);
    if(!config) {ESP_LOGE("petey","Wake word: front-end configuration failed");return false;}
    config->aec_init=false;
    config->wakenet_init=true;
    config->wakenet_model_name=wakeModel;
    config->wakenet_model_name_2=nullptr;
    config->memory_alloc_mode=AFE_MEMORY_ALLOC_MORE_PSRAM; // internal SRAM stays free for I2S DMA
    config->afe_perferred_core=1;
    config=afe_config_check(config);
    const esp_afe_sr_iface_t *afe=esp_afe_handle_from_config(config);
    esp_afe_sr_data_t *engine=afe?afe->create_from_config(config):nullptr;
    afe_config_free(config);
    if(!engine) {ESP_LOGE("petey","Wake word: front end did not start");return false;}
    const int block=afe->get_feed_chunksize(engine),channels=afe->get_feed_channel_num(engine);
    if(channels!=2 || block<=0 || block>1024) {
        ESP_LOGE("petey","Wake word: unexpected front-end format (%d frames, %d channels)",block,channels);
        afe->destroy(engine);return false;
    }
    // Computer is the acoustic trigger; a leading "Hey" is optional.
    char *words=esp_srmodel_get_wake_words(models,wakeModel);
    std::snprintf(phrase_,sizeof(phrase_),"%s",words?words:"wake word");
    for(char *c=phrase_;*c;++c) if(*c==',' || *c==';' || *c=='_') *c=' ';
    std::free(words);
    if(!std::strcmp(wakeModel,"wn9_computer_tts")) std::snprintf(phrase_,sizeof(phrase_),"Hey computer");
    interface_=afe;engine_=engine;block_=size_t(block);
    fetchFrames_=unsigned(afe->get_fetch_chunksize(engine));
    if(!fetchFrames_) {afe->destroy(engine);return false;}
    afe->print_pipeline(engine);
    TaskHandle_t detector=nullptr;
    if(xTaskCreatePinnedToCore([](void *self){static_cast<WakeEngine*>(self)->run();},"petey-wake",8192,this,3,&detector,1)!=pdPASS) {
        ESP_LOGE("petey","Wake word: detector task did not start");return false;
    }
    task_=detector;
    ready_=true;
    ESP_LOGI("petey","Wake word ready: \"%s\" (%s), %d-frame blocks from both microphones",phrase_,wakeModel,block);
    return true;
}
void WakeEngine::feed(const int16_t *stereo) {
    if(ready_) {
        static_cast<const esp_afe_sr_iface_t*>(interface_)->feed(static_cast<esp_afe_sr_data_t*>(engine_),stereo);
        fedFrames_.fetch_add(unsigned(block_));
        xTaskNotifyGive(static_cast<TaskHandle_t>(task_));
    }
}
void WakeEngine::reset() {
    fedFrames_=0;detected_=false;
    if(ready_) static_cast<const esp_afe_sr_iface_t*>(interface_)->reset_buffer(static_cast<esp_afe_sr_data_t*>(engine_));
}
void WakeEngine::run() {
    auto *afe=static_cast<const esp_afe_sr_iface_t*>(interface_);
    auto *engine=static_cast<esp_afe_sr_data_t*>(engine_);
    for(;;) {
        // Fetch only output backed by microphone input. With wake listening off
        // the task sleeps instead of polling/logging an empty AFE ring buffer.
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        unsigned frames=fedFrames_.load();
        while(frames>=fetchFrames_) {
            if(!fedFrames_.compare_exchange_weak(frames,frames-fetchFrames_)) continue;
            afe_fetch_result_t *result=afe->fetch_with_delay(engine,pdMS_TO_TICKS(200));
            if(result && result->ret_value!=ESP_FAIL && result->wakeup_state==WAKENET_DETECTED) {
                detected_=true;
                ESP_LOGI("petey","Wake word heard (word %d, channel %d, %.1f dBFS)",result->wake_word_index,result->trigger_channel_id,double(result->data_volume));
            }
            frames=fedFrames_.load();
        }
    }
}
#else
bool WakeEngine::begin() {ESP_LOGI("petey","Wake word is not part of this build");return false;}
void WakeEngine::feed(const int16_t *) {}
void WakeEngine::reset() {}
void WakeEngine::run() {}
#endif
}
