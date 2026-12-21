#pragma once
namespace desktop {
struct AssistantActions {
    virtual ~AssistantActions()=default;
    virtual void talk()=0;
    virtual void text(const char *words)=0;
    virtual void stop()=0;
    virtual void toggleMicrophone()=0;
    virtual void toggleSpeaker()=0;
    virtual void setSpeakerVolume(int level)=0;
    virtual void audioTest(bool microphone)=0;
    virtual void setBrightness(int level)=0;
    virtual void toggleWakeWord()=0;
};
}
