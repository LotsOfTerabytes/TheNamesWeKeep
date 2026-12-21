// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-02).

#include "WorldState/StoryJournalState.h"

#include "WorldState/StoryCampaign.h"
#include "WorldState/StoryContentLoader.h"
#include "WorldState/StoryRules.h"

namespace StoryJournalStatePrivate
{
	static int32 RequiredIndex(const FStoryContent& C, FName Mission)
	{
		int32 Index = 0;
		for (const FStoryMissionDef& M : C.Missions)
		{
			if (!M.bRequired)
			{
				continue;
			}
			if (M.Id == Mission)
			{
				return Index;
			}
			++Index;
		}
		return INDEX_NONE;
	}

	static bool SameValue(const FStoryCoreValue& A, const FStoryCoreValue& B)
	{
		if (A.IsList() && B.IsList())
		{
			return A.List == B.List; // by content here: listeners care about the value, not identity
		}
		return A.StrictEquals(B);
	}
}

FStoryJournalState::FStoryJournalState(TSharedRef<const FStoryContent> InContent)
	: Content(InContent)
	, WorldPtr(MakeUnique<FStoryWorld>(FStoryWorld::NewGame(InContent)))
{
	for (const FStoryMissionDef& M : InContent->Missions)
	{
		if (M.bRequired)
		{
			RequiredIndex.Add(M.Id, RequiredOrder.Add(M.Id));
		}
	}
}

void FStoryJournalState::GetPlayedAcknowledgements(TArray<FStoryAcknowledgement>& Out) const
{
	Out.Reset();
	for (const FStoryEvent& E : WorldPtr->Journal())
	{
		if (E.Type == EStoryEventType::Acknowledged)
		{
			FStoryAcknowledgement& A = Out.AddDefaulted_GetRef();
			A.ReactionId = E.Reaction;
			A.Items = E.Items;
			A.Ordinal = E.Seq;
			A.Date = E.Date;
		}
	}
}

bool FStoryJournalState::IsAcknowledged(FName ConductId) const
{
	const FStoryProjection& S = WorldPtr->State();
	const FStoryConductItem* Item = S.Conduct.FindByPredicate([ConductId](const FStoryConductItem& I) { return I.Record.Id == ConductId; });
	return Item && FStoryRules::Acknowledged(*Content, S, *Item);
}

int32 FStoryJournalState::BeatOrdinal(FName MissionId, EStoryBeatPhase Phase) const
{
	if (Phase == EStoryBeatPhase::NewGame)
	{
		return -1;
	}
	const int32* Index = RequiredIndex.Find(MissionId);
	return Index ? 2 * *Index + (Phase == EStoryBeatPhase::After ? 1 : 0) : INDEX_NONE;
}

int32 FStoryJournalState::BeatPositionOrdinal(FName Position) const
{
	FString Text = Position.ToString();
	if (Text.Equals(TEXT("END"), ESearchCase::CaseSensitive))
	{
		return EndOrdinal();
	}
	const bool bAfter = Text.EndsWith(TEXT("+"));
	if (bAfter)
	{
		Text.LeftChopInline(1);
	}
	return BeatOrdinal(FName(*Text), bAfter ? EStoryBeatPhase::After : EStoryBeatPhase::Running);
}

bool FStoryJournalState::BeatAtOrdinal(int32 Ordinal, FStoryBeat& Out) const
{
	if (Ordinal == -1)
	{
		Out = FStoryBeat();
		return true;
	}
	if (Ordinal < 0 || Ordinal >= EndOrdinal())
	{
		return false;
	}
	Out.Mission = RequiredOrder[Ordinal / 2];
	Out.Phase = (Ordinal % 2) == 1 ? EStoryBeatPhase::After : EStoryBeatPhase::Running;
	Out.Ordinal = Ordinal;
	return true;
}

FName FStoryJournalState::BeatPositionName(int32 Ordinal) const
{
	if (Ordinal == EndOrdinal())
	{
		return FName(TEXT("END"));
	}
	if (Ordinal < 0 || Ordinal > EndOrdinal())
	{
		return NAME_None;
	}
	const FString Id = RequiredOrder[Ordinal / 2].ToString();
	return FName(*((Ordinal % 2) == 1 ? Id + TEXT("+") : Id));
}

FStoryBeat FStoryJournalState::BeatOf(const FStoryWorld& InWorld)
{
	using namespace StoryJournalStatePrivate;
	const FStoryContent& C = InWorld.Content();
	FStoryBeat Beat;
	const FName Active = InWorld.State().Active;
	const FStoryMissionDef* ActiveDef = Active.IsNone() ? nullptr : C.FindMission(Active);
	if (ActiveDef && ActiveDef->bRequired)
	{
		Beat.Mission = Active;
		Beat.Phase = EStoryBeatPhase::Running;
		Beat.Ordinal = 2 * StoryJournalStatePrivate::RequiredIndex(C, Active);
		return Beat;
	}
	// The latest completed required mission, in journal order.
	const TArray<FStoryEvent>& Events = InWorld.Journal();
	for (int32 I = Events.Num() - 1; I >= 0; --I)
	{
		const FStoryEvent& E = Events[I];
		if (E.Type != EStoryEventType::MissionCompleted)
		{
			continue;
		}
		const FStoryMissionDef* M = C.FindMission(E.Mission);
		if (M && M->bRequired)
		{
			Beat.Mission = E.Mission;
			Beat.Phase = EStoryBeatPhase::After;
			Beat.Ordinal = 2 * StoryJournalStatePrivate::RequiredIndex(C, E.Mission) + 1;
			return Beat;
		}
	}
	return Beat; // NewGame
}

TArray<FStoryBeat> FStoryJournalState::AllBeats(const FStoryContent& InContent)
{
	TArray<FStoryBeat> Out;
	Out.Add(FStoryBeat());
	int32 Index = 0;
	for (const FStoryMissionDef& M : InContent.Missions)
	{
		if (!M.bRequired)
		{
			continue;
		}
		Out.Add(FStoryBeat{ M.Id, EStoryBeatPhase::Running, 2 * Index });
		Out.Add(FStoryBeat{ M.Id, EStoryBeatPhase::After, 2 * Index + 1 });
		++Index;
	}
	return Out;
}

TOptional<FStoryCoreValue> FStoryJournalState::Fact(FName Key) const
{
	return WorldPtr->HasFact(Key) ? TOptional<FStoryCoreValue>(WorldPtr->Fact(Key)) : TOptional<FStoryCoreValue>();
}

TOptional<FStoryCoreValue> FStoryJournalState::Outcome(FName Key) const
{
	const FStoryCoreValue* V = WorldPtr->State().Flags.Find(Key);
	return V ? TOptional<FStoryCoreValue>(*V) : TOptional<FStoryCoreValue>();
}

TOptional<int32> FStoryJournalState::Value(FName Name) const
{
	int32 Out = 0;
	return WorldPtr->Value(Name, Out) ? TOptional<int32>(Out) : TOptional<int32>();
}

bool FStoryJournalState::GetMission(FName MissionId, FStoryMissionView& Out) const
{
	if (!Content->FindMission(MissionId))
	{
		return false;
	}
	const FStoryProjection& S = WorldPtr->State();
	Out = FStoryMissionView();
	Out.Mission = MissionId;
	Out.Status = WorldPtr->Status(MissionId);
	Out.Stage = S.Active == MissionId ? S.Stage : NAME_None;
	for (const FStoryFlagDef& Def : Content->FlagDefs())
	{
		if (Def.Source != MissionId)
		{
			continue;
		}
		if (const FStoryCoreValue* V = S.Flags.Find(Def.Id))
		{
			Out.Outcomes.Emplace(Def.Id, *V);
		}
	}
	return true;
}

FStoryConditionHandle FStoryJournalState::CompileCondition(const FString& ConditionJson, FString* OutError) const
{
	const FString Key = ConditionJson.TrimStartAndEnd();
	if (const int32* Existing = CompiledByText.Find(Key))
	{
		return FStoryConditionHandle{ *Existing };
	}
	FTNWKConditionTree Tree;
	FString ParseError;
	if (!FStoryContentLoader::ParseCondition(Key, Tree, ParseError))
	{
		if (OutError) { *OutError = ParseError; }
		return FStoryConditionHandle();
	}
	const FStoryConditionHandle Handle = CompileConditionTree(Tree, OutError);
	if (Handle.IsValid())
	{
		CompiledByText.Add(Key, Handle.Index);
	}
	return Handle;
}

FStoryConditionHandle FStoryJournalState::CompileConditionTree(const FTNWKConditionTree& Tree, FString* OutError) const
{
	TArray<FString> Errors;
	FStoryRules::CheckCondition(*Content, Tree, Errors);
	if (Errors.Num() > 0)
	{
		if (OutError) { *OutError = FString::Join(Errors, TEXT("; ")); }
		return FStoryConditionHandle();
	}
	return FStoryConditionHandle{ CompiledConditions.Add(Tree) };
}

bool FStoryJournalState::EvaluateCondition(FStoryConditionHandle Handle) const
{
	return CompiledConditions.IsValidIndex(Handle.Index) && WorldPtr->Check(CompiledConditions[Handle.Index]);
}

TArray<FName> FStoryJournalState::ExpiringArcs(FName BeforeMission) const
{
	TArray<FName> Out;
	for (const FStoryArcDef* A : WorldPtr->ExpiringArcs(BeforeMission))
	{
		Out.Add(A->Id);
	}
	return Out;
}

FStoryJournalState::FSnapshot FStoryJournalState::Take() const
{
	FSnapshot S;
	S.Beat = BeatOf(*WorldPtr);
	S.Date = WorldPtr->Date();
	S.Flags = WorldPtr->State().Flags;
	return S;
}

void FStoryJournalState::Mutate(TFunctionRef<void(FStoryWorld&)> Fn)
{
	const FSnapshot Before = Take();
	Fn(*WorldPtr);
	Publish(Before);
}

void FStoryJournalState::Replace(FStoryWorld&& NewWorld)
{
	const FSnapshot Before = Take();
	WorldPtr = MakeUnique<FStoryWorld>(MoveTemp(NewWorld));
	Publish(Before);
}

void FStoryJournalState::Publish(const FSnapshot& Before)
{
	// Date once, outcomes once each, beat last, so a beat listener sees final outcomes.
	using namespace StoryJournalStatePrivate;
	const int32 NewDate = WorldPtr->Date();
	if (NewDate != Before.Date)
	{
		DateChanged.Broadcast(Before.Date, NewDate);
	}
	const TMap<FName, FStoryCoreValue>& Flags = WorldPtr->State().Flags;
	for (const TPair<FName, FStoryCoreValue>& KV : Flags)
	{
		const FStoryCoreValue* Old = Before.Flags.Find(KV.Key);
		if (!Old || !SameValue(*Old, KV.Value))
		{
			OutcomeSet.Broadcast(KV.Key, KV.Value);
		}
	}
	for (const TPair<FName, FStoryCoreValue>& KV : Before.Flags)
	{
		if (!Flags.Contains(KV.Key))
		{
			OutcomeSet.Broadcast(KV.Key, FStoryCoreValue()); // removed by a restart or an abandoned mission
		}
	}
	const FStoryBeat NewBeat = BeatOf(*WorldPtr);
	if (NewBeat != Before.Beat)
	{
		BeatChanged.Broadcast(NewBeat);
	}
}

#if !UE_BUILD_SHIPPING
bool FStoryJournalState::DebugSetBeat(FName Mission, EStoryBeatPhase Phase, const FString& Profile,
	const TMap<FName, FStoryCoreValue>& ChoiceOverrides, FString& OutError)
{
	FStoryCampaignProfile P;
	if (!FStoryCampaign::ProfileByName(Profile, P))
	{
		OutError = FString::Printf(TEXT("unknown profile '%s'; use generous, middling or careless"), *Profile);
		return false;
	}
	for (const TPair<FName, FStoryCoreValue>& KV : ChoiceOverrides)
	{
		const FStoryFlagDef* Def = Content->FindFlag(KV.Key);
		if (!Def || Def->Kind != EStoryFlagKind::Choice)
		{
			OutError = FString::Printf(TEXT("'%s' is not a player choice; outcomes come from play, so pick the profile that reaches them"), *KV.Key.ToString());
			return false;
		}
		P.Choices.Add(KV.Key, KV.Value);
	}

	FStoryWorld NewWorld = FStoryWorld::NewGame(Content);
	if (Phase != EStoryBeatPhase::NewGame)
	{
		const FStoryMissionDef* M = Content->FindMission(Mission);
		if (!M || !M->bRequired)
		{
			OutError = FString::Printf(TEXT("'%s' is not a required mission"), *Mission.ToString());
			return false;
		}
		if (Phase == EStoryBeatPhase::Running) { P.StopBefore = Mission; } else { P.StopAfter = Mission; }
		FString RunError;
		if (!FStoryCampaign::Run(NewWorld, P, [](FName) {}, RunError))
		{
			OutError = RunError;
			return false;
		}
		if (Phase == EStoryBeatPhase::Running)
		{
			const FStoryCallResult Started = NewWorld.StartMission(Mission);
			if (!Started.bOk)
			{
				OutError = Started.Error;
				return false;
			}
			NewWorld.EnterZone(M->Zone);
		}
	}
	Replace(MoveTemp(NewWorld));
	return true;
}
#endif
