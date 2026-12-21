#include "ui/Arcade.h"
#include "ui/ArcadePaint.h"
#include "ui/Theme.h"

namespace desktop {
namespace {
using namespace theme;
lv_draw_buf_t *buffer(int w,int h,bool alpha=true){
    auto *b=lv_draw_buf_create(w,h,alpha?LV_COLOR_FORMAT_ARGB8888:LV_COLOR_FORMAT_RGB565,0);
    if(b)std::memset(b->data,0,b->data_size);
    return b;
}
lv_obj_t *picture(lv_obj_t *parent,lv_draw_buf_t *b,int x,int y){
    if(!b)return nullptr;
    auto *o=lv_image_create(parent);lv_image_set_src(o,b);lv_obj_set_pos(o,x,y);lv_obj_remove_flag(o,LV_OBJ_FLAG_CLICKABLE);return o;
}
void rock(art::Paint p,int type){
    const uint32_t hot=type==2?toxic:amber,stone=type==1?0x5C697D:type==2?0x357E49:0x754331;
    p.poly({{19,52},{27,0},{33,20},{40,6},{47,58}},type==2?0x245347:0x653020,130);
    p.poly({{23,50},{29,13},{34,31},{39,21},{44,54}},hot,170);
    p.ellipse(32,68,30,29,0x131222);p.ellipse(32,67,28,28,stone);
    p.ellipse(29,62,24,23,type==1?0x8991A3:type==2?0x78B35B:0xA56A45);
    p.ellipse(33,68,21,23,stone);
    const int craters[5][3]={{19,53,6},{41,62,8},{25,80,7},{44,82,4},{29,63,4}};
    for(auto &c:craters){p.ellipse(c[0],c[1],c[2],c[2],0x241D26);p.ellipse(c[0]+1,c[1]+1,c[2]-1,c[2]-1,type==1?0x4D596B:0x56382D);p.line(c[0]-2,c[1]+c[2],c[0]+3,c[1]+c[2],0xBB8861);}
    p.line(33,44,30,56,hot);p.line(30,56,35,65,hot);p.line(35,65,30,73,hot);p.line(35,65,44,69,hot);
    if(type==1){p.line(12,51,19,45,0xD6E5EA,2);p.line(48,49,55,60,0xD6E5EA,2);p.line(9,75,16,88,0xD6E5EA,2);}
    if(type==2){p.ellipse(32,67,8,10,toxic);p.line(27,67,37,67,foreground,3);p.line(32,62,32,72,foreground,3);}
}
void mutant(art::Paint p,int type){
    const uint32_t colors[]={amber,neon,ice,toxic,0xB68CFF,0xFF7755,0x71D7AA,0xF58BD9};
    uint32_t c=colors[type];p.ellipse(36,60,26,5,0x02050A,180);
    p.ellipse(36,35,31,30,c,25);
    if(type==0){ // Scrap robot
        p.bevel(13,17,46,39,0x637989);p.rect(8,26,5,19,c);p.rect(59,26,5,19,c);p.line(36,17,36,7,c,2);p.ellipse(36,6,4,4,c);
        p.rect(19,27,34,11,0x0C1D2D);p.rect(22,30,9,4,ice);p.rect(41,30,9,4,ice);for(int i=0;i<5;++i)p.rect(22+i*6,45,3,5,c);
    }else if(type==1){ // Cyclops
        p.poly({{17,25},{9,10},{25,19},{47,19},{63,9},{55,30}},0x9E357A);
        p.ellipse(36,39,24,24,0x81265E);p.ellipse(34,34,22,21,c);p.ellipse(36,32,15,11,foreground);p.ellipse(36,32,7,9,0x392C62);p.ellipse(37,31,3,6,0x080F1A);p.line(27,49,45,49,0x4D143B,3);p.rect(30,48,4,5,foreground);
    }else if(type==2){ // Tentacle alien
        for(int i=0;i<5;++i){float x=16+i*10.f;p.line(36,42,x,61,c,5);p.ellipse(x,61,5,3,0x6F9FC3);}
        p.ellipse(36,29,22,21,0x236C8A);p.ellipse(34,25,19,18,c);p.ellipse(28,27,5,7,0x101A36);p.ellipse(44,27,5,7,0x101A36);p.ellipse(27,25,2,3,foreground);p.ellipse(43,25,2,3,foreground);
    }else if(type==3){ // Slime
        p.poly({{8,55},{15,30},{23,36},{32,12},{40,28},{52,20},{64,57}},0x3F7B32);p.ellipse(36,43,27,19,c);p.ellipse(24,30,8,10,c);p.ellipse(40,25,10,13,c);p.ellipse(27,39,5,7,0x16342C);p.ellipse(45,38,4,6,0x16342C);p.line(30,53,43,50,0x16342C,2);p.ellipse(21,27,3,4,0xD6FFAF);
    }else if(type==4){ // Skull
        p.ellipse(36,30,24,23,c);p.rect(22,39,28,18,c);p.ellipse(26,30,8,9,0x1A1535);p.ellipse(46,30,8,9,0x1A1535);p.poly({{36,36},{31,44},{41,44}},0x1A1535);for(int i=0;i<5;++i)p.rect(24+i*5,48,2,10,0x443669);
    }else if(type==5){ // Beetle
        for(int i=0;i<3;++i){p.line(20,29+i*9,8,23+i*15,c,2);p.line(52,29+i*9,64,23+i*15,c,2);}
        p.ellipse(36,40,19,24,0x8B3D38);p.ellipse(33,37,16,21,c);p.line(36,19,36,61,0x542A36,2);for(int i=0;i<3;++i){p.ellipse(27,30+i*10,3,3,0x542A36);p.ellipse(44,30+i*10,3,3,0x542A36);}p.ellipse(36,16,11,9,0x303745);p.ellipse(31,14,3,3,ice);p.ellipse(41,14,3,3,ice);
    }else if(type==6){ // Mushroom
        p.poly({{28,32},{44,32},{48,61},{23,61}},0xBACFA9);p.ellipse(36,29,29,22,0x2A7367);p.ellipse(34,26,27,20,c);p.rect(7,33,58,4,0x26756A);p.ellipse(22,20,5,5,foreground);p.ellipse(43,16,6,5,foreground);p.ellipse(53,27,4,3,foreground);p.rect(30,45,3,5,0x1B3542);p.rect(40,45,3,5,0x1B3542);
    }else{ // Radioactive bunny
        p.ellipse(24,16,7,16,c);p.ellipse(48,16,7,16,c);p.ellipse(24,14,3,12,0x8D4C87);p.ellipse(48,14,3,12,0x8D4C87);p.ellipse(36,42,25,22,c);p.ellipse(25,38,5,7,0x25223B);p.ellipse(47,38,5,7,0x25223B);p.ellipse(36,48,4,3,neon);p.rect(31,52,4,6,foreground);p.rect(37,52,4,6,foreground);
    }
}
}
void Arcade::buildArt(){
    for(int i=0;i<3;++i)if((art_[i]=buffer(64,100)))rock({art_[i]},i);
    for(int i=0;i<games::MeteorGame::maxMeteors;++i)if(art_[0]){
        auto *m=meteors_[i];lv_obj_set_style_bg_opa(m,LV_OPA_TRANSP,0);lv_obj_set_style_border_opa(m,LV_OPA_TRANSP,0);
        lv_obj_add_flag(cores_[i],LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(lv_obj_get_child(m,0),LV_OBJ_FLAG_HIDDEN);
        meteorArt_[i]=picture(m,art_[0],-4,-40);lv_image_set_pivot(meteorArt_[i],0,0);overhang(m,55);
    }
    if((art_[3]=buffer(82,82))){art::Paint p{art_[3]};
        for(int y=0;y<82;++y)p.rect(1,y,80,1,y<41?0xFFFFFF:0x000000,uint8_t(y<41?24-y/2:(y-41)/2));
        p.line(9,2,72,2,0xFFFFFF,1,100);p.line(2,9,2,72,0xFFFFFF,1,75);p.line(9,79,72,79,0x000000,1,90);
        for(int x:{8,73})for(int y:{8,73}){p.ellipse(x,y,2,2,0x171F32,130);p.line(x-1,y-1,x+1,y-1,0xFFFFFF,1,110);}
        for(int i=0;i<9;++i)p.line(7+i*7,64+(i%5),16+i*7,62+(i%5),0xFFFFFF,1,28);
        for(auto &row:tiles_)for(auto *tile:row){auto *img=picture(tile,art_[3],0,0);lv_obj_move_to_index(img,0);}
        for(auto *tile:slideTiles_){auto *img=picture(tile,art_[3],0,0);lv_obj_move_to_index(img,0);}
    }
    for(int i=0;i<8;++i)if((art_[4+i]=buffer(72,72)))mutant({art_[4+i]},i);
    if((art_[12]=buffer(72,72))){art::Paint p{art_[12]};p.rect(0,0,72,72,0x121C30);for(int y=0;y<72;y+=6)p.line(0,y,72,y,0x1E3048);
        for(int i=0;i<12;++i){float y=i*6.f,a=36+std::sin(i*.7f)*18,b=72-a;p.ellipse(a,y,2,2,neon);p.ellipse(b,y,2,2,ice);p.line(a,y,b,y,0x4C4465);}
        for(auto *back:cardBack_){auto *img=picture(back,art_[12],0,0);lv_obj_move_to_index(img,0);}
    }
    for(int i=0;i<16;++i)if(art_[4]){mutantArt_[i]=picture(cards_[i],art_[4],10,10);lv_obj_center(mutantArt_[i]);lv_obj_add_flag(mutantArt_[i],LV_OBJ_FLAG_HIDDEN);}
    // One baked, full-resolution backdrop for the two-player arena.
    if((art_[13]=buffer(800,418,false))){art::Paint p{art_[13]};
        for(int y=0;y<418;++y){p.rect(0,y,400,1,0x19131B+uint32_t((418-y)/32)*0x020100);p.rect(400,y,400,1,0x0D1723+uint32_t((418-y)/32)*0x000102);}
        for(int side=0;side<2;++side){int x=side*404;for(int i=0;i<8;++i)p.line(x+12,i*58,x+380,i*58-70,side?0x173648:0x422B24,2);
            p.rect(x+12,12,372,3,side?ice:amber);p.rect(x+12,405,372,3,side?ice:amber);
            for(int yy:{24,392})for(int xx:{24,372}){p.ellipse(x+xx,yy,4,4,0x5E6571);p.line(x+xx-2,yy,x+xx+2,yy,0x0B101B);}}
        auto *img=picture(stages_[3],art_[13],0,0);lv_obj_move_to_index(img,0);
        for(int side=0;side<2;++side){lv_obj_set_style_bg_opa(halves_[side],LV_OPA_TRANSP,0);lv_obj_set_style_bg_opa(halves_[side],LV_OPA_30,LV_STATE_PRESSED);}
    }
    for(int side=0;side<2;++side)for(int i=0;i<5;++i){auto *pip=duelPips_[side][i]=box(halves_[side],81+i*48,86,36,12,0x24303B,3);outline(pip,side?ice:amber);}
    lv_obj_set_style_bg_grad_color(signal_,lv_color_hex(0x122C28),0);lv_obj_set_style_bg_grad_dir(signal_,LV_GRAD_DIR_VER,0);
    lv_obj_set_style_shadow_width(signal_,22,0);lv_obj_set_style_shadow_color(signal_,lv_color_hex(ice),0);lv_obj_set_style_shadow_opa(signal_,LV_OPA_20,0);
    // The shiny lens adds depth without covering the readable signal text.
    auto *shine=box(signal_,24,13,100,12,0xFFFFFF,6);lv_obj_set_style_bg_opa(shine,LV_OPA_20,0);
    for(auto *b:art_)if(b)lv_draw_buf_flush_cache(b,nullptr);
}
}
