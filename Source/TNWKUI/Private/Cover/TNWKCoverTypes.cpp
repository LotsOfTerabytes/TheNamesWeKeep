#include "Cover/TNWKCoverTypes.h"

#include "Misc/DateTime.h"

bool FTNWKCoverStoryDate::IsValid() const
{
    if (Year < 1 || Month < 1 || Month > 12 || Day < 1)
    {
        return false;
    }
    return Day <= FDateTime::DaysInMonth(Year, Month);
}

const TCHAR* TNWKCover::ReasonName(ETNWKCoverReason Reason)
{
    switch (Reason)
    {
    case ETNWKCoverReason::ChapterCard:       return TEXT("ChapterCard");
    case ETNWKCoverReason::MissionStartFade:  return TEXT("MissionStartFade");
    case ETNWKCoverReason::MissionEndFade:    return TEXT("MissionEndFade");
    case ETNWKCoverReason::Sleep:             return TEXT("Sleep");
    case ETNWKCoverReason::TimePasses:        return TEXT("TimePasses");
    case ETNWKCoverReason::DatedCard:         return TEXT("DatedCard");
    case ETNWKCoverReason::CheckpointRestart: return TEXT("CheckpointRestart");
    case ETNWKCoverReason::Load:              return TEXT("Load");
    case ETNWKCoverReason::Notice:            return TEXT("Notice");
    default:                                  return TEXT("Unknown");
    }
}
