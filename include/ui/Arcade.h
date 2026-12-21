#pragma once
#include "lvgl.h"
#include "core/Games.h"
#include "core/ArcadePlus.h"
#include "core/ArcadeSound.h"
#include <cstdint>

namespace desktop {
// Bunker Arcade: seven touch games. The menu lives on a desktop
// page; a game takes the full screen until Exit. All input is handled inside
// LVGL events (the display lock is already held) for the lowest touch latency.
class Arcade {
public:
    enum class Game {Meteor,Merge,Match,Duel,Drift,Reactor,Swarm,None};
    static constexpr int count=7;
    void build(lv_obj_t *page,lv_obj_t *screen);
    void tick(uint32_t now);
    void launch(Game game);
    void exit();
    bool playing() const {return game_!=Game::None;}
    Game game() const {return game_;}
    uint32_t best(Game game) const {return best_[int(game)];}
    // Host checks drive the same rules the touch handlers use.
    games::MeteorGame &meteor(){return meteor_;}
    games::MergeGame &merge(){return merge_;}
    games::MatchGame &match(){return match_;}
    games::DuelGame &duel(){return duel_;}
    void swipe(games::Direction d);
    void tapCard(int index);
    void tapMeteor(int index);
    void tapDuel(int side);
    void toggleDuelMode();
    void restart();
    void togglePause();
    bool paused() const {return paused_;}
    void undoMerge();
    void overdrive();
    void peek();
    games::DriftGame &drift(){return drift_;}
    games::ReactorGame &reactor(){return reactor_;}
    games::SwarmGame &swarm(){return swarm_;}
    void aim(float x,float y,bool pressed=true);
    void chooseUpgrade(int index);
    void setSound(ArcadeSoundBus *bus){sound_=bus;}
private:
    lv_draw_buf_t *art_[14]{};
    lv_obj_t *meteorArt_[games::MeteorGame::maxMeteors]{},*mutantArt_[16]{},*duelPips_[2][5]{};
    void buildArt();
    ArcadeSoundBus *sound_=nullptr;
    void sound(GameSound cue,unsigned pitch=0){if(sound_)sound_->push(cue,pitch);}
    games::DriftGame drift_;games::ReactorGame reactor_;games::SwarmGame swarm_;
    lv_obj_t *pixelImage_=nullptr,*plusStatus_=nullptr,*plusHint_=nullptr,*boostButton_=nullptr;
    lv_obj_t *upgradePanel_=nullptr,*upgradeButtons_[3]{};
    lv_draw_buf_t *pixelBuffer_=nullptr;
    uint32_t pixelAt_=0;
    void buildPlus();void renderPlus();void tickPlus(uint32_t now);
    static void onPlayfield(lv_event_t *e);static void onBoost(lv_event_t *e);static void onUpgrade(lv_event_t *e);
    Game game_=Game::None;
    uint32_t now_=0,tickAt_=0,seed_=0x51A7E5u,best_[count]{},endedAt_=0;
    bool bestsLoaded_=false,record_=false;
    bool duelCpu_=true;
    bool paused_=false;
    uint32_t pauseWall_=0,pauseGame_=0,pausedTotal_=0,feedbackAt_=0;
    int matchLast_[games::MatchGame::cards]{};
    uint32_t matchFlipAt_[games::MatchGame::cards]{};
    games::MergeGame mergeUndo_;
    bool canUndo_=false,peekUsed_=false;
    uint32_t peekUntil_=0;
    games::MeteorGame meteor_;games::MergeGame merge_;games::MatchGame match_;games::DuelGame duel_;
    lv_obj_t *layer_=nullptr,*stages_[count]{},*title_=nullptr,*scoreLabel_=nullptr,*bestLabel_=nullptr;
    lv_obj_t *cardBest_[count]{},*overPanel_=nullptr,*overTitle_=nullptr,*overText_=nullptr,*overQuip_=nullptr;
    lv_obj_t *modeButton_=nullptr,*restartButton_=nullptr,*exitButton_=nullptr,*againButton_=nullptr,*menuButton_=nullptr;
    lv_obj_t *pauseButton_=nullptr,*pausePanel_=nullptr,*resumeButton_=nullptr,*starsLabel_=nullptr;
    lv_obj_t *goals_[count]{},*progress_[count]{},*feedback_=nullptr;
    lv_obj_t *undoButton_=nullptr,*overdriveButton_=nullptr,*peekButton_=nullptr;
    [[maybe_unused]] unsigned loadTries_=0; // NVS retry budget (firmware only)
    // Meteor Storm
    lv_obj_t *meteors_[games::MeteorGame::maxMeteors]{},*cores_[games::MeteorGame::maxMeteors]{};
    lv_obj_t *blasts_[games::MeteorGame::maxBlasts]{},*blastText_[games::MeteorGame::maxBlasts]{};
    lv_obj_t *shieldPips_[games::MeteorGame::maxShields]{},*bunker_=nullptr,*bunkerGlow_=nullptr,*waveLabel_=nullptr,*comboLabel_=nullptr;
    // Scrap Merge
    lv_obj_t *arrows_[4]{},*board_=nullptr,*tiles_[4][4]{},*tileText_[4][4]{},*biggestLabel_=nullptr;
    lv_obj_t *slideTiles_[16]{},*slideText_[16]{};
    uint32_t mergeMovedAt_=0;lv_point_t swipeFrom_{};bool swiping_=false;
    // Mutant Match
    lv_obj_t *cards_[games::MatchGame::cards]{},*cardFace_[games::MatchGame::cards]{},*cardBack_[games::MatchGame::cards]{};
    lv_obj_t *movesLabel_=nullptr,*pairsLabel_=nullptr,*clockLabel_=nullptr,*matchHint_=nullptr;
    // Quick Draw
    lv_obj_t *halves_[2]{},*duelScore_[2]{},*duelName_[2]{},*duelNote_[2]{},*signal_=nullptr,*signalText_=nullptr,*duelBanner_=nullptr;

    uint32_t time() const;
    uint32_t nextSeed();
    void buildMenu(lv_obj_t *page);
    void buildHud();
    void buildMeteor(lv_obj_t *stage);
    void buildMerge(lv_obj_t *stage);
    void buildMatch(lv_obj_t *stage);
    void buildDuel(lv_obj_t *stage);
    void renderMeteor();void renderMerge();void renderMatch();void renderDuel();
    void renderHud();
    void renderProgress();
    void gameOver(uint32_t score,bool lowerIsBetter=false);
    void loadBests();void saveBests();
    static void onCard(lv_event_t *e);static void onMeteor(lv_event_t *e);static void onBoard(lv_event_t *e);
    static void onArrow(lv_event_t *e);static void onMatch(lv_event_t *e);static void onDuel(lv_event_t *e);
    static void onHud(lv_event_t *e);
};
}
