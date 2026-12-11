// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).

#include "WorldState/StoryJournal.h"

namespace StoryJournalPrivate
{
	static const TCHAR* GEventNames[] = {
		TEXT("GameStarted"),
		TEXT("MissionStarted"),
		TEXT("StageReached"),
		TEXT("ChoiceMade"),
		TEXT("FlagFrozen"),
		TEXT("LedgerEntry"),
		TEXT("FundEntry"),
		TEXT("MissionCompleted"),
		TEXT("ConductRecorded"),
		TEXT("Acknowledged"),
		TEXT("DateSet"),
		TEXT("ZoneEntered"),
		TEXT("ArcExpired")
	};
	static_assert(UE_ARRAY_COUNT(GEventNames) == static_cast<int32>(EStoryEventType::Unknown), "event names out of step");
}

const TCHAR* FStoryEvent::TypeToName(EStoryEventType InType)
{
	const int32 Index = static_cast<int32>(InType);
	return Index < static_cast<int32>(EStoryEventType::Unknown) ? StoryJournalPrivate::GEventNames[Index] : TEXT("Unknown");
}

EStoryEventType FStoryEvent::NameToType(const FString& Name)
{
	for (int32 I = 0; I < static_cast<int32>(EStoryEventType::Unknown); ++I)
	{
		if (Name.Equals(StoryJournalPrivate::GEventNames[I], ESearchCase::CaseSensitive))
		{
			return static_cast<EStoryEventType>(I);
		}
	}
	return EStoryEventType::Unknown;
}

int32 FStoryEvent::CurrentVersion(EStoryEventType InType)
{
	// Every event type is at version 1 in content 0.1.2. Bump one here, with an upcaster in the save
	// loader (US-NAR-03), when its data layout changes.
	return InType == EStoryEventType::Unknown ? 0 : 1;
}

FString FStoryEvent::TypeName() const
{
	return Type == EStoryEventType::Unknown ? UnknownTypeName : FString(TypeToName(Type));
}
