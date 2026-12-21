#include "services/LocalSpeech.h"
#include "core/SpeechCommands.h"
#if PETEY_ENABLE_OFFLINE_SPEECH
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_afe_sr_models.h>
#include <esp_mn_models.h>
#include <esp_mn_speech_commands.h>
#include <model_path.h>
extern "C" {
#include <flite_g2p.h>
}
#include <algorithm>
#include <cstdio>
namespace petey {
struct SpeechEngine {
    uint8_t *pack=nullptr;srmodel_list_t *models=nullptr;
    const esp_afe_sr_iface_t *afe=nullptr;esp_afe_sr_data_t *front=nullptr;
    const esp_mn_iface_t *mn=nullptr;model_iface_data_t *net=nullptr;
    int frame=0;bool commands=false;
    const int16_t *pcm=nullptr;size_t samples=0;
    const std::atomic<uint32_t> *generation=nullptr;uint32_t expected=0;
    std::atomic<bool> stop{false},feeding{false};
    static void feed(void *context) {
        auto &s=*static_cast<SpeechEngine*>(context);int16_t frame[1024];
        // Extra silent frames flush the AFE tail; the canonical PCM is untouched.
        for(size_t at=0;at<s.samples+size_t(s.frame)*8 && !s.stop && s.generation->load()==s.expected;at+=s.frame) {
            memset(frame,0,size_t(s.frame)*2);if(at<s.samples) memcpy(frame,s.pcm+at,std::min(size_t(s.frame),s.samples-at)*2);
            s.afe->feed(s.front,frame);vTaskDelay(1);
        }
        s.feeding=false;vTaskDelete(nullptr);
    }
    void release() {
        if(commands) esp_mn_commands_free();if(net) mn->destroy(net);if(front) afe->destroy(front);
        if(models) srmodel_host_deinit(models);free(pack);
    }
};
bool LocalSpeech::begin() {
    if(attempted) return initialized;attempted=true;
    auto *s=new(std::nothrow) SpeechEngine;if(!s) return false;
    auto fail=[&]() {s->release();delete s;return false;};
    // SD models are a durable library, not quota-managed cache. Never rewrite
    // the flash partition table or claim readiness when the pack is missing.
    FILE *f=fopen("/sdcard/petey/library/srmodels.bin","rb");if(!f) return fail();
    bool ok=fseek(f,0,SEEK_END)==0;long size=ok?ftell(f):0;rewind(f);
    if(size<=0 || size>4*1024*1024) {fclose(f);return fail();}
    s->pack=static_cast<uint8_t*>(heap_caps_malloc(size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    ok=s->pack && fread(s->pack,1,size,f)==size && !ferror(f);fclose(f);
    if(!ok || !supportedSpeechModelPack(s->pack,size)) return fail();
    s->models=srmodel_load(s->pack);if(!s->models) return fail();
    char *name=esp_srmodel_filter(s->models,ESP_MN_PREFIX,ESP_MN_ENGLISH);
    if(!name || strncmp(name,"mn7",3)) return fail();
    s->mn=esp_mn_handle_from_name(name);if(!s->mn) return fail();
    s->net=s->mn->create(name,6000);if(!s->net) return fail();
    if(esp_mn_commands_alloc(s->mn,s->net)!=ESP_OK) return fail();s->commands=true;
    for(unsigned i=0;i<sizeof(speechCommands)/sizeof(*speechCommands);++i) {
        char *phonemes=flite_g2p(speechCommands[i].spoken,1);if(!phonemes) return fail();
        const auto status=esp_mn_commands_phoneme_add(i+1,speechCommands[i].spoken,phonemes);free(phonemes);
        if(status!=ESP_OK) return fail();
    }
    if(esp_mn_commands_update()) return fail();
    afe_config_t *config=afe_config_init("M",s->models,AFE_TYPE_SR,AFE_MODE_LOW_COST);
    if(!config) return fail();
    if(!config->wakenet_model_name) {afe_config_free(config);return fail();}
    config->aec_init=false;config->memory_alloc_mode=AFE_MEMORY_ALLOC_MORE_PSRAM;
    s->afe=esp_afe_handle_from_config(config);if(s->afe) s->front=s->afe->create_from_config(config);afe_config_free(config);
    if(!s->front) return fail();s->frame=s->afe->get_feed_chunksize(s->front);
    if(s->frame<=0 || s->frame>1024 || s->afe->get_feed_channel_num(s->front)!=1 || s->mn->get_samp_chunksize(s->net)!=s->afe->get_fetch_chunksize(s->front)) return fail();
    implementation=s;initialized=true;return true;
}
const char *LocalSpeech::recognize(const int16_t *pcm,size_t samples,const std::atomic<uint32_t>& generation,uint32_t expected) {
    if(!initialized || !pcm || samples>128000 || generation.load()!=expected) return nullptr;
    auto &s=*static_cast<SpeechEngine*>(implementation);
    s.afe->reset_buffer(s.front);s.afe->disable_wakenet(s.front);s.afe->enable_wakenet(s.front);s.mn->clean(s.net);
    s.pcm=pcm;s.samples=samples;s.generation=&generation;s.expected=expected;s.stop=false;s.feeding=true;
    if(xTaskCreate(SpeechEngine::feed,"petey-sr-feed",8192,&s,1,nullptr)!=pdPASS) {s.feeding=false;return nullptr;}
    const char *command=nullptr;bool woke=false;uint32_t started=millis(),finished=0;
    while(generation.load()==expected && millis()-started<10000) {
        auto *frame=s.afe->fetch_with_delay(s.front,pdMS_TO_TICKS(20));
        if(frame && frame->ret_value==ESP_OK) {
            if(frame->wakeup_state==WAKENET_DETECTED || frame->wakeup_state==WAKENET_CHANNEL_VERIFIED) {woke=true;s.mn->clean(s.net);}
            if(woke && s.mn->detect(s.net,frame->data)==ESP_MN_STATE_DETECTED) {
                auto *result=s.mn->get_results(s.net);
                if(result && result->num>0) command=speechCommand(result->command_id[0],result->prob[0]);
                if(command) break;
            }
        }
        if(!s.feeding) {if(!finished) finished=millis();if(millis()-finished>250) break;}
        vTaskDelay(1);
    }
    // Drain until feed exits before returning the borrowed recording to Voice.
    s.stop=true;while(s.feeding) {s.afe->fetch_with_delay(s.front,pdMS_TO_TICKS(20));vTaskDelay(1);}
    return generation.load()==expected?command:nullptr;
}
}
#else
namespace petey {
bool LocalSpeech::begin() {attempted=true;return false;}
const char *LocalSpeech::recognize(const int16_t*,size_t,const std::atomic<uint32_t>&,uint32_t) {return nullptr;}
}
#endif
