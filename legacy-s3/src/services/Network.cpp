#include "core/GladiatorProtocol.h"
#include "services/Network.h"
#include "services/Http.h"
#include "services/RadioPolicy.h"
#include "core/Telemetry.h"
#include "core/LabProtocol.h"
#include "core/EventPolicy.h"
#include "Config.h"
#include <WiFi.h>
#include <esp_wifi.h>
#include <algorithm>
#include <memory>
#include <time.h>
#include <Preferences.h>
#include <HTTPClient.h>
namespace petey {
bool Network::begin(bool event) {
    radio::privateNetworkAllowed=false;
    eventProfile=event;queue=xQueueCreate(1,sizeof(NetworkState));if(!queue) return false;
    NetworkState s;
    Preferences booth;if(booth.begin("petey-booth",true)){String saved=booth.getString("robot","");if(gladiatorAddress(saved.c_str()))snprintf(requestedGladiatorIp,sizeof(requestedGladiatorIp),"%s",saved.c_str());booth.end();}
    xQueueOverwrite(queue,&s);
    if(xTaskCreate(task,"petey-network",12288,this,1,nullptr)!=pdPASS) {vQueueDelete(queue);queue=nullptr;return false;}
    return true;
}
void Network::task(void *p) { static_cast<Network*>(p)->run(); }
void Network::telemetry(NetworkState &s) {
    if(eventProfile.load() || publicBadge.load() || !radio::privateNetworkAllowed.load()) return;
    Http http;if(!http.begin(PETEY_TELEMETRY_URL)) return;
    int status=http.request.GET(),size=http.request.getSize();
    if(status!=200 || size<=0 || size>6144) return;
    std::unique_ptr<char[]> body(new(std::nothrow) char[size+1]);if(!body || !http.read(reinterpret_cast<uint8_t*>(body.get()),size,2500)) return;
    body[size]=0;
    if(parseLab(body.get(),size,s.lab,millis())) {
        const time_t t=time(nullptr);if(t>=1704067200) parseNotifications(body.get(),size,s.notifications,millis(),uint64_t(t));
    } else parseTelemetry(body.get(),size,s.telemetry,millis());
}
bool Network::gladiatorHost(const char *ip) {
 if(!ip||(*ip&&!gladiatorAddress(ip)))return false;
 Preferences booth;if(!booth.begin("petey-booth",false))return false;
 const bool ok=booth.putString("robot",ip)==strlen(ip);booth.end();if(!ok)return false;
 portENTER_CRITICAL(&gladiatorMux);snprintf(requestedGladiatorIp,sizeof(requestedGladiatorIp),"%s",ip);portEXIT_CRITICAL(&gladiatorMux);return true;
}
void Network::gladiatorPoll(NetworkState &s) {
 // Event GET only: no private credentials, redirects, or motion APIs.
 WiFiClient client;HTTPClient request;request.useHTTP10(true);request.setConnectTimeout(350);request.setTimeout(350);
 request.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
 if(!request.begin(client,String("http://")+s.gladiatorIp+"/api/crowd"))return;
 int code=request.GET(),length=request.getSize();char body[1537];size_t used=0;uint32_t start=millis();
 if(code==200&&length>0&&length<=1536){auto *stream=request.getStreamPtr();
 while(used<size_t(length)&&millis()-start<400&&gladiatorWanted.load()){
 int n=stream->available();if(n>0){int read=stream->read(reinterpret_cast<uint8_t*>(body)+used,std::min<size_t>(n,length-used));if(read<=0)break;used+=read;}
 else{if(!stream->connected())break;vTaskDelay(pdMS_TO_TICKS(2));}}
 if(used==size_t(length))parseGladiator(body,used,s.gladiator,millis());}
 request.end();
}
void Network::run() {
    NetworkState s;
    WiFi.persistent(false);WiFi.setAutoReconnect(false);WiFi.setHostname("petey");
    uint32_t joined=0,lastPoll=0,lastSample=0,scanStarted=0,retry=2000,lastGladiator=0;
    bool timeStarted=false,wasConnected=false,lowLatency=false;reconnect=true;
    bool selectedEvent=eventProfile.load();EventJoinBackoff eventJoin;
    auto join=[&] {
        WiFi.mode(WIFI_STA);
        WiFi.setMinSecurity(WIFI_AUTH_WPA2_PSK);
        // Interactive video/range avoids beacon sleep delays; idle keeps modem sleep.
        lowLatency=selectedEvent&&gladiatorWanted.load();WiFi.setSleep(!lowLatency);
        WiFi.begin(selectedEvent?PETEY_EVENT_SSID:PETEY_DESK_SSID,
                   selectedEvent?PETEY_EVENT_PASSWORD:PETEY_DESK_PASSWORD);
    };
    for(;;) {
        uint32_t now=millis();
        char robotIp[16];portENTER_CRITICAL(&gladiatorMux);memcpy(robotIp,requestedGladiatorIp,sizeof(robotIp));portEXIT_CRITICAL(&gladiatorMux);
        if(strcmp(robotIp,s.gladiatorIp)){snprintf(s.gladiatorIp,sizeof(s.gladiatorIp),"%s",robotIp);s.gladiator={};lastGladiator=now-500;}
        if(!gladiatorWanted.load())s.gladiator.fresh=false;
        if(reconnect.exchange(false)) {
            radio::privateNetworkAllowed=false;selectedEvent=eventProfile.load();eventJoin.reset(now);
            if(s.scanning) {esp_wifi_scan_stop();WiFi.scanDelete();radio::release();s.scanning=false;}
            WiFi.disconnect(false,false);
            const char *ssid=selectedEvent?PETEY_EVENT_SSID:PETEY_DESK_SSID;
            const auto cached=s.telemetry;const auto lab=s.lab;const auto notifications=s.notifications;
            s={};snprintf(s.gladiatorIp,sizeof(s.gladiatorIp),"%s",robotIp);s.telemetry=cached;s.lab=lab;s.notifications=notifications;
            s.configured=strlen(ssid)>0 && (!selectedEvent || eventCredentialsValid(ssid,PETEY_EVENT_PASSWORD));
            if(s.configured) {join();strlcpy(s.message,"Joining Wi-Fi",sizeof(s.message));}
            else {WiFi.mode(WIFI_OFF);strlcpy(s.message,selectedEvent?"Set event SSID and WPA2/WPA3 password":"Wi-Fi profile not configured",sizeof(s.message));}
            joined=now;retry=2000;wasConnected=false;
        }
        if(radioChange.exchange(false)) {
            if(radioWanted) { reconnect=true; }
            else {
                radio::privateNetworkAllowed=false;
                if(s.scanning) { esp_wifi_scan_stop(); WiFi.scanDelete(); radio::release(); s.scanning=false; }
                WiFi.disconnect(true,false); WiFi.mode(WIFI_OFF);
                s.connected=false;s.configured=false;strlcpy(s.ip,"--",sizeof(s.ip));strlcpy(s.message,"Radio off for diagnosis",sizeof(s.message));
                xQueueOverwrite(queue,&s);
            }
        }
        if(!radioWanted) { xQueueOverwrite(queue,&s); vTaskDelay(pdMS_TO_TICKS(60)); continue; }
        s.connected=WiFi.status()==WL_CONNECTED;
        radio::privateNetworkAllowed=s.connected && !reconnect.load() &&
            privateServicesAllowed(publicBadge.load(),selectedEvent || eventProfile.load());
        if(s.connected) {
            const bool interactive=selectedEvent&&gladiatorWanted.load();
            if(interactive!=lowLatency){lowLatency=interactive;WiFi.setSleep(!lowLatency);}
            if(!wasConnected) {lastPoll=now-5000;retry=2000;eventJoin.reset(now);}
            if(now-lastSample>=500 || !wasConnected) {
                s.rssi=WiFi.RSSI();s.channel=WiFi.channel();
                strlcpy(s.ssid,WiFi.SSID().c_str(),sizeof(s.ssid));strlcpy(s.ip,WiFi.localIP().toString().c_str(),sizeof(s.ip));
                strlcpy(s.gateway,WiFi.gatewayIP().toString().c_str(),sizeof(s.gateway));strlcpy(s.dns,WiFi.dnsIP().toString().c_str(),sizeof(s.dns));
                strlcpy(s.mask,WiFi.subnetMask().toString().c_str(),sizeof(s.mask));lastSample=now;
            }
            strlcpy(s.message,"Connected",sizeof(s.message));
            if(selectedEvent&&gladiatorWanted.load()&&gladiatorAddress(s.gladiatorIp)&&now-lastGladiator>=100&&!s.scanning&&!radio::voiceBusy){gladiatorPoll(s);lastGladiator=millis();now=millis();}
            if(!timeStarted) {configTzTime(PETEY_TIMEZONE,PETEY_NTP_SERVER);timeStarted=true;}
            if(radio::privateNetworkAllowed.load() && strlen(PETEY_TELEMETRY_URL) && now-lastPoll>=5000 && !s.scanning && !radio::voiceBusy) {telemetry(s);lastPoll=millis();}
        } else {
            strlcpy(s.ip,"--",sizeof(s.ip)); // Retain observations; connectivity makes them stale.
            if(wasConnected) {joined=now;eventJoin.reset(now);}
            if(s.configured) {
                strlcpy(s.message,"Reconnecting - offline tools ready",sizeof(s.message));
                if(selectedEvent) {
                    if(eventJoin.resting) {
                        strlcpy(s.message,"Event Wi-Fi resting; offline tools ready",sizeof(s.message));
                        if(!s.scanning && eventJoin.retryDue(now)) {eventJoin.retry(now);join();}
                    } else if(!s.scanning && eventJoin.exhausted(now)) {
                        WiFi.disconnect(true,false);WiFi.mode(WIFI_OFF);eventJoin.rest(now);
                    }
                } else if(!s.scanning && now-joined>=15000+retry) {
                    WiFi.disconnect(false,false);
                    join();
                    joined=now;retry=std::min<uint32_t>(retry*2,60000);
                }
            }
        }
        wasConnected=s.connected;
        if(scanRequested.load() && !s.scanning && radio::acquire()) {
            scanRequested=false;WiFi.mode(WIFI_STA);s.scanValid=false;s.count=0;
            // Passive beacons, finite dwell; does not disconnect a joined station.
            int result=WiFi.scanNetworks(true,false,true,120);
            s.scanning=result==WIFI_SCAN_RUNNING;scanStarted=now;
            if(!s.scanning) {
                radio::release();strlcpy(s.message,"Wi-Fi scan could not start",sizeof(s.message));
                if(!s.configured || (selectedEvent && eventJoin.resting)) WiFi.mode(WIFI_OFF);
            }
        }
        if(s.scanning) {
            int count=WiFi.scanComplete();
            if(count>=0) {
                s.count=std::min(count,12);
                for(unsigned i=0;i<s.count;++i) {
                    strlcpy(s.aps[i].ssid,WiFi.SSID(i).c_str(),sizeof(s.aps[i].ssid));
                    for(char *c=s.aps[i].ssid;*c;++c) if(uint8_t(*c)<32) *c='?';
                    s.aps[i].rssi=WiFi.RSSI(i);s.aps[i].channel=WiFi.channel(i);s.aps[i].secure=WiFi.encryptionType(i)!=WIFI_AUTH_OPEN;
                }
                s.scanValid=true;s.scanAt=millis();WiFi.scanDelete();s.scanning=false;radio::release();
                if(!s.configured || (selectedEvent && eventJoin.resting)) WiFi.mode(WIFI_OFF);
            } else if(count==WIFI_SCAN_FAILED || now-scanStarted>15000) {
                esp_wifi_scan_stop();WiFi.scanDelete();s.scanning=false;radio::release();strlcpy(s.message,"Wi-Fi scan failed",sizeof(s.message));
                if(!s.configured || (selectedEvent && eventJoin.resting)) WiFi.mode(WIFI_OFF);
            }
        }
        if(checkRequested.exchange(false)) {
            if(!s.connected) strlcpy(s.probe,"Connect Wi-Fi to run checks",sizeof(s.probe));
            else {
                s.probeRunning=true;xQueueOverwrite(queue,&s);
                IPAddress answer;const bool dns=WiFi.hostByName(PETEY_NTP_SERVER,answer)==1;
                WiFiClient client;const bool tcp=client.connect(WiFi.gatewayIP(),80,1200);client.stop();
                snprintf(s.probe,sizeof(s.probe),"DNS %s\nGateway TCP :80 %s",dns?"resolved":"failed",tcp?"open":"closed / no reply");
                s.probeRunning=false;
            }
        }
        // A short pass while a Gladiator page is open keeps the 100 ms crowd poll on time.
        xQueueOverwrite(queue,&s);vTaskDelay(pdMS_TO_TICKS(selectedEvent&&gladiatorWanted.load()?15:60));
    }
}
}
