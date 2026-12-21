#pragma once
// Pre-rendered burst particles. A party draws dozens of mini pumpkins, candy
// corn, bats and ghosts every frame, each several anti-aliased shapes; drawn
// once into small images and blitted, a particle costs one copy instead.
// Internal to src/ui.
#include "BadgeArt.h"
namespace petey::art {
struct Sprite {lv_img_dsc_t image{};lv_coord_t ox=0,oy=0;};   // top-left relative to the particle's centre
// Long-lived drawing memory, in PSRAM on the board: internal RAM is scarce.
void *artMemory(size_t bytes);
// Builds every sprite. Call with LVGL idle, never from inside a draw.
void buildSprites();
// nullptr when no sprite fits, e.g. a particle still popping in: draw it live.
const Sprite *pumpkinSprite(float size,float squash);
const Sprite *candySprite(float size,float angle);
const Sprite *batSprite(float size,float flap);
const Sprite *ghostSprite(float size);
void drawSprite(const Painter &p,const Sprite &sprite,float x,float y,lv_opa_t opa=LV_OPA_COVER);
}
