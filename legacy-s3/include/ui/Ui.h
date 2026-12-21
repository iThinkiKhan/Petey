#pragma once
#include "core/Model.h"
#include "core/Action.h"
#include "core/Storage.h"
#include "core/Burst.h"
#include "core/Companion.h"
#include <lvgl.h>
namespace petey {
// Bench switch for the event badge drawing, set only by the serial bench:
// 1 sky, 2 pumpkin body, 4 carved features, 8 burst particles.
extern uint8_t badgeDrawSkip;
class Ui {
public:
    // Everything the event badge's jack-o'-lantern drawing reads; the head
    // repaints only when this changes.
    struct PumpkinPose {
        uint8_t eyes=0,mouth=0,glow=0;int8_t lookX=0,lookY=0,stretch=0,shake=0;bool reacting=false;
        int16_t lid=0;   // the stem's lift in pixels; far enough up, it has gone
        uint8_t nose=0;bool dark=false;
        bool operator!=(const PumpkinPose &o) const {
            return eyes!=o.eyes || mouth!=o.mouth || glow!=o.glow || lookX!=o.lookX || lookY!=o.lookY ||
                   stretch!=o.stretch || shake!=o.shake || reacting!=o.reacting || lid!=o.lid || nose!=o.nose || dark!=o.dark;
        }
    };
    using TextSink=void (*)(void*,const char*);
    void begin(const Model &model,void *context,ActionSink sink,TextSink textSink=nullptr);
    void update();
    void rebuild();
    // Drawn from inside the update transfer, with the normal loop stopped.
    // Lives on the top layer so a page rebuild underneath cannot remove it.
    void otaOverlay(const OtaState &state);
    void otaDismiss();
    // For the serial status: presses on the gear and the longest hold seen.
    void gearStats(uint32_t &presses,uint32_t &longestMs) const {presses=gearPresses;longestMs=gearLongest;}
    // For the host checks: the face object, and whether the task list on
    // screen was built from the list as it is now.
    lv_obj_t *faceObject() const {return face;}
    bool tasksCurrent() const {return builtTasks==tasksSignature();}
    void asset(const AssetTile &tile) {
        art=tile;
        // Convert the file's RGB565 to LVGL's configured native byte order.
        for(unsigned i=0;i<1024;++i) {const uint16_t v=tile.pixels[i];art.pixels[i]=lv_color_make((v>>11)*255/31,((v>>5)&63)*255/63,(v&31)*255/31).full;}
    }
private:
    const Model *m=nullptr;void *context=nullptr;ActionSink sink=nullptr;
    TextSink textSink=nullptr;lv_obj_t *composePanel=nullptr,*textInput=nullptr;
    bool composeClosing=false;
    void compose();static void submitText(lv_event_t*);
    struct Binding {Ui *ui=nullptr;Action action{ActionType::Pet};};
    Binding bindings[80];unsigned bindingCount=0;
    lv_obj_t *root=nullptr,*content=nullptr,*status=nullptr,*notice=nullptr,*noticeText=nullptr;
    lv_obj_t *clockText=nullptr,*dateText=nullptr,*detail=nullptr,*readout=nullptr,*subtext=nullptr;
    lv_obj_t *timerArc=nullptr,*timerButtonText=nullptr,*micBar=nullptr;
    lv_obj_t *eyes[2]={},*pupils[2]={},*face=nullptr,*mouth=nullptr,*faceText=nullptr;
    lv_obj_t *motionBall=nullptr,*motionReadout=nullptr,*radioList=nullptr,*radioChart=nullptr;
    lv_obj_t *radioEmpty=nullptr;
    lv_chart_series_t *series=nullptr;
    Mode builtMode=Mode::Desk;Page builtPage=Page::Home;
    uint32_t pageShownAt=0; // lv_tick when the visible page last changed (ghost-tap guard)
    bool builtLandscape=false,builtEventConnected=false,builtLowBattery=false;
    uint32_t renderedAt=0,radioAt=0,bleAt=0;
    unsigned builtProject=0,builtTimer=0;
    uint32_t builtPlayRevision=0;
    lv_obj_t *playLights[3]={};
    lv_obj_t *playStatus=nullptr;
    void play();void refreshPlay();
    // Last values pushed into the face. LVGL invalidates on every style write,
    // even a write of the value already there, so the 10 Hz animation would
    // otherwise dirty the whole card while Petey sits perfectly still.
    int faceEyeHeight=-1,facePupilX=-1,facePupilY=-1,faceMouthHeight=-1;
    long faceColor=-1;
    // The Desk companion home (DeskFace.cpp): Petey's face, what he says under
    // it, and the glance tiles. The face repaints only the parts that moved,
    // and all of it only while a mood animates.
    bool deskFace=false,deskShown=false,deskEasing=false;FacePose deskPose;DeskMood deskMoodShown=DeskMood::Content;
    bool deskBlinkShown=false,deskBlinkNext=false;uint32_t deskColorShown=0;
    // The moment and microphone level the face was last posed at; drawing
    // uses these rather than the live model, so it matches what was invalidated.
    uint32_t deskTime=0;unsigned deskLevel=0;
    lv_obj_t *subtitle=nullptr,*tileCaption[3]={},*tileValue[3]={},*tileBar[3]={};
    void companionFace(int x,int y,float scale);void companion();void animateCompanion();void refreshCompanion();
    void invalidateCompanion(const FacePose &was,const FacePose &now,bool whole);
    static void drawCompanion(lv_event_t *e);
    // Tasks (TaskPages.cpp) rebuild when the list itself changes.
    uint32_t builtTasks=0;bool composeTask=false;
    uint32_t tasksSignature() const;void tasks();void refreshTasks();
    // Event-badge jack-o'-lantern and its bursts, drawn in BadgeEffects.cpp.
    PumpkinPose pose,shownPose;
    lv_area_t head{};bool pumpkin=false,largePumpkin=false,burstShown=false;
    // Where burst particles were last frame, as a 40 px tile mask per row, so
    // a burst repaints only the rows it touches rather than the whole screen.
    uint8_t burstTiles[12]={};
    // The particles as invalidated this tick, drawn exactly so: computed once
    // rather than once per repainted area, and a refresh between ticks cannot
    // draw them somewhere that was never invalidated.
    Particle *burstNow=nullptr;uint8_t burstCount=0;uint32_t burstElapsed=0;
    void invalidateBurst(bool bursting);
    lv_obj_t *bubble=nullptr,*popCount=nullptr;
    uint32_t shownPopped=UINT32_MAX;int burstX=160,burstY=200;
    void pumpkinFace(lv_obj_t *parent,int x,int y,int w,int h,const lv_area_t &body,bool large);
    void animatePumpkin();
    void invalidatePose(const PumpkinPose &was,const PumpkinPose &now);
    static void drawPumpkin(lv_event_t *e);
    static void drawBurst(lv_event_t *e);
    // The finale's full-screen moment: created hidden on Petey's pages, last,
    // so that when shown it covers everything and LVGL draws nothing beneath.
    lv_obj_t *takeover=nullptr;
    // After its first whole paint, the moon scene repaints only the witch
    // (where she is and where she was) and the bats.
    bool takeoverPainted=false;lv_area_t witchShown{};uint32_t takeoverU=0;
    void finaleScreen();
    void invalidateTakeover(uint32_t sinceTakeover);
    static void drawTakeover(lv_event_t *e);
    // Pumpkin Patch (PatchPage.cpp).
    lv_obj_t *patchField=nullptr,*patchScore=nullptr,*patchClock=nullptr;
    uint32_t builtPatchRevision=0;
    void patch();void refreshPatch();
    static void drawPatch(lv_event_t *e);
    // Treats (TreatPages.cpp): the hub, carving and the crystal ball.
    lv_obj_t *treatCanvas=nullptr,*fortuneText=nullptr;
    uint32_t shownTreats=UINT32_MAX,builtTreatsRevision=0;
    void treats();void carvePage();void crystal();void refreshTreats();
    static void drawTreatTile(lv_event_t *e);static void drawCarve(lv_event_t *e);static void drawCrystal(lv_event_t *e);
    static void drawSwatch(lv_event_t *e);
    // The event badge's ghost detector: a radar that sweeps over what the
    // scans find, shown as ghosts and bats, never by name.
    lv_obj_t *radar=nullptr;
    void ghostRadar();void refreshRadar();static void drawRadar(lv_event_t *e);
    // The gear that opens Settings answers only to a long hold, timed here
    // rather than by LVGL's press events, and carried across short gaps in
    // the touch reports so a hold is not lost to one missed sample.
    lv_obj_t *gear=nullptr;
    uint32_t gearHeldAt=0,gearReleasedAt=0,gearPresses=0,gearLongest=0;bool gearDown=false,gearFired=false;
    void refreshGear();
    static void gearEvent(lv_event_t *e);static void drawGear(lv_event_t *e);
    // Speech bubble: what it shows, since when, and whether that was an idle line.
    char bubbleText[48]="";uint32_t bubbleAt=0;bool bubbleIdle=true;
    // Badge settings rebuild when a stepper changes a value it shows.
    uint8_t builtBrightness=0,builtVolume=0;
    bool confirmDesk=false;
    lv_obj_t *otaPanel=nullptr,*otaTitle=nullptr,*otaDetail=nullptr,*otaBar=nullptr;
    AssetTile art;lv_img_dsc_t artDescriptor{};
    lv_obj_t *labHealth[8]={},*labDetail[8]={},*labAge[8]={},*labBar[8]={};
    lv_obj_t *labSummary=nullptr,*storageText=nullptr,*utilityText=nullptr;
    lv_obj_t *labUp=nullptr,*labDown=nullptr;
    unsigned labPage=0;bool labPageChanged=false;
    static void labScroll(lv_event_t *e);
    lv_obj_t *button(lv_obj_t *parent,const char *text,int x,int y,int w,int h,Action action,bool primary=false);
    void bind(lv_obj_t*,Action,lv_event_code_t event=LV_EVENT_CLICKED);
    static void event(lv_event_t *e);
    void title(const char *heading,const char *caption);
    void timers();void voice();
    lv_obj_t *gladiatorCanvas=nullptr,*gladiatorStatus=nullptr,*gladiatorRange=nullptr,*gladiatorPower=nullptr;
    uint32_t gladiatorDrawAt=0;
    lv_obj_t *cameraImage=nullptr;lv_img_dsc_t cameraDescriptor{};uint32_t cameraSequence=0;
    void camera();void refreshCamera();
    void gladiator();void refreshGladiator();static void drawGladiator(lv_event_t *e);
    void badge();void projects();void website();void moods();void badgeSettings();
    void radio();void settings();void system();
    void utilities();void refreshLab();void refreshUtilities();
    void robot(lv_obj_t *parent,int x,int y,int w,int h);
    void animateFace();void refreshRadio();void refreshText();
    void deskConfirmation();
    bool landscape() const { return m->settings.mode==Mode::Desk && m->settings.deskLandscape; }
    unsigned accent() const;
};
}
