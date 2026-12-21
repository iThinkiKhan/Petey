// The Desk companion: Petey's face as the Desk home, what he says under it,
// and the glance tiles beside it. Moods and lines come from core/Companion.h.
#include "ui/Ui.h"
#include "ui/Theme.h"
#include "BadgeArt.h"
#include <cstdio>
#include <cmath>
#include <algorithm>
namespace petey {
using namespace theme;
namespace {
// The face inside its object, at scale 1. The same in both orientations.
constexpr float faceW=296,faceH=184,eyeDX=60,eyeW=80,eyeH=96,eyeCY=82,mouthY=154,mouthW=56,mouthT=8;
constexpr unsigned blushPink=0xFF8FB1,sparkle=0xFFE9A0;
// A lid is a line across the eye; the eye shows only on one side of it.
struct LineMask {
    lv_draw_mask_line_param_t param{};int16_t id=LV_MASK_ID_INV;
    void add(float x1,float y1,float x2,float y2,lv_draw_mask_line_side_t side) {
        lv_draw_mask_line_points_init(&param,lv_coord_t(std::lround(x1)),lv_coord_t(std::lround(y1)),
                                      lv_coord_t(std::lround(x2)),lv_coord_t(std::lround(y2)),side);
        id=lv_draw_mask_add(&param,nullptr);
    }
    ~LineMask() {if(id!=LV_MASK_ID_INV) {lv_draw_mask_remove_id(id);lv_draw_mask_free_param(&param);}}
};
void arc(const art::Painter &p,float cx,float cy,float r,float width,uint16_t from,uint16_t to,unsigned c,lv_opa_t opa=LV_OPA_COVER) {
    lv_draw_arc_dsc_t d;lv_draw_arc_dsc_init(&d);d.color=lv_color_hex(c);d.opa=opa;d.rounded=1;
    d.width=lv_coord_t(std::max(1.0f,std::round(width)));
    const lv_point_t centre={art::Painter::px(cx),art::Painter::px(cy)};
    lv_draw_arc(p.ctx,&d,&centre,uint16_t(std::max(1.0f,std::round(r))),from,to);
}
// A four-pointed twinkle, as two crossed diamonds: LVGL fills only convex shapes.
void twinkle(const art::Painter &p,float x,float y,float r,unsigned c) {
    const lv_point_t tall[4]={{art::Painter::px(x),art::Painter::px(y-r)},{art::Painter::px(x+r*0.28f),art::Painter::px(y)},
                              {art::Painter::px(x),art::Painter::px(y+r)},{art::Painter::px(x-r*0.28f),art::Painter::px(y)}};
    const lv_point_t wide[4]={{art::Painter::px(x-r),art::Painter::px(y)},{art::Painter::px(x),art::Painter::px(y-r*0.28f)},
                              {art::Painter::px(x+r),art::Painter::px(y)},{art::Painter::px(x),art::Painter::px(y+r*0.28f)}};
    p.polygon(tall,4,c);p.polygon(wide,4,c);
}
void text(const art::Painter &p,float x,float y,const char *s,const lv_font_t *font,unsigned c,lv_opa_t opa) {
    lv_draw_label_dsc_t d;lv_draw_label_dsc_init(&d);d.font=font;d.color=lv_color_hex(c);d.opa=opa;
    const lv_area_t a={art::Painter::px(x),art::Painter::px(y),lv_coord_t(art::Painter::px(x)+40),lv_coord_t(art::Painter::px(y)+30)};
    lv_draw_label(p.ctx,&d,&a,s,nullptr);
}
unsigned moodTint(DeskMood mood) {
    return mood==DeskMood::Thinking || mood==DeskMood::Concerned?amber:mood==DeskMood::Oops?red:cyan;
}
// Everything below is drawn from the object's top-left corner (ox, oy) at scale k.
void drawFace(const art::Painter &p,float ox,float oy,float k,const FacePose &f,DeskMood mood,bool blink,unsigned tint,uint32_t now,unsigned level) {
    const float cx=ox+faceW*k/2,s=f.scale/100.0f,ew=eyeW*k,eh=eyeH*k*s,ey=oy+(eyeCY+f.bob)*k;
    const float t=float(now);
    for(int i=0;i<2;++i) {
        const float side=i?1.0f:-1.0f,ex=cx+side*eyeDX*k,x1=ex-ew/2,y1=ey-eh/2,x2=ex+ew/2,y2=ey+eh/2;
        // Blush as three short pink strokes: a soft pink disc only goes muddy
        // on this dark background.
        if(f.blush>=40) for(int s=-1;s<=1;++s) {
            const float bx=ex+side*ew*0.22f+s*8*k,by=y2+12*k;
            art::bar(p,bx-2.5f*k,by+4.5f*k,bx+2.5f*k,by-4.5f*k,1.5f*k,blushPink);
        }
        if(blink || f.open<=6) {p.pill(x1+4*k,ey+eh*0.18f,ew-8*k,std::max(4.0f,7*k),tint);continue;}
        if(f.happy>=50) {arc(p,ex,ey+eh*0.24f,ew*0.40f,10*k,200,340,tint);continue;}
        // The inner corner faces the middle of the face: the left eye's right edge.
        const float lid=y1+eh*(100-f.open)/100.0f,slope=eh*0.5f*f.tilt/100.0f;
        const float innerX=i?x1:x2,outerX=i?x2:x1;
        LineMask top,bottom;
        if(f.open<100 || f.tilt) top.add(innerX,lid-slope,outerX,lid+slope,LV_DRAW_MASK_LINE_SIDE_BOTTOM);
        if(f.lower>0) {const float low=y2-eh*0.55f*f.lower/100.0f;bottom.add(x1-10,low,x2+10,low,LV_DRAW_MASK_LINE_SIDE_TOP);}
        p.rect(x1,y1,ew,eh,tint,lv_coord_t(std::min(ew,eh)*0.42f));
        const float pw=ew*0.34f,ph=eh*0.42f,roomX=(ew-pw)/2-7*k,roomY=(eh-ph)/2-7*k;
        const float px=ex+roomX*f.lookX/100.0f-pw/2,py=ey+roomY*f.lookY/100.0f-ph/2;
        p.rect(px,py,pw,ph,background,lv_coord_t(pw*0.45f));
        p.circle(px+pw*0.32f,py+ph*0.24f,std::max(2.0f,3.5f*k),ink);
    }
    // The mouth: a line that bends into a smile or a frown, or, opened, an
    // O for surprise and speech and a D for a laugh.
    const float mx=cx,my=oy+(mouthY+f.bob)*k,w=mouthW*k*f.mouthWidth/100.0f,thick=mouthT*k;
    if(f.mouthOpen>=10) {
        if(f.smile>=40) {
            // A D laugh: a half disc under a straight upper lip, dark inside.
            const float r=w/2,top=my-4*k;
            LineMask lip,inside;lip.add(mx-r-4,top,mx+r+4,top,LV_DRAW_MASK_LINE_SIDE_BOTTOM);
            p.circle(mx,top,r,tint);
            inside.add(mx-r-4,top+thick*0.8f,mx+r+4,top+thick*0.8f,LV_DRAW_MASK_LINE_SIDE_BOTTOM);
            p.circle(mx,top,r-thick,background);
            p.circle(mx,top+r-thick-r*0.28f,r*0.34f,blushPink);
        } else {
            const float oh=(6+f.mouthOpen*0.30f)*k,ow=std::max(thick*2.5f,w*0.62f);
            p.pill(mx-ow/2,my-oh/2,ow,oh,tint);
            p.pill(mx-ow/2+thick*0.7f,my-oh/2+thick*0.7f,ow-thick*1.4f,std::max(1.0f,oh-thick*1.4f),background);
        }
    } else if(std::abs(f.smile)<8) p.pill(mx-w/2,my-thick/2,w,thick,tint);
    else {
        const float a=(10+60*std::abs(f.smile)/100.0f)*3.14159265f/180,r=(w/2)/std::sin(a),c=r*std::cos(a);
        const uint16_t span=uint16_t(std::lround(a*180/3.14159265f));
        if(f.smile>0) arc(p,mx,my-c,r,thick,uint16_t(90-span),uint16_t(90+span),tint);
        else arc(p,mx,my+c,r,thick,uint16_t(270-span),uint16_t(270+span),tint);
    }
    // Around the face, only while a mood asks for it.
    const float leftX=cx-(eyeDX+eyeW/2)*k,rightX=cx+(eyeDX+eyeW/2)*k,eyeTop=oy+(eyeCY-eyeH/2)*k;
    switch(mood) {
        case DeskMood::Listening:{
            // Sound waves beside the eyes, stronger as the voice gets louder.
            const float gain=0.35f+0.65f*std::min(1.0f,level/1500.0f);
            for(int n=0;n<3;++n) {
                const float pulse=0.5f+0.5f*std::sin(t/190.0f-n*0.9f);
                const lv_opa_t opa=lv_opa_t(std::clamp(60+160*pulse*gain,0.0f,255.0f));
                arc(p,leftX-6*k,ey,(14+n*11)*k,4*k,140,220,tint,opa);arc(p,rightX+6*k,ey,(14+n*11)*k,4*k,320,40,tint,opa);
            }
            break;}
        case DeskMood::Thinking:{
            // Three dots climbing above the eye he is looking up with.
            const unsigned lit=unsigned(now/320)%4;const float dx=cx+eyeDX*k;
            for(unsigned n=0;n<3;++n) p.circle(dx+(n*15.0f-8)*k,eyeTop-(12+n*7.0f)*k,(3.5f+n)*k,amber,n<lit?LV_OPA_COVER:LV_OPA_30);
            break;}
        case DeskMood::Sleepy:{
            const float drift=float(now%2400)/2400.0f;
            text(p,rightX-6*k,eyeTop+(14-10*drift)*k,"z",&lv_font_montserrat_16,ink,lv_opa_t(230*(1-drift*0.7f)));
            text(p,rightX+10*k,eyeTop-(6+10*drift)*k,"Z",&lv_font_montserrat_20,ink,lv_opa_t(200*(1-drift*0.5f)));
            break;}
        case DeskMood::Delighted:{
            const float spots[4][2]={{-1.0f,-0.62f},{1.08f,-0.5f},{1.0f,0.58f},{-1.06f,0.64f}};
            for(unsigned n=0;n<4;++n) {
                const float r=(6+3*std::sin(t/160.0f+n*1.7f))*k;
                twinkle(p,cx+spots[n][0]*(eyeDX+eyeW/2+10)*k,ey+spots[n][1]*eyeH*k,r,sparkle);
            }
            break;}
        default:break;
    }
}
}
void Ui::drawCompanion(lv_event_t *e) {
    auto &ui=*static_cast<Ui*>(lv_event_get_user_data(e));
    const art::Painter p{lv_event_get_draw_ctx(e)};
    lv_area_t a;lv_obj_get_coords(lv_event_get_target(e),&a);
    const float k=float(lv_area_get_width(&a))/faceW;
    drawFace(p,a.x1,a.y1,k,ui.deskPose,ui.deskMoodShown,ui.deskBlinkShown,ui.deskColorShown,ui.deskTime,ui.deskLevel);
}
// The eyes and the mouth each repaint on their own; anything around the face,
// a change of colour or a new mood repaints the whole face.
void Ui::invalidateCompanion(const FacePose &was,const FacePose &now,bool whole) {
    if(whole) {lv_obj_invalidate(face);return;}
    lv_area_t a;lv_obj_get_coords(face,&a);
    const float k=float(lv_area_get_width(&a))/faceW,cx=a.x1+faceW*k/2;
    auto mark=[&](float x1,float y1,float x2,float y2) {
        const lv_area_t r={lv_coord_t(std::floor(x1)),lv_coord_t(std::floor(y1)),lv_coord_t(std::ceil(x2)),lv_coord_t(std::ceil(y2))};
        lv_obj_invalidate_area(face,&r);
    };
    if(was.eyesDiffer(now) || deskBlinkShown!=deskBlinkNext)
        mark(cx-(eyeDX+eyeW/2+18)*k,a.y1+(eyeCY-eyeH*0.62f-8)*k,cx+(eyeDX+eyeW/2+18)*k,a.y1+(eyeCY+eyeH*0.62f+30)*k);
    if(was.mouthDiffers(now)) mark(cx-(mouthW*0.8f+10)*k,a.y1+(mouthY-40)*k,cx+(mouthW*0.8f+10)*k,a.y1+(mouthY+46)*k);
}
void Ui::animateCompanion() {
    const DeskMood mood=deskMood(*m);
    const FacePose target=moodPose(mood,*m);
    FacePose next=deskPose;
    if(!deskShown) next=target;else stepPose(next,target);
    // A delighted Petey's eyes are already squeezed shut with joy.
    deskBlinkNext=int32_t(m->behavior.blinkUntil-m->now)>0 && mood!=DeskMood::Delighted;
    const unsigned tint=moodTint(mood);
    const bool whole=!deskShown || mood!=deskMoodShown || tint!=deskColorShown || moodMoves(mood);
    if(whole || next.eyesDiffer(deskPose) || next.mouthDiffers(deskPose) || deskBlinkNext!=deskBlinkShown) invalidateCompanion(deskPose,next,whole);
    deskEasing=next.eyesDiffer(target) || next.mouthDiffers(target);
    deskPose=next;deskMoodShown=mood;deskBlinkShown=deskBlinkNext;deskColorShown=tint;deskShown=true;
    deskTime=m->now;deskLevel=m->voice.rms;
}
void Ui::refreshCompanion() {
    if(!subtitle) return;
    char line[800];companionLine(*m,line,sizeof(line));set(subtitle,line);
    GlanceTile tiles[3];glance(*m,tiles);
    for(unsigned i=0;i<3;++i) {
        set(tileCaption[i],tiles[i].caption);set(tileValue[i],tiles[i].value);
        const unsigned tone=tiles[i].tone==Tone::Good?cyan:tiles[i].tone==Tone::Warn?amber:tiles[i].tone==Tone::Bad?red:deskLine;
        // Written only on change: every style write repaints.
        if(lv_obj_get_style_bg_color(tileBar[i],0).full!=color(tone).full) lv_obj_set_style_bg_color(tileBar[i],color(tone),0);
    }
}
// Petey's face at scale k: the whole face is the Talk button.
void Ui::companionFace(int x,int y,float k) {
    deskFace=true;deskShown=false;
    face=box(root,x,y,int(std::lround(faceW*k)),int(std::lround(faceH*k)),background,0);lv_obj_set_style_bg_opa(face,LV_OPA_TRANSP,0);
    lv_obj_add_flag(face,LV_OBJ_FLAG_CLICKABLE);bind(face,{ActionType::Talk});
    lv_obj_add_event_cb(face,drawCompanion,LV_EVENT_DRAW_MAIN,this);
}
void Ui::companion() {
    const bool wide=landscape();
    lv_obj_add_flag(content,LV_OBJ_FLAG_HIDDEN);
    companionFace(wide?8:12,wide?34:70,1);
    // What Petey says. Tapping it opens the whole conversation.
    subtitle=label(root,"",wide?20:24,wide?220:258,wide?226:232,&lv_font_montserrat_14,ink);
    lv_label_set_long_mode(subtitle,LV_LABEL_LONG_DOT);lv_obj_set_height(subtitle,36);
    lv_obj_add_flag(subtitle,LV_OBJ_FLAG_CLICKABLE);lv_obj_set_ext_click_area(subtitle,6);bind(subtitle,{ActionType::Navigate,int(Page::Voice)});
    auto *keys=button(root,LV_SYMBOL_KEYBOARD,wide?256:268,wide?220:256,40,40,{ActionType::TypeInput});
    flat(keys,deskPanel,12);lv_obj_set_style_border_width(keys,1,0);lv_obj_set_style_border_color(keys,color(deskLine),0);
    lv_obj_set_style_text_color(lv_obj_get_child(keys,0),color(cyan),0);
    if(wide) {
        clockText=label(root,m->clock,314,32,150,&lv_font_montserrat_48);
        dateText=label(root,m->date,316,86,150,&lv_font_montserrat_14,muted);
    } else {
        clockText=label(root,m->clock,16,36,120,&lv_font_montserrat_28);
        dateText=label(root,m->date,120,46,184,&lv_font_montserrat_12,muted);lv_obj_set_style_text_align(dateText,LV_TEXT_ALIGN_RIGHT,0);
    }
    for(unsigned i=0;i<3;++i) {
        const int x=wide?312:16+int(i)*100,y=wide?112+int(i)*52:308,w=wide?152:92,h=wide?46:108;
        auto *tile=button(root,"",x,y,w,h,{ActionType::Glance,int(i)});flat(tile,deskPanel,wide?12:14);
        lv_obj_set_style_border_width(tile,1,0);lv_obj_set_style_border_color(tile,color(deskLine),0);
        lv_obj_add_flag(lv_obj_get_child(tile,0),LV_OBJ_FLAG_HIDDEN);
        tileBar[i]=wide?box(tile,8,10,3,26,deskLine,2):box(tile,12,12,24,3,deskLine,2);
        tileCaption[i]=label(tile,"",wide?20:12,wide?6:22,wide?126:72,&lv_font_montserrat_12,muted);
        tileValue[i]=label(tile,"",wide?20:12,wide?22:58,wide?126:72,&lv_font_montserrat_16,ink);
        if(wide) {lv_label_set_long_mode(tileCaption[i],LV_LABEL_LONG_DOT);lv_obj_set_height(tileCaption[i],16);
                  lv_label_set_long_mode(tileValue[i],LV_LABEL_LONG_DOT);lv_obj_set_height(tileValue[i],20);}
        else {lv_label_set_long_mode(tileValue[i],LV_LABEL_LONG_DOT);lv_obj_set_height(tileValue[i],40);}
    }
}
}
