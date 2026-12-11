// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).
// Port of world-state/src/project.js.

#include "WorldState/StoryProjection.h"

#include "WorldState/StoryContent.h"
#include "WorldState/StoryRules.h"

int32 FStoryConductAssessment::TrustFor(FName Person) const
{
	for (const TPair<FName, int32>& T : Trust)
	{
		if (T.Key == Person)
		{
			return T.Value;
		}
	}
	return 0;
}

void FStoryProjection::InvalidateCaches() const
{
	bFactsCached = false;
	bHarmsCached = false;
	bPaidCached = false;
	ScoreCache.Reset();
}

void FStoryProjector::Reset(const FStoryContent& Content, FStoryProjection& State)
{
	State = FStoryProjection();
	State.Date = Content.Calendar.StartDate;
	State.FreeRoam = EStoryFreeRoam::Mercy;
}

void FStoryProjector::Apply(const FStoryContent& Content, FStoryProjection& S, const FStoryEvent& E)
{
	S.LastSeq = E.Seq;
	auto KnownMission = [&Content, &S, &E](FName Id)
	{
		if (Content.FindMission(Id))
		{
			return true;
		}
		S.Warnings.Add(FString::Printf(TEXT("event %d: unknown mission '%s' ignored"), E.Seq, *Id.ToString()));
		return false;
	};

	switch (E.Type)
	{
	case EStoryEventType::GameStarted:
		S.Date = E.NewDate;
		break;
	case EStoryEventType::DateSet:
		S.Date = E.NewDate;
		break;
	case EStoryEventType::MissionStarted:
		if (!KnownMission(E.Mission))
		{
			break;
		}
		S.Active = E.Mission;
		S.Stage = NAME_None;
		S.Missions.Add(E.Mission, EStoryMissionStatus::Active);
		break;
	case EStoryEventType::StageReached:
		if (E.Mission != S.Active)
		{
			break;
		}
		S.Stage = E.Stage;
		if (E.bCheckpoint)
		{
			S.Checkpoint = FStoryCheckpoint{ E.Mission, E.Stage, E.Seq };
		}
		break;
	case EStoryEventType::ChoiceMade:
	case EStoryEventType::FlagFrozen:
		S.Flags.Add(E.Flag, E.Value);
		break;
	case EStoryEventType::LedgerEntry:
	{
		FStoryLedgerRow Row;
		Row.Entry = E.Ledger;
		Row.Source = E.Source;
		Row.Chapter = FStoryRules::ChapterForDate(Content, E.Date);
		Row.Seq = E.Seq;
		S.Ledger.Add(Row);
		break;
	}
	case EStoryEventType::FundEntry:
	{
		FStoryFundRow Row;
		Row.Entry = E.Fund;
		Row.Source = E.Source;
		Row.Seq = E.Seq;
		S.Fund.Add(Row);
		break;
	}
	case EStoryEventType::MissionCompleted:
	{
		if (!KnownMission(E.Mission))
		{
			break;
		}
		S.Missions.Add(E.Mission, EStoryMissionStatus::Complete);
		if (S.Active == E.Mission)
		{
			S.Active = NAME_None;
			S.Stage = NAME_None;
			S.Checkpoint.Reset();
		}
		S.FreeRoam = Content.FindMission(E.Mission)->FreeRoamAfter;
		break;
	}
	case EStoryEventType::ConductRecorded:
	{
		FStoryConductItem Item;
		Item.Record = E.Conduct;
		Item.Seq = E.Seq;
		Item.Date = E.Date;
		Item.Assess = FStoryRules::Assess(Content, E.Conduct);
		S.Conduct.Add(MoveTemp(Item));
		break;
	}
	case EStoryEventType::Acknowledged:
		for (const FName Id : E.Items)
		{
			S.Acks.Add(Id, E.Reaction);
		}
		break;
	case EStoryEventType::ZoneEntered:
		S.Zone = E.Zone;
		S.ZoneSeq.Add(E.Zone, E.Seq);
		break;
	case EStoryEventType::ArcExpired:
	{
		S.ArcsExpired.Add(E.Arc);
		if (const FStoryArcDef* Arc = Content.FindArc(E.Arc))
		{
			for (const FName Id : Arc->Missions)
			{
				if (!S.IsComplete(Id))
				{
					S.Missions.Add(Id, EStoryMissionStatus::Expired);
				}
			}
		}
		break;
	}
	case EStoryEventType::Unknown:
	default:
		S.Warnings.Add(FString::Printf(TEXT("event %d: unknown type '%s' ignored"), E.Seq, *E.TypeName()));
		break;
	}
	S.InvalidateCaches();
}

void FStoryProjector::Project(const FStoryContent& Content, const TArray<FStoryEvent>& Events, FStoryProjection& Out, int32 UpTo)
{
	Reset(Content, Out);
	for (const FStoryEvent& E : Events)
	{
		if (E.Seq > UpTo)
		{
			break;
		}
		Apply(Content, Out, E);
	}
}
