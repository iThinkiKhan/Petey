#include "services/Voice.h"
#include "services/Audio.h"
#include "services/LocalSpeech.h"
#include "core/SpeechLibrary.h"
#include "core/LocalAiProtocol.h"
#include "core/TranscriptProtocol.h"
#include "services/Http.h"
#include "services/RadioPolicy.h"
#include "core/Wav.h"
#include "core/BridgeProtocol.h"
#include "core/Sfx.h"
#include "Config.h"
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <esp_random.h>
#include <algorithm>
#include <cmath>
namespace petey {
bool Voice::begin(I2cBus &b,bool allowed) {
    bus=&b;permitted=allowed;queue=xQueueCreate(1,sizeof(VoiceSnapshot));speech=xQueueCreate(1,sizeof(Utterance));
    effectQueue=xQueueCreate(8,sizeof(EffectRequest));
    if(!queue || !speech) {if(queue) vQueueDelete(queue);if(speech) vQueueDelete(speech);queue=speech=nullptr;return false;}
    VoiceSnapshot s;s.generation=generation;xQueueOverwrite(queue,&s);
    // Above the Arduino loop task, which is where LVGL renders. This worker
    // only ever polls two atomics or blocks on I2S, so it cannot starve the UI,
    // and a chime no longer waits behind a frame to be drawn.
    // Its stack lives in PSRAM: Bluetooth's controller needs one ~31 KB block
    // of internal RAM to start, and it was not there. This task never writes
    // flash (which switches PSRAM off), and I2S copies through its own buffers.
    if(xTaskCreateWithCaps(task,"petey-voice",16384,this,2,nullptr,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)!=pdPASS) {vQueueDelete(queue);vQueueDelete(speech);queue=speech=nullptr;return false;}
    return true;
}
bool Voice::request(bool online) {
    if(!queue || !permitted) return false;
    // A new command discards the previous answer's recording. Without this an
    // utterance queued a moment ago would be spoken after this interaction,
    // answering a question the user has already moved on from.
    if(speech) xQueueReset(speech);
    networkAllowed=online;++generation;requested=true;return true;
}
bool Voice::say(const char *text) {
    if(!speech || !permitted || !text || !text[0] || strlen(text)>=sizeof(Utterance::text)) return false;
    // A reply is only worth speaking until the next command starts.
    if(requested.load() || !level.load()) return false;
    Utterance utterance{};strlcpy(utterance.text,text,sizeof(utterance.text));
    return xQueueOverwrite(speech,&utterance)==pdTRUE;
}
void Voice::effect(Sfx sound,uint8_t pitch,uint8_t variant) {
    if(!effectQueue || !effectsOn.load() || sound>=Sfx::Count) return;
    const EffectRequest request{uint8_t(sound),pitch,variant};
    xQueueSend(effectQueue,&request,0);   // a full queue drops the sound, never the frame
}
void Voice::task(void *p) {static_cast<Voice*>(p)->run();}
void Voice::run() {
    Audio audio;LocalSpeech local;VoiceSnapshot s;
    s.audio=audio.begin(*bus);s.configured=(strlen(PETEY_VOICE_URL)>0 || strlen(PETEY_LOCAL_AI_URL)>0) && strlen(PETEY_BRIDGE_TOKEN)>0;
    uint8_t *buffer=nullptr;uint32_t resultId=0;
    auto publish=[&]() {xQueueOverwrite(queue,&s);};
    auto reserve=[&]() {
        if(!buffer) buffer=static_cast<uint8_t*>(heap_caps_malloc(config::maxSpeechBytes+1024,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
        return buffer!=nullptr;
    };
    // Speaks one answer Petey composed itself. The SD phrase library is tried
    // first so this works with the network down, then a configured bridge
    // synthesizer for anything not pre-rendered. Failing both is not an error:
    // the answer is already on the screen, and silence is the honest result.
    //
    // The card is read from this task, as the speech model pack already is.
    // FATFS serializes against the storage worker, so the cost of a collision
    // is a short wait here rather than a blocked UI task.
    auto speak=[&](const char *text) {
        if(!s.audio || !permitted || !level.load() || !text || !text[0] || !reserve()) return false;
        const uint32_t gen=generation.load();size_t bytes=0;char file[128];
        if(sdMounted && speech::path(text,file,sizeof(file))) {
            if(FILE *f=fopen(file,"rb")) {
                const long size=fseek(f,0,SEEK_END)==0?ftell(f):-1;rewind(f);
                if(size>=44 && size<=long(config::maxSpeechBytes+1024) &&
                   fread(buffer,1,size_t(size),f)==size_t(size) && !ferror(f)) bytes=size_t(size);
                fclose(f);
            }
        }
        if(!bytes && PETEY_TTS_URL[0] && networkAllowed.load() && WiFi.status()==WL_CONNECTED &&
           generation.load()==gen && permitted) {
            // The body is the answer itself. There is no JSON to escape here,
            // so no answer can be malformed by its own punctuation.
            Http http;
            if(http.begin(PETEY_TTS_URL,6000)) {
                http.request.addHeader("Content-Type","text/plain");
                http.request.addHeader("X-Petey-Protocol","1");
                const int code=http.request.POST(String(text));
                const int size=http.request.getSize();
                if(code==200 && size>=44 && size<=int(config::maxSpeechBytes+1024) &&
                   http.read(buffer,size_t(size),6000,&generation,gen)) bytes=size_t(size);
                else if(code!=200) Serial.printf("SPEAK: synthesizer answered HTTP %d\n",code);
            }
        }
        if(!bytes) return false;
        const auto pcm=wav::parse(buffer,bytes);
        bool spoke=false;
        if(pcm.data && pcm.bytes<=config::maxSpeechBytes && generation.load()==gen && permitted) {
            const VoiceState was=s.state;char previous[sizeof(s.message)];
            strlcpy(previous,s.message,sizeof(previous));
            s.state=VoiceState::Speaking;strlcpy(s.message,"Speaking - tap Cancel to stop",sizeof(s.message));publish();
            audio.volume(level);spoke=audio.play(pcm.data,pcm.bytes,generation,gen);
            if(generation.load()==gen && permitted) {s.state=was;strlcpy(s.message,previous,sizeof(s.message));publish();}
        }
        // A cancellation is not a fault and says nothing. The other two are,
        // and a rejected recording is otherwise indistinguishable from a
        // missing one, which is how a whole card of bad WAVs stays invisible.
        else if(!pcm.data) Serial.printf("SPEAK: %u bytes are not 16 kHz mono 16-bit PCM\n",unsigned(bytes));
        else if(pcm.bytes>config::maxSpeechBytes) Serial.printf("SPEAK: %u PCM bytes exceed the %u byte budget\n",
            unsigned(pcm.bytes),unsigned(config::maxSpeechBytes));
        memset(buffer,0,bytes);
        return spoke;
    };
    auto idle=[&]() {
        s.generation=generation;s.samples=0;s.rms=0;s.transcript[0]=0;s.answer[0]=0;
        s.state=s.audio?VoiceState::Idle:VoiceState::Disabled;
        strlcpy(s.message,!s.audio?"Audio codec unavailable":s.offline?"Say Hi ESP, then a command":"Tap to talk to Petey",sizeof(s.message));publish();
    };
    // Effect clips stay in PSRAM for the whole run, so a tap never waits on the
    // card. Each effect starts as its built-in variants; once the card is
    // mounted, /petey/sfx/<name>.wav and <name>-2.wav to -4.wav replace them
    // if they are 16 kHz mono 16-bit PCM of up to 6 s.
    struct Clip { int16_t *pcm=nullptr; uint32_t samples=0; };
    Clip clips[unsigned(Sfx::Count)][sfxMaxVariants];uint8_t variants[unsigned(Sfx::Count)]={};
    {
        // Made at the loop's priority, so the two share the CPU while this runs
        // and the screen keeps drawing through the couple of seconds it takes.
        const UBaseType_t priority=uxTaskPriorityGet(nullptr);vTaskPrioritySet(nullptr,1);
        const uint32_t started=millis();size_t longest=0;unsigned made=0;
        for(unsigned k=0;k<unsigned(Sfx::Count);++k) longest=std::max(longest,sfxSamples(Sfx(k)));
        auto *scratch=static_cast<float*>(heap_caps_malloc(longest*sizeof(float),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
        for(unsigned k=0;k<unsigned(Sfx::Count) && scratch;++k) for(unsigned v=0;v<sfxVariantCount(Sfx(k));++v) {
            const size_t n=sfxSamples(Sfx(k));
            auto *pcm=static_cast<int16_t*>(heap_caps_malloc(n*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
            if(!pcm) continue;
            synthesize(Sfx(k),v,pcm,scratch);clips[k][variants[k]++]={pcm,uint32_t(n)};++made;
            vTaskDelay(pdMS_TO_TICKS(2));   // let the panel and the loop run between clips
        }
        free(scratch);
        Serial.printf("SFX: %u built-in sounds ready in %lu ms\n",made,(unsigned long)(millis()-started));
        vTaskPrioritySet(nullptr,priority);
    }
    bool cardChecked=false;
    auto loadCard=[&]() {
        unsigned replaced=0;
        for(unsigned k=0;k<unsigned(Sfx::Count);++k) {
            Clip found[sfxMaxVariants];uint8_t count=0;
            for(unsigned v=0;v<sfxMaxVariants;++v) {
                char path[64];
                if(v) snprintf(path,sizeof(path),"/sdcard/petey/sfx/%s-%u.wav",sfxNames[k],v+1);
                else snprintf(path,sizeof(path),"/sdcard/petey/sfx/%s.wav",sfxNames[k]);
                FILE *f=fopen(path,"rb");if(!f) continue;
                const long size=fseek(f,0,SEEK_END)==0?ftell(f):-1;rewind(f);
                auto *bytes=size>=44 && size<=long(44+sfxRate*2*6)?static_cast<uint8_t*>(heap_caps_malloc(size_t(size),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)):nullptr;
                const bool read=bytes && fread(bytes,1,size_t(size),f)==size_t(size);fclose(f);
                const auto pcm=wav::parse(read?bytes:nullptr,read?size_t(size):0);
                auto *copy=pcm.data && pcm.bytes>=4?static_cast<int16_t*>(heap_caps_malloc(pcm.bytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)):nullptr;
                if(copy) {memcpy(copy,pcm.data,pcm.bytes);found[count++]={copy,uint32_t(pcm.bytes/2)};}
                else Serial.printf("SFX: %s is not 16 kHz mono 16-bit PCM up to 6 s; ignoring it\n",path);
                free(bytes);
            }
            // A card set replaces every built-in variant, so a real recording is
            // not diluted by the synthesized ones.
            if(!count) continue;
            for(unsigned v=0;v<variants[k];++v) free(clips[k][v].pcm);
            for(unsigned v=0;v<count;++v) clips[k][v]=found[v];
            variants[k]=count;replaced+=count;
        }
        if(replaced) Serial.printf("SFX: %u sounds loaded from the card\n",replaced);
    };
    // Four voices mixed with linear interpolation, so the same pop can come
    // back at a different pitch. pos and step are 16.16 fixed point.
    struct Playing { const int16_t *pcm=nullptr; uint32_t samples=0,pos=0,step=65536; } voices[4];
    // A shuffled bag per effect: every variant plays once before any repeats,
    // and never the same one twice running, which random picks alone allow.
    uint8_t dealt[unsigned(Sfx::Count)]={},previous[unsigned(Sfx::Count)];memset(previous,0xFF,sizeof(previous));
    auto deal=[&](unsigned k,uint8_t asked)->unsigned {
        const unsigned count=variants[k];
        if(asked!=255 || count<=1) return asked%std::max(1u,count);
        const uint8_t full=uint8_t((1u<<count)-1);
        if((dealt[k]&full)==full) dealt[k]=0;
        unsigned options[sfxMaxVariants],n=0;
        for(unsigned v=0;v<count;++v) if(!(dealt[k]&(1u<<v)) && v!=previous[k]) options[n++]=v;
        if(!n) for(unsigned v=0;v<count;++v) if(!(dealt[k]&(1u<<v))) options[n++]=v;
        const unsigned v=options[esp_random()%n];dealt[k]|=uint8_t(1u<<v);previous[k]=uint8_t(v);return v;
    };
    bool sounding=false,capturing=false;uint8_t soundingLevel=0;uint16_t pcmCeiling=32767;
    uint32_t quietSince=0,lastScare=0;BooDetector detector;
    auto startEffects=[&]() {
        EffectRequest request;
        while(effectQueue && xQueueReceive(effectQueue,&request,0)==pdTRUE) {
            if(!effectsOn.load() || !s.audio || !effectLevel.load() || request.sound>=unsigned(Sfx::Count) || !variants[request.sound]) continue;
            const Clip &clip=clips[request.sound][deal(request.sound,request.variant)];
            // A fifth sound replaces whichever voice has the least left to play.
            unsigned slot=0;uint32_t least=UINT32_MAX;
            for(unsigned v=0;v<4;++v) {
                if(!voices[v].pcm) {slot=v;break;}
                const uint32_t left=voices[v].samples-std::min(voices[v].samples,voices[v].pos>>16);
                if(left<least) {least=left;slot=v;}
            }
            voices[slot]={clip.pcm,clip.samples,0,uint32_t(request.pitch)*65536u/100u};
        }
    };
    auto mixEffects=[&]() {
        int16_t stereo[256];
        for(unsigned f=0;f<128;++f) {
            int32_t sum=0;
            for(auto &v:voices) {
                if(!v.pcm) continue;
                const uint32_t index=v.pos>>16;
                if(index+1>=v.samples) {v.pcm=nullptr;continue;}
                const int32_t a=v.pcm[index],b=v.pcm[index+1];
                sum+=a+int32_t((int64_t(b-a)*int32_t(v.pos&0xFFFF))>>16);v.pos+=v.step;
            }
            // Limit before the codec's digital gain. At the usual 48% the
            // codec adds about 8 dB; 22000 here would clip there even when
            // the I2S sample itself is below full scale.
            const int32_t level=sum<0?-sum:sum;
            const int32_t knee=int32_t(pcmCeiling)*7/8;
            if(level>knee) {
                const int32_t room=pcmCeiling-knee,over=level-knee;
                sum=(sum<0?-1:1)*(knee+int32_t(int64_t(room)*over/(room+over)));
            }
            stereo[2*f]=stereo[2*f+1]=int16_t(std::clamp<int32_t>(sum,-32768,32767));
        }
        audio.write(stereo,128);
    };
    idle();
    for(;;) {
        if(sdMounted.load() && !sounding && (!cardChecked || reloadEffectsRequested.exchange(false))) {
            loadCard();cardChecked=true;
        }
        startEffects();
        bool active=false;for(const auto &v:voices) active=active || v.pcm;
        if(active) {
            // The codec rests muted; open it when the first effect starts and
            // follow volume changes while effects keep playing.
            if(!sounding || effectLevel.load()!=soundingLevel) {
                audio.captureStop();capturing=false;soundingLevel=effectLevel;
                pcmCeiling=Audio::effectPcmCeiling(soundingLevel);
                audio.effectVolume(soundingLevel);sounding=true;
            }
            mixEffects();continue;
        }
        if(sounding) {
            // Longer than the DMA queue, so muting cannot clip the last sound.
            int16_t silence[512]={};for(int i=0;i<4;++i) audio.write(silence,256);
            audio.volume(0);sounding=false;quietSince=millis();
        }
        // Listening for a BOO: never while Petey is making a sound, and not
        // until the room has had a moment to forget his last one, so he
        // cannot scare himself.
        if(listening.load() && s.audio && millis()-quietSince>=350) {
            if(!capturing) {audio.captureStart();capturing=true;detector.reset();}
            int16_t chunk[BooDetector::block];const size_t n=audio.read(chunk,BooDetector::block);
            if(n && detector.feed(chunk,n) && millis()-lastScare>=2000) {lastScare=millis();++scareCount;}
            booSnapshot=detector.stats;
            continue;   // that read paced this pass
        }
        if(capturing) {audio.captureStop();capturing=false;}
        if(s.generation!=generation.load()) idle();
        if(inspectRequested.exchange(false)) audio.inspect();
        if(micRequested.exchange(false)) audio.micTest();
        if(toneRequested.exchange(false)) audio.testTone(toneMs,toneAmp,toneVol,toneHz);
        if(chimeRequested.exchange(false)) {
            // Every gate here fails silently, which is how a dead speaker looks
            // identical to a muted one. Say which one stopped it.
            const bool allowed=s.audio && permitted && level.load()>0;
            if(!allowed) {
                // Silence used to be the only symptom of every one of these.
                Serial.printf("CHIME suppressed: codec=%d permitted=%d level=%u\n",
                    s.audio,permitted.load(),level.load());
            } else {
                // "A bit slow" is not a measurement. These two numbers are the
                // whole of it: how long the request sat waiting for this worker
                // to look, and what the codec volume write over I2C cost. What
                // is left is the I2S descriptor queue, fixed in Audio::begin.
                const uint32_t asked=chimeAt.load(),picked=millis();
                uint32_t gen=generation;audio.volume(level);
                const uint32_t opened=millis();
                const bool whole=audio.chime(generation,gen);
                Serial.printf("CHIME %s: queued %lu ms, volume %lu ms\n",whole?"played":"aborted before the end",
                    (unsigned long)(picked-asked),(unsigned long)(opened-picked));
            }
        }
        if(!requested.load()) {
            Utterance utterance;
            if(speech && xQueueReceive(speech,&utterance,0)==pdTRUE) speak(utterance.text);
        }
        // Five milliseconds, not thirty. This poll is the whole latency of a
        // chime: the request arrives on the loop task and nothing sounds until
        // this worker next looks. The work per pass is two atomic loads.
        if(!requested.exchange(false)) {vTaskDelay(pdMS_TO_TICKS(5));continue;}
        const uint32_t gen=generation;s.generation=gen;const bool online=networkAllowed.load();
        asrHttp=0;localAiHttp=0;asrChars=0;
        if(!permitted || !s.audio) {idle();continue;}
        if(PETEY_ENABLE_OFFLINE_SPEECH && sdMounted && !s.offline) {s.state=VoiceState::LocalProcessing;strlcpy(s.message,"Loading local speech...",sizeof(s.message));publish();s.offline=local.begin();}
        if(!reserve()) {s.state=VoiceState::Error;strlcpy(s.message,"Not enough audio memory",sizeof(s.message));publish();continue;}
        radio::voiceBusy=true;s.state=VoiceState::Listening;s.samples=0;s.rms=0;s.answer[0]=0;s.transcript[0]=0;
        strlcpy(s.message,s.offline?"Say Hi ESP, then a command":"Listening - tap Cancel to discard",sizeof(s.message));publish();
        bool heard=false,ioOk=audio.captureStart();uint32_t started=millis(),loudAt=started,lastUpdate=0;
        while(ioOk && generation.load()==gen && permitted && s.samples<config::sampleRate*config::recordSeconds && millis()-started<9000) {
            int16_t chunk[256];size_t n=audio.read(chunk,std::min(size_t(256),size_t(config::sampleRate*config::recordSeconds-s.samples)));
            if(!n) {if(millis()-started>1200 && !s.samples) ioOk=false;continue;}
            uint64_t squares=0;for(size_t i=0;i<n;++i) squares+=int32_t(chunk[i])*int32_t(chunk[i]);
            s.rms=unsigned(std::sqrt(double(squares)/n));
            if(s.rms>config::voiceThreshold) {heard=true;loudAt=millis();}
            memcpy(buffer+44+s.samples*2,chunk,n*2);s.samples+=n;
            if(millis()-lastUpdate>=100) {publish();lastUpdate=millis();}
            if(heard && s.samples>=config::sampleRate && millis()-loudAt>=1100) break;
        }
        audio.captureStop();
        if(generation.load()!=gen || !permitted) {memset(buffer,0,44+s.samples*2);radio::voiceBusy=false;idle();continue;}
        if(!heard || !ioOk) {
            memset(buffer,0,44+s.samples*2);s.state=VoiceState::Error;
            strlcpy(s.message,ioOk?"No speech detected. Tap to try again.":"Microphone did not supply audio",sizeof(s.message));publish();radio::voiceBusy=false;continue;
        }
        wav::header(buffer,s.samples*2);s.state=VoiceState::LocalProcessing;s.localTranscript=false;
        const size_t originalBytes=44+s.samples*2;
        strlcpy(s.message,"Checking local commands...",sizeof(s.message));publish();
        char path[101]="";bool accepted=false,speechUnsupported=false;const char *speechOrigin=PETEY_LOCAL_AI_URL;
        if(const char *command=local.recognize(reinterpret_cast<int16_t*>(buffer+44),s.samples,generation,gen)) {
            strlcpy(s.transcript,command,sizeof(s.transcript));s.localTranscript=true;
        }
        auto post=[&](const char *url,bool legacy,bool transcription) {
            bool ok=false;Http http;
            if(!online || !url[0] || WiFi.status()!=WL_CONNECTED || generation.load()!=gen || !permitted) return false;
            if(http.begin(url,8000)) {
                char id[16];snprintf(id,sizeof(id),"%lu",(unsigned long)gen);
                http.request.addHeader("Content-Type","audio/wav");http.request.addHeader("X-Desk-Activation","tap");
                http.request.addHeader("X-Petey-Protocol","1");http.request.addHeader("X-Petey-Request-Id",id);
                http.request.addHeader("X-Petey-Capabilities",localAiCapabilities);
                http.request.addHeader("X-LocalAI-Request-Id",id);http.request.addHeader("X-LocalAI-Capabilities","text.reply,audio.wav");
                int code=http.request.POST(buffer,originalBytes),size=http.request.getSize();char body[2049];
                (transcription?asrHttp:localAiHttp)=code;
                if(code==415 && !legacy && !transcription) speechUnsupported=true;
                if(code==200 && size>0 && size<=2048 && http.read(reinterpret_cast<uint8_t*>(body),size,3000,&generation,gen)) {
                    body[size]=0;
                    if(transcription) ok=parseTranscript(body,size,gen,s.transcript);
                    else if(legacy) ok=bridgeReply(body,size,s,path,sizeof(path));
                    else {LocalAiReply reply;ok=parseLocalAiReply(body,size,gen,reply);if(ok) {strlcpy(s.answer,reply.text,sizeof(s.answer));strlcpy(path,reply.audioPath,sizeof(path));}}
                }
                if(!ok) snprintf(s.message,sizeof(s.message),"Speech service unavailable (HTTP %d)",code);
            }
            return ok;
        };
        if(!s.transcript[0] && PETEY_TRANSCRIBE_URL[0]) {
            s.state=VoiceState::Recognizing;strlcpy(s.message,"Recognizing speech on your LAN...",sizeof(s.message));publish();post(PETEY_TRANSCRIBE_URL,false,true);
            asrChars=unsigned(strlen(s.transcript));
        }
        // Legacy bridges combine ASR and reasoning. They remain compatible,
        // but their audio is still held until the local router consumes ASR.
        if(!s.transcript[0] && !PETEY_LOCAL_AI_URL[0] && PETEY_VOICE_URL[0]) {
            accepted=post(PETEY_VOICE_URL,true,false);speechOrigin=PETEY_VOICE_URL;
        }
        if(generation.load()!=gen || !permitted) {memset(buffer,0,originalBytes);radio::voiceBusy=false;idle();continue;}
        char legacyAnswer[769];strlcpy(legacyAnswer,s.answer,sizeof(legacyAnswer));s.answer[0]=0;
        decisionGeneration=0;decision=0;s.state=VoiceState::Routing;s.result=++resultId;
        strlcpy(s.message,"Checking local tools...",sizeof(s.message));publish();
        const uint32_t routingAt=millis();
        while(generation.load()==gen && permitted && decisionGeneration.load()!=gen && millis()-routingAt<5000) vTaskDelay(pdMS_TO_TICKS(10));
        if(generation.load()!=gen || !permitted) {memset(buffer,0,originalBytes);radio::voiceBusy=false;idle();continue;}
        if(decisionGeneration.load()!=gen) {memset(buffer,0,originalBytes);s.state=VoiceState::Error;strlcpy(s.message,"Local routing timed out. Try again.",sizeof(s.message));publish();radio::voiceBusy=false;continue;}
        if(decision.load()==1) {
            memset(buffer,0,originalBytes);s.answer[0]=0;s.state=VoiceState::Reply;
            strlcpy(s.message,"Handled on Petey",sizeof(s.message));publish();radio::voiceBusy=false;continue;
        }
        s.state=VoiceState::Processing;strlcpy(s.message,"Asking Local AI with your recording...",sizeof(s.message));publish();
        if(accepted) strlcpy(s.answer,legacyAnswer,sizeof(s.answer));
        if(!accepted) {
            if(PETEY_LOCAL_AI_URL[0]) {accepted=post(PETEY_LOCAL_AI_URL,false,false);speechOrigin=PETEY_LOCAL_AI_URL;}
            else if(PETEY_VOICE_URL[0]) {accepted=post(PETEY_VOICE_URL,true,false);speechOrigin=PETEY_VOICE_URL;}
        }
        // The original WAV survives both routing and escalation, and is erased
        // only at a terminal response/cancel. TTS may now reuse its buffer.
        memset(buffer,0,originalBytes);
        if(generation.load()!=gen || !permitted) {radio::voiceBusy=false;idle();continue;}
        if(!accepted || !s.answer[0]) {
            s.state=VoiceState::Error;
            // Only a recording that nobody transcribed reaches here with a
            // recognizer configured, so say what went wrong with that.
            const int asr=asrHttp.load();
            if(WiFi.status()!=WL_CONNECTED) strlcpy(s.message,"Offline. Use a local command or touch tools.",sizeof(s.message));
            else if(PETEY_TRANSCRIBE_URL[0] && asr==200) strlcpy(s.message,"I didn't catch any words. Try again, or type.",sizeof(s.message));
            else if(PETEY_TRANSCRIBE_URL[0]) snprintf(s.message,sizeof(s.message),"The speech recognizer didn't answer (HTTP %d). Try typing.",asr);
            else strlcpy(s.message,speechUnsupported?"Local AI speech is not configured. Use Type or local tools.":"Speech service unavailable. Local tools are ready.",sizeof(s.message));
            publish();radio::voiceBusy=false;continue;
        }
        s.state=VoiceState::Reply;strlcpy(s.message,"Reply received",sizeof(s.message));publish();
        if(path[0] && level.load()>0 && generation.load()==gen && permitted) {
            String url(speechOrigin);int slash=url.indexOf('/',url.indexOf("://")+3);
            if(slash>=0) url.remove(slash);url+=path;
            bool spoke=false;Http http;
            if(http.begin(url,4000) && generation.load()==gen && permitted) {
                int code=http.request.GET(),bytes=http.request.getSize();
                if(code==200 && bytes>=44 && bytes<=int(config::maxSpeechBytes+1024) &&
                   http.read(buffer,bytes,6000,&generation,gen)) {
                    const auto pcm=wav::parse(buffer,bytes);
                    if(pcm.data && pcm.bytes<=config::maxSpeechBytes && generation.load()==gen && permitted) {
                        s.state=VoiceState::Speaking;strlcpy(s.message,"Speaking - tap Cancel to stop",sizeof(s.message));publish();
                        audio.volume(level);spoke=audio.play(pcm.data,pcm.bytes,generation,gen);
                    }
                    memset(buffer,0,bytes);
                }
            }
            if(generation.load()==gen && permitted) {
                s.state=VoiceState::Reply;strlcpy(s.message,spoke?"Reply received":"Text reply ready; speech unavailable",sizeof(s.message));publish();
            }
        }
        // A bridge that answers in text alone is not a mute Petey. The phrase
        // library and the synthesizer are the same two sources a locally
        // handled answer uses, so a reply is spoken however it was reached.
        // Unlike the branch above this promised no audio, so failing to find
        // any is not worth reporting: the answer is on the screen either way.
        else if(level.load()>0 && generation.load()==gen && permitted) speak(s.answer);
        radio::voiceBusy=false;
    }
}
}
