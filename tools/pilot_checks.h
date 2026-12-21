#pragma once
#include "core/FieldController.h"
#include <cassert>
#include <cstdio>
#include <vector>

namespace pilot_checks {
struct CameraProbe final:desktop::PilotActions {
    bool opened=false,armed=false,live=true,mast=false;
    int left=0,right=0,power=0,pan=0,tilt=0;
    std::vector<uint8_t> pixels;
    CameraProbe():pixels(320*240*2) {
        auto *f=std::fopen("build-host/pilot-camera.rgb565","rb");assert(f);
        assert(std::fread(pixels.data(),1,pixels.size(),f)==pixels.size());std::fclose(f);
    }
    void open(bool active) override {opened=active;armed=false;}
    void arm() override {armed=opened && live;}
    void stop() override {armed=mast=false;pan=tilt=0;}
    void armMast() override {mast=opened && live;}
    void aim(int x,int y) override {pan=mast?x:0;tilt=mast?y:0;}
    desktop::PilotView update(int l,int r,int p) override {
        left=l;right=r;power=p;
        desktop::PilotView view{pixels.data(),1,320,240,640,live,live && !armed,armed,armed?"Tracks armed":"Tracks disarmed"};
        view.mastReady=live;view.mastArmed=mast;
        return view;
    }
};
struct Finger {
    lv_indev_t *device=lv_indev_create();
    lv_point_t point{};
    bool down=false;
    Finger() {
        lv_indev_set_type(device,LV_INDEV_TYPE_POINTER);lv_indev_set_user_data(device,this);
        lv_indev_set_mode(device,LV_INDEV_MODE_EVENT);
        lv_indev_set_read_cb(device,[](lv_indev_t *indev,lv_indev_data_t *data){
            auto *self=static_cast<Finger*>(lv_indev_get_user_data(indev));
            data->point=self->point;data->state=self->down?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;
        });
    }
    void touch(int x,int y,bool pressed){point={x,y};down=pressed;lv_indev_read(device);}
    ~Finger(){lv_indev_delete(device);}
};
inline void protocol() {
    using namespace desktop;
    int left=0,right=0;
    mixStick(100,0,left,right);assert(left==100 && right==-100);
    mixStick(50,100,left,right);assert(left==100 && right==33);
    mixStick(0,0,left,right);assert(!left && !right);
    assert(mastDirection(19,0)==0 && mastDirection(20,0)==1);
    assert(mastDirection(11,1)==1 && mastDirection(10,1)==0);
    assert(mastDirection(-20,0)==-1 && mastDirection(-9,-1)==0);
    int target=0;
    assert(mastNudge(6.8f,-9,7,1,5,45,target) && target==70);
    assert(mastNudge(-1.4f,-1.5f,2,-1,2,20,target) && target==-15);
    assert(!mastNudge(0,1,2,1,5,45,target));
    FieldController d;TrackCommand cmd;
    d.open=true;d.client=27;d.touchAt=d.frameAt=1000;d.hasFrame=true;
    FieldReport field{true,false,false,8,0,2000,1000};
    d.observe(field,1000);assert(d.ready(1000) && !d.next(1000,cmd));
    d.arm(1000);assert(d.next(1010,cmd) && cmd.operation==1 && !cmd.left && !cmd.right);
    assert(!d.next(1020,cmd)); // C6 queued the request; only S3 confirms ownership.
    field.armed=true;field.owner=d.client;d.observe(field,1050);
    d.left=100;d.right=-48;
    assert(d.next(1050,cmd) && cmd.operation==2 && cmd.left==25 && cmd.right==-12 && cmd.sequence==2);
    d.stop();assert(d.next(1051,cmd) && cmd.operation==0 && !cmd.left && !cmd.right);
    assert(!d.next(1052,cmd));
    field.armed=false;field.owner=0;d.observe(field,1060);d.arm(1060);
    assert(d.next(1060,cmd));field.armed=true;field.owner=90;d.observe(field,1070);
    assert(!d.next(1070,cmd) && d.phase==DrivePhase::Idle);
    field.owner=0;field.armed=false;field.at=1500;d.touchAt=1500;d.observe(field,1500);
    d.arm(1500);assert(d.next(1500,cmd));
    field.armed=true;field.owner=d.client;d.observe(field,1520);
    assert(d.next(1600,cmd) && cmd.operation==0); // Camera expired while field data stayed fresh.
    assert(!d.next(1601,cmd));
    field.armed=false;field.lockout=true;field.at=d.frameAt=d.touchAt=2000;
    d.observe(field,2000);d.arm(2000);assert(!d.next(2000,cmd));
    field.lockout=false;d.observe(field,2000);d.arm(2000);assert(d.next(2000,cmd));
    field.armed=true;field.owner=d.client;d.observe(field,2000);d.left=100;
    d.open=false;assert(d.next(2010,cmd) && cmd.operation==0 && !cmd.left);
}
}
