#include "ui/Ui.h"
#include "ui/Theme.h"
#include "core/Experience.h"
#include "BadgeArt.h"
#include <cstdio>
namespace petey {
using namespace theme;
using namespace art;
namespace {
constexpr unsigned holeDark=0x1E120B,dirt=0x5A3A22,dirtLight=0x71492B,goldFace=0xFFD447,goldSides=0xE0A418;
constexpr unsigned cardNavy=0x22457F;
// Where a thing rises out of its hole: up quickly, down as it leaves.
float patchRise(uint32_t since,uint32_t left) {
    const float up=std::min(1.0f,since/110.0f),down=std::min(1.0f,left/140.0f),f=std::min(up,down);
    return 1-(1-f)*(1-f);
}
void drawSprite(const Painter &p,PatchKind kind,float x,float y,float time) {
    switch(kind) {
        case PatchKind::Pumpkin:drawMiniPumpkin(p,x,y,52,0);break;
        case PatchKind::Golden:
            drawMiniPumpkin(p,x,y,52,0,goldFace,goldSides);
            drawSpark(p,x+22,y-20,12,LV_OPA_COVER);drawSpark(p,x-24,y-6,9,LV_OPA_COVER);break;
        case PatchKind::Ghost:drawGhost(p,x,y+4,54,LV_OPA_COVER);break;
        case PatchKind::Bat:drawBat(p,x,y+2,62,time*24,batBody);break;
    }
}
void drawText(lv_draw_ctx_t *ctx,const char *text,const lv_font_t *font,unsigned colour,int x1,int y1,int x2) {
    lv_draw_label_dsc_t d;lv_draw_label_dsc_init(&d);
    d.font=font;d.color=lv_color_hex(colour);d.align=LV_TEXT_ALIGN_CENTER;
    const lv_area_t area={lv_coord_t(x1),lv_coord_t(y1),lv_coord_t(x2),lv_coord_t(y1+font->line_height)};
    lv_draw_label(ctx,&d,&area,text,nullptr);
}
// The key on the start card, drawn with the same sprites as the game.
void drawLegend(lv_event_t *e) {
    const Painter p{lv_event_get_draw_ctx(e)};
    lv_area_t a;lv_obj_get_coords(lv_event_get_target(e),&a);
    const PatchKind kinds[]={PatchKind::Pumpkin,PatchKind::Ghost,PatchKind::Golden,PatchKind::Bat};
    for(unsigned i=0;i<4;++i) drawSprite(p,kinds[i],a.x1+40+(i%2)*140,a.y1+76+(i/2)*62,0.3f);
}
}
void Ui::patch() {
    lv_obj_add_flag(content,LV_OBJ_FLAG_HIDDEN);
    const auto &g=m->patch;
    label(root,"PUMPKIN PATCH",16,46,200,&lv_font_montserrat_20,badgeOrange);
    patchClock=label(root,"0:20",204,40,100,&lv_font_montserrat_28,badgeWhite);
    lv_obj_set_style_text_align(patchClock,LV_TEXT_ALIGN_RIGHT,0);
    patchScore=label(root,"",16,76,288,&lv_font_montserrat_14,badgePale);
    builtPatchRevision=g.revision;
    if(g.phase==PatchPhase::Playing) {
        // The field draws everything; nine clear cells take the taps, on press
        // rather than release, because a whack is a press.
        patchField=box(root,10,100,300,318,badgeNavy,0);lv_obj_set_style_bg_opa(patchField,LV_OPA_TRANSP,0);
        lv_obj_add_event_cb(patchField,drawPatch,LV_EVENT_DRAW_MAIN,this);
        for(int c=0;c<int(patchCells);++c) {
            auto *cell=box(patchField,(c%3)*100,(c/3)*106,100,106,badgeNavy,0);
            lv_obj_set_style_bg_opa(cell,LV_OPA_TRANSP,0);lv_obj_add_flag(cell,LV_OBJ_FLAG_CLICKABLE);
            bind(cell,{ActionType::PatchHit,c},LV_EVENT_PRESSED);
        }
        refreshPatch();return;
    }
    auto *card=box(root,16,100,288,316,cardNavy,18);
    char text[64];const uint16_t best=tonightBest(*m);
    if(g.phase==PatchPhase::Ready) {
        label(card,"Smash the pumpkins!",16,14,256,&lv_font_montserrat_20,badgeWhite);
        lv_obj_add_event_cb(card,drawLegend,LV_EVENT_DRAW_MAIN,this);
        const char *keys[]={"+1","+3 quick!","+5 rare!","-2 don't!"};
        for(unsigned i=0;i<4;++i) label(card,keys[i],i%2?222:78,66+(i/2)*62,i%2?62:80,&lv_font_montserrat_16,i==3?0xFF8585:badgeWhite);
        label(card,"20 seconds. Tap as fast as you can!",16,182,256,&lv_font_montserrat_14,badgePale);
        button(card,"START",24,214,240,56,{ActionType::PatchStart},true);
        if(best) snprintf(text,sizeof(text),"Best tonight: %u",unsigned(best));else snprintf(text,sizeof(text),"No best score yet tonight. Be the first!");
        auto *note=label(card,text,16,282,256,&lv_font_montserrat_12,badgePale);lv_obj_set_style_text_align(note,LV_TEXT_ALIGN_CENTER,0);
    } else {
        label(card,"TIME!",16,14,256,&lv_font_montserrat_28,badgeOrange);
        snprintf(text,sizeof(text),"You scored %d",g.score);label(card,text,16,54,256,&lv_font_montserrat_24,badgeWhite);
        if(g.newBest) label(card,"NEW BEST TONIGHT!",16,92,256,&lv_font_montserrat_16,badgeOrange);
        else {snprintf(text,sizeof(text),"Best tonight: %u",unsigned(best));label(card,text,16,94,256,&lv_font_montserrat_14,badgePale);}
        snprintf(text,sizeof(text),"%u pumpkin%s smashed for Petey's tally.",unsigned(g.smashed),g.smashed==1?"":"s");
        label(card,text,16,122,256,&lv_font_montserrat_12,badgePale);
        button(card,"Play again",24,164,240,52,{ActionType::PatchStart},true);
        button(card,"Scan to meet Jim",24,228,240,48,{ActionType::Navigate,int(Page::Website)});
    }
    refreshPatch();
}
void Ui::refreshPatch() {
    if(!patchClock) return;
    const auto &g=m->patch;char text[64];
    const int32_t t=g.elapsed(m->now);
    const uint32_t left=g.phase!=PatchPhase::Playing?(g.phase==PatchPhase::Over?0:patchRoundMs):
                        t<0?patchRoundMs:t>=int32_t(patchRoundMs)?0:patchRoundMs-uint32_t(t);
    const unsigned seconds=(left+999)/1000;
    snprintf(text,sizeof(text),"0:%02u",seconds);set(patchClock,text);
    if(lv_obj_get_style_text_color(patchClock,0).full!=color(seconds<=5 && g.phase==PatchPhase::Playing?badgeOrange:badgeWhite).full)
        lv_obj_set_style_text_color(patchClock,color(seconds<=5 && g.phase==PatchPhase::Playing?badgeOrange:badgeWhite),0);
    const uint16_t best=tonightBest(*m);
    if(best) snprintf(text,sizeof(text),"SCORE %d     BEST TONIGHT %u",g.score,unsigned(best));
    else snprintf(text,sizeof(text),"SCORE %d",g.score);
    set(patchScore,text);
    if(patchField) lv_obj_invalidate(patchField);
}
void Ui::drawPatch(lv_event_t *e) {
    auto &ui=*static_cast<Ui*>(lv_event_get_user_data(e));
    lv_draw_ctx_t *ctx=lv_event_get_draw_ctx(e);const Painter p{ctx};
    lv_area_t a;lv_obj_get_coords(lv_event_get_target(e),&a);
    const auto &g=ui.m->patch;const int32_t t=g.elapsed(ui.m->now);const float time=ui.m->now/1000.0f;
    // Row by row, top first, so each mound's front lip hides the lower part
    // of whatever is climbing out of it and overlaps the row behind.
    for(unsigned c=0;c<patchCells;++c) {
        const float cx=a.x1+(c%3)*100+50,base=a.y1+(c/3)*106+84;
        p.pill(cx-38,base-10,76,22,holeDark);
        if(t>=0) for(unsigned i=0;i<g.count;++i) {
            const auto &s=g.spawns[i];
            if(s.cell()!=c || g.hit(i) || !s.showing(uint32_t(t))) continue;
            const float rise=patchRise(uint32_t(t)-s.at,s.at+s.lifeMs()-uint32_t(t));
            drawSprite(p,s.kind(),cx,base-24+(1-rise)*50,time);
        }
        p.pill(cx-46,base,92,22,dirt);p.pill(cx-30,base+2,60,7,dirtLight);
    }
    // Where the last tap landed: seeds fly out and the score change floats up.
    const uint32_t since=ui.m->now-g.lastHitAt;
    if(g.lastHitAt && since<500) {
        const float cx=a.x1+(g.lastCell%3)*100+50,cy=a.y1+(g.lastCell/3)*106+58,f=since/500.0f;
        const unsigned seed=g.lastValue<0?batEyes:g.lastValue>=5?goldFace:g.lastValue>=3?ghostWhite:skin;
        for(unsigned k=0;k<8;++k) {
            const float angle=k*0.785f+0.3f;
            p.circle(cx+std::cos(angle)*40*f,cy+std::sin(angle)*30*f-10*f,4*(1-f)+1,seed,lv_opa_t(255*(1-f)));
        }
        char text[8];snprintf(text,sizeof(text),"%+d",g.lastValue);
        drawText(ctx,text,&lv_font_montserrat_28,g.lastValue<0?0xFF8585:badgeWhite,int(cx)-50,int(cy-28-30*f),int(cx)+50);
    }
    if(t<0) drawText(ctx,"READY...",&lv_font_montserrat_48,badgeWhite,a.x1,a.y1+120,a.x2);
    else if(t<450) drawText(ctx,"GO!",&lv_font_montserrat_48,badgeOrange,a.x1,a.y1+120,a.x2);
}
}
