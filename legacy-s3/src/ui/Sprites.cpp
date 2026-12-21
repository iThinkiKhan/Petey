#include "Sprites.h"
#include "src/draw/sw/lv_draw_sw.h"
#include <cmath>
#include <vector>
#if defined(ARDUINO)
#include <esp_heap_caps.h>
void *petey::art::artMemory(size_t bytes) {return heap_caps_malloc(bytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);}
#else
#include <cstdlib>
void *petey::art::artMemory(size_t bytes) {return std::malloc(bytes);}
#endif
namespace petey::art {
namespace {
constexpr float pumpkinSizes[]={18,21,24,27,30,33,36,39,42},squashes[]={0.55f,0.7f,0.85f,1.0f};
constexpr float candySizes[]={15,19,23},batSizes[]={26,33,40},ghostSizes[]={34,40,46,52};
constexpr unsigned candyAngles=12,batFlaps=5;
constexpr float tau=6.2831853f;
Sprite pumpkins[9][4],candies[3][candyAngles],bats[3][batFlaps],ghosts[4];
// Renders a sprite twice, over black and over white, through a throwaway
// display, and recovers each pixel's colour and coverage from the pair: how
// much of the white shows through is how transparent the pixel is. LVGL 8
// cannot draw into an alpha image directly in this configuration.
template<typename Draw> bool render(Sprite &out,int w,int h,Draw draw) {
    std::vector<lv_color_t> onBlack(size_t(w)*h),onWhite(size_t(w)*h);
    for(int pass=0;pass<2;++pass) {
        lv_color_t *buffer=pass?onWhite.data():onBlack.data();
        const lv_color_t ground=pass?lv_color_white():lv_color_black();
        for(int i=0;i<w*h;++i) buffer[i]=ground;
        lv_area_t clip={0,0,lv_coord_t(w-1),lv_coord_t(h-1)};
        lv_disp_t disp;lv_disp_drv_t driver;lv_memset_00(&disp,sizeof(disp));disp.driver=&driver;
        lv_disp_drv_init(&driver);driver.hor_res=lv_coord_t(w);driver.ver_res=lv_coord_t(h);
        lv_draw_sw_ctx_t context;lv_draw_sw_init_ctx(&driver,&context.base_draw);driver.draw_ctx=&context.base_draw;
        context.base_draw.clip_area=&clip;context.base_draw.buf_area=&clip;context.base_draw.buf=buffer;
        lv_disp_t *was=_lv_refr_get_disp_refreshing();_lv_refr_set_disp_refreshing(&disp);
        draw(Painter{&context.base_draw},w/2.0f,h/2.0f);
        _lv_refr_set_disp_refreshing(was);
        lv_draw_sw_deinit_ctx(&driver,&context.base_draw);
    }
    auto *data=static_cast<uint8_t*>(artMemory(size_t(w)*h*3));
    if(!data) return false;
    for(int i=0;i<w*h;++i) {
        const lv_color_t b=onBlack[i],o=onWhite[i];
        // Green has six bits, the finest measure of the white showing through.
        const int alpha=std::max(0,std::min(255,255-(int(LV_COLOR_GET_G(o))-int(LV_COLOR_GET_G(b)))*255/63));
        lv_color_t c=lv_color_black();
        if(alpha) {
            // Over black the colour came out multiplied by its coverage; undo that.
            LV_COLOR_SET_R(c,std::min(31,int(LV_COLOR_GET_R(b))*255/alpha));
            LV_COLOR_SET_G(c,std::min(63,int(LV_COLOR_GET_G(b))*255/alpha));
            LV_COLOR_SET_B(c,std::min(31,int(LV_COLOR_GET_B(b))*255/alpha));
        }
        memcpy(data+i*3,&c,2);data[i*3+2]=uint8_t(alpha);
    }
    out.image.header.cf=LV_IMG_CF_TRUE_COLOR_ALPHA;out.image.header.w=uint32_t(w);out.image.header.h=uint32_t(h);
    out.image.data_size=uint32_t(w*h*3);out.image.data=data;out.ox=lv_coord_t(-w/2);out.oy=lv_coord_t(-h/2);
    return true;
}
template<size_t N> int nearest(const float (&values)[N],float v) {
    int best=0;for(int i=1;i<int(N);++i) if(std::fabs(values[i]-v)<std::fabs(values[best]-v)) best=i;
    return best;
}
bool built=false;
}
void buildSprites() {
    if(built) return;
    for(int s=0;s<9;++s) for(int k=0;k<4;++k) {
        const float size=pumpkinSizes[s],squash=squashes[k];
        // A squash of k is what a spin of acos((k-0.55)/0.45) draws.
        const float spin=std::acos(std::min(1.0f,(squash-0.55f)/0.45f));
        render(pumpkins[s][k],int(size)+6,int(1.2f*size)+6,[&](const Painter &p,float x,float y) {drawMiniPumpkin(p,x,y,size,spin);});
    }
    for(int s=0;s<3;++s) for(unsigned a=0;a<candyAngles;++a) {
        const float size=candySizes[s],spin=float(a)/candyAngles*tau/0.45f;
        render(candies[s][a],int(1.5f*size)+4,int(1.5f*size)+4,[&](const Painter &p,float x,float y) {drawCandyCorn(p,x,y,size,spin);});
    }
    for(int s=0;s<3;++s) for(unsigned f=0;f<batFlaps;++f) {
        const float size=batSizes[s],flap=std::asin(-1.0f+2.0f*f/(batFlaps-1));
        render(bats[s][f],int(1.2f*size)+6,int(0.9f*size)+6,[&](const Painter &p,float x,float y) {drawBat(p,x,y,size,flap,batBody);});
    }
    for(int s=0;s<4;++s) {
        const float size=ghostSizes[s];
        render(ghosts[s],int(0.72f*size)+6,int(size)+6,[&](const Painter &p,float x,float y) {drawGhost(p,x,y,size,LV_OPA_COVER);});
    }
    built=true;
}
const Sprite *pumpkinSprite(float size,float squash) {
    if(!built || size<16) return nullptr;
    const auto &sprite=pumpkins[nearest(pumpkinSizes,size)][nearest(squashes,squash)];
    return sprite.image.data?&sprite:nullptr;
}
const Sprite *candySprite(float size,float angle) {
    if(!built || size<13) return nullptr;
    float turn=std::fmod(angle,tau);if(turn<0) turn+=tau;
    const auto &sprite=candies[nearest(candySizes,size)][unsigned(std::lround(turn/tau*candyAngles))%candyAngles];
    return sprite.image.data?&sprite:nullptr;
}
const Sprite *batSprite(float size,float flap) {
    if(!built || size<20) return nullptr;
    const auto &sprite=bats[nearest(batSizes,size)][unsigned(std::lround((std::sin(flap)+1)/2*(batFlaps-1)))];
    return sprite.image.data?&sprite:nullptr;
}
const Sprite *ghostSprite(float size) {
    if(!built || size<28) return nullptr;
    const auto &sprite=ghosts[nearest(ghostSizes,size)];
    return sprite.image.data?&sprite:nullptr;
}
void drawSprite(const Painter &p,const Sprite &sprite,float x,float y,lv_opa_t opa) {
    lv_draw_img_dsc_t d;lv_draw_img_dsc_init(&d);d.opa=opa;
    const lv_coord_t x1=lv_coord_t(Painter::px(x)+sprite.ox),y1=lv_coord_t(Painter::px(y)+sprite.oy);
    const lv_area_t area={x1,y1,lv_coord_t(x1+lv_coord_t(sprite.image.header.w)-1),lv_coord_t(y1+lv_coord_t(sprite.image.header.h)-1)};
    lv_draw_img(p.ctx,&d,&area,&sprite.image);
}
}
