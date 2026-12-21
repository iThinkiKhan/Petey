#pragma once
#include "lvgl.h"
#include "core/DesktopModel.h"
#include "core/FieldController.h"
#include "core/RingCameras.h"
#include "services/AssistantActions.h"
#include "ui/Arcade.h"
#include "ui/LabCommand.h"
#include "ui/SystemPanel.h"
#include "ui/RadioPanel.h"
#include <array>

namespace desktop {
enum class UiAction {Home, Tools, Settings, Lab, Arcade, Talk, Stop, Preview, NewTimer, EditTimer, Pause, Cancel, AlarmSet, AlarmCancel, Watch, ResetWatch, Type, Submit, CloseKeyboard,Microphone,Speaker,VolumeDown,VolumeUp,SpeakerTest,MicrophoneTest,
    BrightnessDown,BrightnessUp,WakeWord,System,Nap,Aircraft,Timers,AircraftRange,AircraftDetailsBack,Sensors,
    Radio,TimerRow0,TimerRow1,TimerRow2,TimerRow3,ClockSave,ClockBack,Cameras,CameraPrev,CameraNext,CameraRetry,CameraFullscreen,CameraMode,
    Pilot,PilotExit,PilotArm,PilotStop,PilotPower,PilotMode,PilotMast,Count};
class DesktopUi {
public:
    void begin(Model &model,AssistantActions *assistant=nullptr,PilotActions *pilot=nullptr,RingActions *ring=nullptr);
    void tick(uint32_t now);
    bool enqueue(UiAction action);
    lv_obj_t *screen() const {return root_;}
    Arcade &arcade() {return arcade_;}
    LabCommand &labCommand() {return labCmd_;}
    void dismissBoot();
    lv_obj_t *commandInput() const {return input_;}
    SystemPanel &systemPanel() {return system_;}
    bool napping() const {return napping_;}
    bool aircraftOpen() const {return aircraftPage_ && page_==aircraftPage_ && !piloting_ && !labCmd_.visible() && !system_.visible();}
    bool radioOpen() const {return radioPage_ && page_==radioPage_ && !piloting_ && !labCmd_.visible() && !system_.visible();}
    bool sensorsOpen() const {return sensorsPage_ && page_==sensorsPage_ && !piloting_ && !labCmd_.visible() && !system_.visible();}
    bool camerasOpen() const {return cameraPage_ && page_==cameraPage_ && !piloting_ && !labCmd_.visible() && !system_.visible();}
    // Page slide-in. Host screenshots turn it off so every capture is settled.
    void setMotion(bool on) {motion_=on;}
    // Host checks refresh text on every tick; the board does it 30 times a second.
    void setTextInterval(uint32_t ms) {textIntervalMs_=ms;}
    // How often the rain moves. Each step redraws Petey's whole viewport.
    static constexpr uint32_t rainIntervalMs=66;
    // Idle time before Petey dozes off and the backlight dims.
    static constexpr uint32_t napAfterMs=180000,napAfterQuietMs=60000;
private:
    SystemPanel system_;
    RadioPanel radioPanel_;
    lv_obj_t *radioPage_=nullptr;
    bool radioWasOpen_=false;
    lv_obj_t *page_=nullptr,*rain_=nullptr,*sign_=nullptr,*voiceViz_=nullptr;
    lv_obj_t *napPanel_=nullptr,*napClock_=nullptr,*napDate_=nullptr,*napLab_=nullptr,*napTimer_=nullptr;
    lv_obj_t *brightnessLabel_=nullptr,*modelHeatLabel_=nullptr;
    uint8_t voiceHistory_[29]{};unsigned voiceHead_=0;float voiceEnvelope_=0;uint32_t lastVoicePush_=0;
    bool napping_=false,poked_=false,forceNap_=false,motion_=true;
    uint32_t lastActivity_=0,wokeAt_=0,napGraceUntil_=0,labAlertSeen_=0,napSecond_=UINT32_MAX;
    void showPage(lv_obj_t *target);
    void nap(bool on);
    void updateNap(uint32_t now);
    static void drawVoice(lv_event_t *event);
    static void drawNapClock(lv_event_t *event);
    PilotActions *pilot_=nullptr;
    lv_obj_t *cockpit_=nullptr,*video_=nullptr,*feedLabel_=nullptr,*driveLabel_=nullptr,*mastLabel_=nullptr;
    lv_obj_t *sticks_[2]{},*thumbs_[2]{},*stickLabels_[2]{};
    lv_indev_t *fingers_[2]{};
    lv_point_t mastTouchOrigin_{};
    int axes_[2]{},turn_[2]{},power_=25;
    uint32_t stickAt_[2]{};
    bool piloting_=false,driving_=false,tankMode_=false,mastArmed_=false;
    lv_image_dsc_t picture_{};
    uint32_t frame_=0;
    void buildPilot();
    void refreshPilot();
    void resetSticks();
    static void stickEvent(lv_event_t *event);
    Model *model_=nullptr;
    AssistantActions *assistant_=nullptr;
    lv_obj_t *root_=nullptr,*home_=nullptr,*tools_=nullptr,*settings_=nullptr,*arcadePage_=nullptr;
    lv_obj_t *timerPage_=nullptr,*timerSummary_=nullptr,*alarmSummary_=nullptr,*alarmTools_=nullptr;
    lv_obj_t *timerEmpty_=nullptr,*clockEditor_=nullptr,*clockTitle_=nullptr,*clockPrompt_=nullptr,*clockValue_=nullptr,*clockError_=nullptr;
    lv_obj_t *timerRows_[4]{},*timerNames_[4]{},*timerTimes_[4]{};
    enum class ClockEdit {None,NewTimer,Timer,Alarm};
    ClockEdit clockMode_=ClockEdit::None;
    char clockEntry_[8]{};
    unsigned editedTimer_=0;
    void buildTools();
    void buildClocks();
    void refreshClocks();
    void editClock(ClockEdit mode);
    void saveClock();
    static void clockKey(lv_event_t *event);
    RingActions *ring_=nullptr;
    lv_obj_t *cameraPage_=nullptr,*ringViewport_=nullptr,*ringVideo_=nullptr,*ringMessage_=nullptr;
    lv_obj_t *ringName_=nullptr,*ringIndex_=nullptr,*ringHint_=nullptr,*ringFullName_=nullptr;
    // A one-finger sideways swipe on the unzoomed video changes camera.
    static constexpr int ringSwipeMin=90;
    lv_indev_t *ringSwipeDevice_=nullptr;
    lv_point_t ringSwipeStart_{};
    bool ringSwipeValid_=false;
    lv_image_dsc_t ringPicture_{};
    uint32_t ringFrame_=0;
    bool ringWasOpen_=false,ringLive_=false,ringFullscreen_=false;
    int ringSelection_=-1;
    // Ring ends Live View on its own after a few minutes. Petey reconnects by
    // itself, and in Rotate mode steps through the cameras so no one call runs long.
    static constexpr uint32_t ringReconnectMs=2000,ringRetryMs=15000,ringStuckMs=45000;
    static constexpr uint32_t ringRotateMs=30000,ringRotateStuckMs=20000;
    bool ringRotate_=false;
    int ringTracked_=-2;
    RingStatus ringTrackedStatus_=RingStatus::Unconfigured;
    uint32_t ringPhaseAt_=0;
    struct RingTouch {lv_indev_t *device=nullptr;lv_point_t point{};};
    RingTouch ringTouches_[2]{};
    bool ringGesture_=false;
    float ringZoom_=1.0f,ringFocusX_=RingView::width/2.0f,ringFocusY_=RingView::height/2.0f;
    float ringPinchDistance_=0,ringPinchZoom_=1,ringAnchorX_=0,ringAnchorY_=0;
    void buildCameras();
    void refreshCameras(uint32_t now);
    void setRingFullscreen(bool full);
    void resetRingZoom();
    void layoutRingVideo();
    int32_t ringScale() const;
    static void ringTouch(lv_event_t *event);
    struct SensorLabels {lv_obj_t *row,*name,*description,*reading,*age,*heard;};
    lv_obj_t *sensorsPage_=nullptr,*sensorsStatus_=nullptr,*sensorsScroll_=nullptr;
    SensorLabels sensorLabels_[RadioSensors::maxRows]{};
    uint32_t sensorsRefresh_=UINT32_MAX;
    void buildSensors();
    void refreshSensors();
    lv_obj_t *aircraftPage_=nullptr,*aircraftStatus_=nullptr,*aircraftRange_=nullptr;
    lv_obj_t *aircraftList_=nullptr,*flightPanel_=nullptr,*flightTitle_=nullptr,*flightId_=nullptr;
    lv_obj_t *flightStats_=nullptr,*flightCarrier_=nullptr,*flightMotion_=nullptr,*flightHeading_=nullptr,*flightNotice_=nullptr;
    lv_obj_t *flightAirports_=nullptr,*flightCodes_[2]{},*flightPlaces_[2]{};
    lv_obj_t *aircraftRings_[3]{},*aircraftScaleTicks_[3]{},*aircraftRingLabels_[3]{};
    lv_obj_t *aircraftMarkers_[AircraftFeed::maxTracks]{},*aircraftRows_[AircraftFeed::maxTracks]{};
    AircraftIcon aircraftIcons_[AircraftFeed::maxTracks]{};
    AircraftTrack shownAircraft_[AircraftFeed::maxTracks]{},pressedAircraft_;
    lv_obj_t *pressedAircraftControl_=nullptr;
    lv_obj_t *aircraftIds_[AircraftFeed::maxTracks]{},*aircraftAltitudes_[AircraftFeed::maxTracks]{},*aircraftPositions_[AircraftFeed::maxTracks]{};
    uint32_t aircraftRefresh_=UINT32_MAX;
    unsigned aircraftScale_=0,aircraftManualRange_=0;
    bool aircraftTrackScale_=false;
    void buildAircraft();
    void refreshAircraft();
    void setAircraftScale(unsigned range);
    void closeFlight();
    void refreshFlight(bool live);
    static void flightTapped(lv_event_t *event);
    Arcade arcade_;
    LabCommand labCmd_;
    lv_obj_t *bootPanel_=nullptr,*bootBar_=nullptr,*bootLine_=nullptr;uint32_t bootAt_=UINT32_MAX;
    lv_obj_t *eyeGlow_[2]{},*mouthBars_[7]{},*beacon_=nullptr,*liveDot_=nullptr,*signalBars_[5]{};
    lv_obj_t *jacket_=nullptr,*labLeds_[12]{},*labBadge_=nullptr,*cuffs_[2]{},*brows_[2]{};
    uint32_t lastLabRefresh_=UINT32_MAX;
    void refreshLab();
    lv_obj_t *rig_=nullptr,*head_=nullptr,*eyes_[2]{},*mouth_=nullptr,*arms_[2]{},*antenna_=nullptr,*status_=nullptr,*reply_=nullptr,*watch_=nullptr;
    lv_obj_t *keyboardPanel_=nullptr,*keyboard_=nullptr,*input_=nullptr;
    lv_obj_t *networkLabel_=nullptr,*servicesLabel_=nullptr;
    lv_obj_t *volumeLabel_=nullptr;
    lv_obj_t *clockLabel_=nullptr,*dateLabel_=nullptr,*linkLight_=nullptr,*homeTimer_=nullptr;
    // Battery gauge in the header: outline, terminal nub, level bar, bolt, percent.
    lv_obj_t *battery_=nullptr,*batteryFill_=nullptr,*batteryBolt_=nullptr,*batteryLabel_=nullptr;
    void refreshBattery();
    lv_point_precise_t armPoints_[2][2]{};
    int armOrigin_[2][2]{{-1,-1},{-1,-1}};
    uint32_t lastText_=0,textIntervalMs_=33,lastRain_=0,rainClock_=0;
    lv_draw_buf_t *rainMask_=nullptr;
    void stepRain(uint32_t clock);
    lv_obj_t *buttons_[static_cast<unsigned>(UiAction::Count)]{};
    std::array<UiAction,12> queue_{};unsigned read_=0,write_=0;
    unsigned previewIndex_=0;uint32_t lastFrame_=0;
    static void clicked(lv_event_t *event);
    static void keyboardEvent(lv_event_t *event);
    void perform(UiAction action);
    void renderPose();
    void refreshText();
    lv_obj_t *button(lv_obj_t *parent,const char *caption,int x,int y,int width,UiAction action,bool primary=false);
};
}
