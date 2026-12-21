#pragma once
#include "AssistantCommand.h"
namespace desktop {
inline bool isLocal(AssistantCommand::Kind kind) {
    using namespace AssistantCommand;
    switch(kind) {
    case Help:case Home:case Ip:case Status:case Lab:case Time:case Date:case OpenAircraft:case Weather:case Forecast:
    case Temperature:case Humidity:case SoilMoisture:case OpenCameras:
    case Timer:case TimerDuration:case SetTimer:case PauseTimer:case ResumeTimer:case CancelTimer:
    case Dismiss:case AddTimer:case SubtractTimer:case ChangeTimer:case ListTimers:case NextTimer:
    case StopwatchShow:case StopwatchStart:case StopwatchPause:case StopwatchReset:return true;
    case SetAlarm:case ChangeAlarm:case SnoozeAlarm:case AlarmStatus:case CancelAlarm:case DismissAlarm:case AlarmTimePrompt:return true;
    case RadioOpen:case RadioPlay:case RadioStop:case RadioTune:case AssistantCommand::RadioStatus:
    case RadioNext:case RadioPrevious:case RadioSave:case RadioRemove:case RadioFavorite:
    case AssistantCommand::RadioSchedule:case RadioCancel:return true;
    default:return false;
    }
}
}
