#pragma once
#include "core/Experience.h"
#include "core/Companion.h"
namespace petey {
enum class InputSource : uint8_t { Touch, Text, LocalSpeech, NetworkSpeech, Recording, Local AI };
struct InteractionInput {
    InputSource source=InputSource::Text;
    const char *text=nullptr;
    Action action{ActionType::Pet};
    uint32_t replyTo=0;
    // Speech generations are checked at the mailbox boundary before submission.
    static InteractionInput touch(Action a) {return {InputSource::Touch,nullptr,a};}
    static InteractionInput words(const char *text,InputSource source=InputSource::Text) {return {source,text,{ActionType::Pet}};}
    static InteractionInput reply(uint32_t requestId,const char *text) {return {InputSource::Local AI,text,{ActionType::Pet},requestId};}
};
struct InteractionOutcome {
    Route route=Route::LocalSkill;
    bool effect=false,changed=false;
    Action action{ActionType::Pet};
};
// Ordinary desk controls can coexist with a text request. Conversation/privacy
// transitions retain their existing cancellation semantics in App.
inline bool keepsLocalAiWaiting(const Model &m,const InteractionInput &input) {
    if(input.source!=InputSource::Touch || m.settings.mode!=Mode::Desk || m.interaction.externalVoice ||
       m.interaction.state!=Interaction::AskingLocalAi) return false;
    switch(input.action.type) {
        case ActionType::Navigate:return input.action.value!=int(Page::Play);
        case ActionType::Glance:case ActionType::TaskToggle:case ActionType::TasksClear:
        case ActionType::TimerSelect:case ActionType::TimerStart:case ActionType::TimerToggle:
        case ActionType::TimerCancel:case ActionType::TimerAdd:case ActionType::StopwatchToggle:
        case ActionType::StopwatchReset:case ActionType::Dismiss:case ActionType::ProjectNext:
        case ActionType::Brightness:case ActionType::Volume:case ActionType::AutoDim:
        case ActionType::DeskOrientation:return true;
        default:return false;
    }
}
inline bool privateAction(ActionType type) {
    switch(type) {
        case ActionType::Talk:case ActionType::TimerStart:case ActionType::TimerToggle:case ActionType::TimerCancel:
        case ActionType::TimerAdd:case ActionType::TimerSelect:case ActionType::StopwatchReset:
        case ActionType::StopwatchToggle:case ActionType::NetworkCheck:case ActionType::ReadNotifications:
        case ActionType::DeskOrientation:case ActionType::Glance:case ActionType::TaskToggle:
        case ActionType::TasksClear:case ActionType::TaskAdd:return true;
        default:return false;
    }
}
// The one synchronous decision point. No filesystem, audio driver, HTTP or waits.
// A service effect is returned to App; all local model mutations happen here.
inline InteractionOutcome routeInput(Model &m,const InteractionInput &input,bool localAiAvailable) {
    InteractionOutcome out;m.lastInput=m.now;
    if(input.source==InputSource::Local AI) {
        out.route=Route::Suppressed;
        if(input.replyTo && input.replyTo==m.interaction.generation && m.settings.mode==Mode::Desk && m.interaction.state==Interaction::AskingLocalAi &&
           input.text && input.text[0] && strlen(input.text)<sizeof(m.interaction.answer)) {localAnswer(m,input.text);out.route=Route::Local AI;}
        return out; // Replies are content, never commands.
    }
    if(input.source==InputSource::Recording) {
        if(m.settings.mode==Mode::Badge) {out.route=Route::Suppressed;return out;}
        if(m.page==Page::Play) {localAnswer(m,"Try choose one, choose two, choose three, or use the buttons.");return out;}
        out.route=localAiAvailable?Route::Local AI:Route::Unavailable;return out;
    }
    if(input.source==InputSource::Touch) {
        auto a=input.action;out.route=Route::Reflex;
        if(m.settings.mode==Mode::Badge && privateAction(a.type)) {out.route=Route::Suppressed;return out;}
        switch(a.type) {
            case ActionType::Navigate:
                if(a.value<0 || a.value>int(lastPage) || (m.settings.mode==Mode::Badge && deskOnly(Page(a.value)))) {out.route=Route::Suppressed;break;}
                m.page=Page(a.value);break;
            case ActionType::TimerSelect:if(a.value>=0 && a.value<4) {m.timers.selected=a.value;if(!m.timers.names[a.value][0]) snprintf(m.timers.names[a.value],17,"timer%d",a.value+1);}break;
            case ActionType::TimerStart:
                if(a.value<=0 || !m.timers.start("",a.value,m.now)) localAnswer(m,"Cancel this timer before replacing it.");break;
            case ActionType::TimerToggle:m.timers.current().toggle(m.now);m.timers.alerts&=~(1u<<m.timers.selected);break;
            case ActionType::TimerCancel:m.timers.cancel(m.now);break;
            case ActionType::TimerAdd:if(a.value<=0 || !m.timers.add(a.value,m.now)) localAnswer(m,"Start a timer first. Maximum 24 hours.");break;
            case ActionType::Dismiss:m.timers.alerts=0;m.notice[0]=0;break;
            // While a timer is ringing, tapping Petey's face stops it rather
            // than starting a voice request.
            case ActionType::Talk:
                if(m.timers.alerts) {m.timers.alerts=0;m.notice[0]=0;break;}
                out.effect=true;out.action=a;break;
            case ActionType::StopwatchToggle:if(m.stopwatch.running) m.stopwatch.pause(m.now);else m.stopwatch.start(m.now);break;
            case ActionType::StopwatchReset:m.stopwatch.reset(m.now);break;
            case ActionType::ProjectNext:m.selectedProject=(m.selectedProject+projectCount+(a.value<0?-1:1))%projectCount;break;
            case ActionType::Pet:
                if(m.settings.mode==Mode::Badge) {
                    auto &b=m.behavior;
                    const bool choice=a.value>=1 && a.value<=3;
                    b.badgeMood=choice?uint8_t(a.value-1):uint8_t((b.badgeMood+1)%3);
                    b.expression=b.badgeMood==0?Expression::Playful:b.badgeMood==1?Expression::Happy:Expression::Curious;
                    const char *caption=b.badgeMood==0?"BOO! YOU FOUND ME.":b.badgeMood==1?"SWEET! HAPPY HALLOWEEN.":"HI, I'M PETEY.";
                    if(config::halloweenBadge) {
                        // Each Meet Petey choice has its own burst; the face itself is a lucky dip.
                        if(choice) badgeBurst(m,a.value==1?BurstKind::Ghosts:a.value==2?BurstKind::Candy:BurstKind::Sparkle,true);
                        else {badgeTap(m);caption=burstCaption(b);}
                    }
                    snprintf(b.caption,sizeof(b.caption),"%s",caption);
                    b.lastEvent=m.now;b.until=m.now+(config::halloweenBadge?burstPlan(BurstKind(b.burstKind)).duration+500:6000);
                } else {react(m,BehaviorEvent::Touch);if(a.value!=4) localAnswer(m,"Portable Display. PD. Petey. I have range.");}
                break;
            case ActionType::UtilityQuick:
                if(a.value==3) {playStart(m,PlayGame::Menu);break;}
                if(m.settings.mode==Mode::Badge) {out.route=Route::Suppressed;break;}
                if(a.value>=0 && a.value<=2) return routeInput(m,InteractionInput::words(a.value==0?"remind five minutes to take a break":a.value==1?"run shortcut 1":"run shortcut 2"),false);
                break;
            case ActionType::PlayStart:if(a.value>=0 && a.value<=3) playStart(m,PlayGame(a.value));break;
            case ActionType::PatchStart:if(m.settings.mode==Mode::Badge) patchStart(m);break;
            case ActionType::PatchHit:if(m.settings.mode==Mode::Badge) patchHit(m,a.value);break;
            case ActionType::CarvePart:if(m.settings.mode==Mode::Badge) carve(m,a.value);break;
            case ActionType::CrystalAsk:if(m.settings.mode==Mode::Badge) askCrystal(m);break;
            case ActionType::PlayChoice:out.changed=playChoice(m,a.value);break;
            case ActionType::PlayNext:playNext(m);out.changed=true;break;
            case ActionType::PlayReplay:playReplay(m);break;
            case ActionType::PlayLevel:if(a.value>=1 && a.value<=3) {m.play.progress.level=a.value;++m.play.revision;out.changed=true;}break;
            case ActionType::ReadNotifications:for(auto &n:m.notifications.items) if(m.notifications.visible(n,false,m.now,m.unixTime)) n.read=true;break;
            case ActionType::Glance:
                if(a.value<0 || a.value>2) {out.route=Route::Suppressed;break;}
                {GlanceTile tiles[3];glance(m,tiles);m.page=tiles[a.value].page;}break;
            case ActionType::TaskToggle:{
                if(a.value<0 || a.value>=int(taskSlots) || !m.utilities.notes[a.value].used) {out.route=Route::Suppressed;break;}
                auto &task=m.utilities.notes[a.value];
                if(task.done) task.done=false;else finishTask(m,unsigned(a.value));
                out.changed=true;break;}
            case ActionType::TasksClear:for(auto &n:m.utilities.notes) if(n.used && n.done) n={};out.changed=true;break;
            default:out.effect=true;out.action=a;break;
        }
        return out;
    }
    char normalized[192];
    if(input.text && normalize(input.text,normalized) && playText(m,normalized)) {
        localAnswer(m,m.play.prompt);out.changed=true;return out;
    }
    // Play is a deliberately closed local conversation. Children never fall
    // through to personal Local AI memory or arbitrary network answers.
    if(m.page==Page::Play) {
        if(normalize(input.text,normalized) && AssistantCommand::parse(normalized).kind==AssistantCommand::Home) {m.page=Page::Home;localAnswer(m,"Back home.");return out;}
        localAnswer(m,"Choose an activity, say choose one, two or three, next, replay, or stop play.");return out;
    }
    const auto routed=routeText(m,input.text,localAiAvailable);out.route=routed.route;
    if(routed.handled) {out.changed=routed.route==Route::LocalSkill;return out;}
    using namespace AssistantCommand;const auto c=routed.command;
    m.interaction.state=Interaction::Reply;m.interaction.answer[0]=0;
    switch(c.kind) {
        case AssistantCommand::SetTimer:
            localAnswer(m,m.timers.start(c.name,c.seconds,m.now)?"Timer started":"Timer name active or all four slots are full.");m.page=Page::Timers;break;
        case PauseTimer:case ResumeTimer:case CancelTimer:case AddTimer:case Timer:
            if(!m.timers.choose(c.name)) {localAnswer(m,"Timer name not found");break;}
            if(c.kind==PauseTimer) m.timers.current().pause(m.now);
            if(c.kind==ResumeTimer) m.timers.current().resume(m.now);
            if(c.kind==CancelTimer) m.timers.cancel(m.now);
            if(c.kind==AddTimer && !m.timers.add(c.seconds,m.now)) localAnswer(m,"Start a timer first. Maximum 24 hours.");
            m.page=Page::Timers;break;
        case NextTimer:m.timers.next();m.page=Page::Timers;break;
        case StopwatchStart:m.stopwatch.start(m.now);m.page=Page::Timers;break;
        case StopwatchPause:m.stopwatch.pause(m.now);m.page=Page::Timers;break;
        case StopwatchReset:m.stopwatch.reset(m.now);m.page=Page::Timers;break;
        case StopwatchShow:m.page=Page::Timers;break;
        case Home:case Time:case Date:m.page=Page::Home;break;
        case Ip:case Status:case Lab:case Robot:m.page=Page::System;break;
        case Booth:out.effect=true;out.action={ActionType::ModeBadge};break;
        case Website:m.page=Page::Website;break;
        case Exhibit:m.page=Page::Projects;break;
        case Dismiss:m.timers.alerts=0;m.notice[0]=0;break;
        case WakeOn:case WakeOff:localAnswer(m,"Use Talk to start a voice interaction.");break;
        case Help:localAnswer(m,"Try: set tea timer for five minutes, play numbers, or note buy solder.");break;
        case Unknown:break;
    }
    return out;
}
}
