#include "MultiNetAdapter.h"
#include "esp_mn_models.h"
#include "esp_mn_speech_commands.h"
namespace petey::offline {
MultiNetAdapter::~MultiNetAdapter() {
    if(commands) esp_mn_commands_free();
    if(engine && model) engine->destroy(model);
}
bool MultiNetAdapter::begin(const char *name) {
    if(model || !name) return false;
    engine=esp_mn_handle_from_name(name);if(!engine) return false;
    model=engine->create(name,6000);if(!model || engine->get_samp_rate(model)!=16000) return false;
    if(esp_mn_commands_alloc(engine,model)!=ESP_OK) return false;commands=true;
    for(const auto &c:vocabulary) if(esp_mn_commands_add(c.id,c.spoken)!=ESP_OK) return false;
    ready=esp_mn_commands_update()==nullptr;return ready;
}
size_t MultiNetAdapter::frameSamples() const {return engine && model?size_t(engine->get_samp_chunksize(model)):0;}
const char *MultiNetAdapter::feed(int16_t *pcm,size_t samples,bool woke,uint32_t now,bool badge,bool speaking) {
    if(!ready || !engine || !model || !commands || !pcm || samples!=frameSamples()) return nullptr;
    if(badge || speaking) {gate.cancel();active=false;engine->clean(model);return nullptr;}
    if(woke) {gate.wake(now,badge,speaking);engine->clean(model);active=true;}
    if(!active) return nullptr;
    auto state=engine->detect(model,pcm);
    if(state==ESP_MN_STATE_TIMEOUT) {gate.cancel();active=false;return nullptr;}
    if(state!=ESP_MN_STATE_DETECTED) return nullptr;
    active=false;auto *found=engine->get_results(model);
    if(!found || found->num<1) return nullptr;
    return gate.result(found->command_id[0],found->prob[0],now,badge,speaking);
}
}
