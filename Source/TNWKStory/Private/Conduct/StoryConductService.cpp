// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-05).

#include "Conduct/StoryConductService.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Logging/LogMacros.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/StoryRules.h"
#include "WorldState/StoryWorld.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKConduct, Log, All);

const FName StoryConductNames::IdentifiedNone(TEXT("none"));
const FName StoryConductNames::IdentifiedDescription(TEXT("description"));
const FName StoryConductNames::IdentifiedNamed(TEXT("named"));
const FName StoryConductNames::RestartCheckpoint(TEXT("checkpoint"));
const FName StoryConductNames::RestartLastSafe(TEXT("lastSafe"));

namespace StoryConductPrivate
{
	static constexpr int32 AwaitingVersion = 1;
	static const FName MissionStartTrigger(TEXT("missionStart"));
	static const TCHAR* const ZonePrefix = TEXT("zone:");

	static FName ZoneTrigger(FName Zone)
	{
		return FName(*(FString(ZonePrefix) + Zone.ToString()));
	}

	static FName ZoneOfTrigger(FName Trigger)
	{
		FString Text = Trigger.ToString();
		return Text.RemoveFromStart(ZonePrefix, ESearchCase::IgnoreCase) ? FName(*Text) : NAME_None;
	}

	/** How well a level identifies someone; INDEX_NONE for a level the rules do not know. */
	static int32 IdentifiedRank(FName Identified)
	{
		if (Identified.IsNone() || Identified == StoryConductNames::IdentifiedNone) { return 0; }
		if (Identified == StoryConductNames::IdentifiedDescription) { return 1; }
		if (Identified == StoryConductNames::IdentifiedNamed) { return 2; }
		return INDEX_NONE;
	}

	/** Person and role ids are letters, digits and underscores. */
	static bool IsWitnessId(FName Id)
	{
		if (Id.IsNone())
		{
			return false;
		}
		const FString Text = Id.ToString();
		for (const TCHAR Ch : Text)
		{
			if (!FChar::IsAlnum(Ch) && Ch != TEXT('_'))
			{
				return false;
			}
		}
		return true;
	}

	static FStoryConductResult Refuse(EStoryConductRefusal Refusal, const FString& Message)
	{
		FStoryConductResult R;
		R.Outcome = EStoryConductOutcome::Refused;
		R.Refusal = Refusal;
		R.Message = Message;
		return R;
	}

	static FString JoinIds(const TArray<FName>& Ids)
	{
		return FString::JoinBy(Ids, TEXT(", "), [](FName Id) { return Id.ToString(); });
	}
}

// ---- types ----

const TCHAR* FStoryConductResult::RefusalName(EStoryConductRefusal Refusal)
{
	switch (Refusal)
	{
	case EStoryConductRefusal::UnknownAct: return TEXT("UnknownAct");
	case EStoryConductRefusal::UnknownVictimClass: return TEXT("UnknownVictimClass");
	case EStoryConductRefusal::UnknownZone: return TEXT("UnknownZone");
	case EStoryConductRefusal::UnknownIdentification: return TEXT("UnknownIdentification");
	case EStoryConductRefusal::BadWitness: return TEXT("BadWitness");
	case EStoryConductRefusal::None:
	default: return TEXT("None");
	}
}

FStoryConductInput FStoryConductReport::ToInput() const
{
	using namespace StoryConductPrivate;
	FStoryConductInput Input;
	Input.Act = Act;
	Input.VictimId = VictimId;
	Input.VictimClass = VictimClass;
	Input.Zone = Zone;
	Input.Identified = StoryConductNames::IdentifiedNone;
	int32 Best = 0;
	for (const FStoryConductObserver& Observer : Observers)
	{
		if (!Observer.bReached)
		{
			continue;
		}
		Input.Witnesses.AddUnique(Observer.Id);
		const int32 Rank = IdentifiedRank(Observer.Identified);
		if (Rank == INDEX_NONE)
		{
			// Pass a level the rules do not know through, so the report is refused rather than quietly softened.
			Input.Identified = Observer.Identified;
			return Input;
		}
		if (Rank > Best)
		{
			Best = Rank;
			Input.Identified = Observer.Identified;
		}
	}
	return Input;
}

// ---- writes ----

FStoryConductService::FStoryConductService(FStoryJournalState& InState)
	: State(InState)
{
	NoteJournal();
}

bool FStoryConductService::Validate(const FStoryConductInput& Input, FStoryConductResult& Out) const
{
	// The first two checks and their words are world.js:recordConduct's. The rest keep a malformed report out of
	// the journal: Node would accept them and quietly raise no warrant.
	using namespace StoryConductPrivate;
	const FStoryContent& C = State.World().Content();
	if (!C.Conduct.Acts.Contains(Input.Act))
	{
		Out = Refuse(EStoryConductRefusal::UnknownAct, FString::Printf(TEXT("unknown act '%s'"), *Input.Act.ToString()));
		return false;
	}
	const FName Class = FStoryRules::Classify(C, Input.VictimId, Input.VictimClass);
	if (C.Conduct.ProtectedClasses.Contains(Class))
	{
		return true; // fails and restarts whatever else the report says
	}
	if (!C.Conduct.VictimClasses.Contains(Class))
	{
		Out = Refuse(EStoryConductRefusal::UnknownVictimClass,
			FString::Printf(TEXT("unknown victim class '%s'"), Class.IsNone() ? TEXT("undefined") : *Class.ToString()));
		return false;
	}
	if (!C.FindZone(Input.Zone))
	{
		Out = Refuse(EStoryConductRefusal::UnknownZone, FString::Printf(TEXT("unknown zone '%s'"), *Input.Zone.ToString()));
		return false;
	}
	if (IdentifiedRank(Input.Identified) == INDEX_NONE)
	{
		Out = Refuse(EStoryConductRefusal::UnknownIdentification, FString::Printf(TEXT("unknown identification '%s'"), *Input.Identified.ToString()));
		return false;
	}
	for (const FName Witness : Input.Witnesses)
	{
		if (!IsWitnessId(Witness))
		{
			Out = Refuse(EStoryConductRefusal::BadWitness, FString::Printf(TEXT("'%s' is not a witness id"), *Witness.ToString()));
			return false;
		}
	}
	return true;
}

FStoryConductResult FStoryConductService::Write(FStoryWorld& World, const FStoryConductInput& Input)
{
	const FStoryCallResult Call = World.RecordConduct(Input);
	FStoryConductResult Out;
	if (!Call.bOk)
	{
		Out.Message = Call.Error;
	}
	else if (Call.bConductFail)
	{
		Out.Outcome = EStoryConductOutcome::ProtectedHarmed;
		Out.Restart = Call.Restart;
	}
	else
	{
		Out.Outcome = EStoryConductOutcome::Recorded;
		Out.ConductId = Call.ConductId;
		Out.Assess = Call.Assess;
	}
	return Out;
}

FStoryConductResult FStoryConductService::ReportConduct(const FStoryConductReport& Report)
{
	return RecordConduct(Report.ToInput());
}

FStoryConductResult FStoryConductService::RecordConduct(const FStoryConductInput& Input)
{
	return RecordConductBatch(MakeArrayView(&Input, 1))[0];
}

TArray<FStoryConductResult> FStoryConductService::RecordConductBatch(TConstArrayView<FStoryConductInput> Inputs)
{
	TArray<FStoryConductResult> Results;
	Results.SetNum(Inputs.Num());
	TArray<int32, TInlineAllocator<16>> Valid;
	for (int32 I = 0; I < Inputs.Num(); ++I)
	{
		if (Validate(Inputs[I], Results[I]))
		{
			Valid.Add(I);
		}
		else
		{
			UE_LOG(LogTNWKConduct, Warning, TEXT("Conduct report refused: %s"), *Results[I].Message);
		}
	}
	if (Valid.Num() == 0)
	{
		return Results;
	}
	SyncJournal(); // whatever happened before this happened first
	State.Mutate([&Inputs, &Results, &Valid](FStoryWorld& World)
	{
		for (const int32 I : Valid)
		{
			Results[I] = Write(World, Inputs[I]);
		}
	});
	SyncJournal();
	for (const int32 I : Valid)
	{
		if (Results[I].Outcome == EStoryConductOutcome::ProtectedHarmed)
		{
			// One restart answers everything reported this frame.
			FStoryProtectedHarm Harm;
			Harm.VictimId = Inputs[I].VictimId;
			Harm.VictimClass = FStoryRules::Classify(State.World().Content(), Inputs[I].VictimId, Inputs[I].VictimClass);
			Harm.Restart = Results[I].Restart;
			OnProtectedHarmed.Broadcast(Harm);
			break;
		}
	}
	return Results;
}

FStoryCallResult FStoryConductService::EnterZone(FName Zone)
{
	FStoryCallResult Call;
	SyncJournal();
	State.Mutate([&Call, Zone](FStoryWorld& World) { Call = World.EnterZone(Zone); });
	SyncJournal();
	return Call;
}

// ---- following the journal ----

void FStoryConductService::NoteJournal()
{
	const FStoryWorld& W = State.World();
	SeenWorld = &W;
	SeenLength = W.Journal().Num();
	SeenRevision = W.Revision();
}

void FStoryConductService::Rebase()
{
	const TArray<FStoryEvent>& Events = State.World().Journal();
	Awaiting.RemoveAll([&Events](const FStoryAcknowledgementDue& Due)
	{
		if (!Events.IsValidIndex(Due.Ordinal - 1))
		{
			return true;
		}
		const FStoryEvent& E = Events[Due.Ordinal - 1];
		return E.Type != EStoryEventType::Acknowledged || E.Reaction != Due.ReactionId || E.Items != Due.Items;
	});
	NoteJournal();
}

void FStoryConductService::SyncJournal()
{
	const FStoryWorld& W = State.World();
	const TArray<FStoryEvent>& Events = W.Journal();
	const uint64 Revision = W.Revision();
	if (&W == SeenWorld && Revision == SeenRevision)
	{
		return;
	}
	// Every append moves length and revision by one. A truncation or another world breaks that, and then nothing is
	// raised: a loaded journal's acknowledgements were played before it was saved.
	const bool bOnlyAppended = &W == SeenWorld && Events.Num() >= SeenLength
		&& Revision - SeenRevision == static_cast<uint64>(Events.Num() - SeenLength);
	if (!bOnlyAppended)
	{
		Rebase();
		return;
	}

	const int32 FirstNew = SeenLength;
	auto Lapse = [this](TFunctionRef<bool(const FStoryAcknowledgementDue&)> Over)
	{
		Awaiting.RemoveAll([&Over](const FStoryAcknowledgementDue& Due)
		{
			const bool bOver = Over(Due);
			UE_CLOG(bOver, LogTNWKConduct, Warning, TEXT("%s was never shown: the moment for it has passed."), *Due.ReactionId.ToString());
			return bOver;
		});
	};
	for (int32 I = FirstNew; I < Events.Num(); ++I)
	{
		const FStoryEvent& E = Events[I];
		switch (E.Type)
		{
		case EStoryEventType::ZoneEntered:
			// An acknowledgement plays during its own arrival (US-NAR-05, open question for the writers).
			Lapse([&E](const FStoryAcknowledgementDue& Due) { return !Due.Zone.IsNone() && Due.Zone != E.Zone; });
			break;
		case EStoryEventType::MissionCompleted:
			// A remark on the way out belongs to that ride.
			Lapse([](const FStoryAcknowledgementDue& Due) { return Due.Zone.IsNone(); });
			break;
		case EStoryEventType::Acknowledged:
			Awaiting.Add(MakeDue(E));
			break;
		default:
			break;
		}
	}
	TArray<FStoryAcknowledgementDue> Raised;
	for (const FStoryAcknowledgementDue& Due : Awaiting)
	{
		if (Due.Ordinal > FirstNew)
		{
			Raised.Add(Due);
		}
	}
	NoteJournal(); // before raising, so a listener may write or sync again
	for (const FStoryAcknowledgementDue& Due : Raised)
	{
		UE_LOG(LogTNWKConduct, Log, TEXT("Acknowledgement due: %s for %s"), *Due.ReactionId.ToString(), *StoryConductPrivate::JoinIds(Due.Items));
		OnAcknowledgementDue.Broadcast(Due);
	}
}

bool FStoryConductService::MarkDelivered(int32 Ordinal)
{
	return Awaiting.RemoveAll([Ordinal](const FStoryAcknowledgementDue& Due) { return Due.Ordinal == Ordinal; }) > 0;
}

FStoryAcknowledgementDue FStoryConductService::MakeDue(const FStoryEvent& Event) const
{
	FStoryAcknowledgementDue Due;
	Due.ReactionId = Event.Reaction;
	Due.Items = Event.Items;
	Due.Ordinal = Event.Seq;
	Due.Date = Event.Date;
	Due.Speaker = SpeakerOf(Event.Reaction);
	if (const FStoryReactionDef* Reaction = FindReaction(Event.Reaction))
	{
		Due.Trigger = Reaction->Trigger;
		Due.Zone = StoryConductPrivate::ZoneOfTrigger(Reaction->Trigger);
		Due.Scene = Reaction->Scene;
	}
	return Due;
}

const FStoryReactionDef* FStoryConductService::FindReaction(FName ReactionId) const
{
	return State.World().Content().Reactions.FindByPredicate([ReactionId](const FStoryReactionDef& R) { return R.Id == ReactionId; });
}

FName FStoryConductService::SpeakerOf(FName ReactionId) const
{
	// Reaction ids are "ack.<who or where>.<what>". Only a name from world.json is a speaker.
	TArray<FString> Parts;
	ReactionId.ToString().ParseIntoArray(Parts, TEXT("."), true);
	if (Parts.Num() < 2)
	{
		return NAME_None;
	}
	const FStoryPerson* Person = State.World().Content().FindPerson(FName(*Parts[1]));
	return Person ? Person->Id : NAME_None;
}

// ---- what happened, and who knows ----

FStoryConductView FStoryConductService::MakeView(const FStoryConductItem& Item) const
{
	const FStoryProjection& S = State.World().State();
	FStoryConductView V;
	V.Id = Item.Record.Id;
	V.Act = Item.Record.Act;
	V.VictimId = Item.Record.VictimId;
	V.VictimClass = Item.Record.VictimClass;
	V.Zone = Item.Record.Zone;
	V.Mission = Item.Record.Mission;
	V.Witnesses = Item.Record.Witnesses;
	V.Identified = Item.Record.Identified;
	V.Date = Item.Date;
	V.bWarrant = Item.Assess.bWarrant;
	V.bNeedsAnswer = Item.Assess.bNeedsAck;
	V.bAnswered = Item.Assess.bNeedsAck && FStoryRules::Acknowledged(State.World().Content(), S, Item);
	if (const FName* Reaction = S.Acks.Find(Item.Record.Id))
	{
		V.AnsweredBy = *Reaction;
	}
	return V;
}

bool FStoryConductService::GetAct(FName ConductId, FStoryConductView& Out) const
{
	const FStoryConductItem* Item = State.World().State().Conduct.FindByPredicate([ConductId](const FStoryConductItem& I) { return I.Record.Id == ConductId; });
	if (!Item)
	{
		return false;
	}
	Out = MakeView(*Item);
	return true;
}

void FStoryConductService::GetActs(TArray<FStoryConductView>& Out) const
{
	Out.Reset();
	for (const FStoryConductItem& Item : State.World().State().Conduct)
	{
		Out.Add(MakeView(Item));
	}
}

int32 FStoryConductService::NumActs() const
{
	return State.World().State().Conduct.Num();
}

EStoryConductAwareness FStoryConductService::Awareness(FName Person, const FStoryConductItem& Item) const
{
	if (Item.Record.Witnesses.Contains(Person))
	{
		return EStoryConductAwareness::Saw;
	}
	// conduct.json's gossip rule: how far word travels. Whether it changes anything between them is the rulebook's.
	const FStoryContent& C = State.World().Content();
	const bool bWordTravels = Item.Assess.Severity >= C.Conduct.GossipMinSeverity && C.Conduct.GossipIdentified.Contains(Item.Record.Identified);
	return bWordTravels && C.TrustPeople().Contains(Person) ? EStoryConductAwareness::Heard : EStoryConductAwareness::Unaware;
}

EStoryConductAwareness FStoryConductService::AwarenessOf(FName Person, FName ConductId) const
{
	const FStoryConductItem* Item = State.World().State().Conduct.FindByPredicate([ConductId](const FStoryConductItem& I) { return I.Record.Id == ConductId; });
	return Item ? Awareness(Person, *Item) : EStoryConductAwareness::Unaware;
}

void FStoryConductService::GetActsKnownTo(FName Person, TArray<FStoryConductView>& Out) const
{
	Out.Reset();
	for (const FStoryConductItem& Item : State.World().State().Conduct)
	{
		if (Awareness(Person, Item) != EStoryConductAwareness::Unaware)
		{
			Out.Add(MakeView(Item));
		}
	}
}

bool FStoryConductService::HasWitnessedSeriousAct(FName Person) const
{
	return State.World().State().Conduct.ContainsByPredicate([Person](const FStoryConductItem& Item)
	{
		return Item.Assess.bNeedsAck && Item.Record.Witnesses.Contains(Person);
	});
}

// ---- who still has to say something ----

bool FStoryConductService::IsAnythingOwed() const
{
	const FStoryContent& C = State.World().Content();
	const FStoryProjection& S = State.World().State();
	return S.Conduct.ContainsByPredicate([&C, &S](const FStoryConductItem& Item)
	{
		return Item.Assess.bNeedsAck && !FStoryRules::Acknowledged(C, S, Item);
	});
}

void FStoryConductService::Preview(FName Trigger, TArray<FStoryExpectedAcknowledgement>& Out) const
{
	// world.js:_trigger without the writes: one authored scene, then the fallback takes the rest. The scenes'
	// conditions are read before the first append there too, so the answer is the same. TNWK.Conduct.Scenarios
	// checks it against Node after every step.
	Out.Reset();
	const FStoryContent& C = State.World().Content();
	const FStoryProjection& S = State.World().State();
	TArray<int32> Pending = FStoryRules::PendingAcks(C, S);
	if (Pending.Num() == 0)
	{
		return;
	}
	auto Add = [this, &Out, &S, Trigger](const FStoryReactionDef& Reaction, const TArray<int32>& Items)
	{
		FStoryExpectedAcknowledgement& E = Out.AddDefaulted_GetRef();
		E.ReactionId = Reaction.Id;
		E.Trigger = Trigger;
		E.Speaker = SpeakerOf(Reaction.Id);
		for (const int32 I : Items)
		{
			E.Items.Add(S.Conduct[I].Record.Id);
		}
	};

	// Highest priority first, data order between equals, as the stable sort gives.
	const FStoryReactionDef* Scene = nullptr;
	TArray<int32> SceneItems;
	const FStoryReactionDef* Fallback = nullptr;
	for (const FStoryReactionDef& R : C.Reactions)
	{
		if (R.Trigger != Trigger)
		{
			continue;
		}
		if (R.bFallback)
		{
			Fallback = Fallback ? Fallback : &R;
			continue;
		}
		if (Scene && Scene->Priority >= R.Priority)
		{
			continue;
		}
		if (!R.When.IsAlways() && !FStoryRules::EvalCond(C, S, R.When))
		{
			continue;
		}
		TArray<int32> Hits;
		for (const int32 I : Pending)
		{
			const FStoryConductItem& Item = S.Conduct[I];
			if (Item.Assess.Severity >= R.MinSeverity && (R.WitnessedBy.IsNone() || Item.Record.Witnesses.Contains(R.WitnessedBy)))
			{
				Hits.Add(I);
			}
		}
		if (Hits.Num() == 0)
		{
			continue;
		}
		if (!R.bConsumesAll)
		{
			Hits.SetNum(1);
		}
		Scene = &R;
		SceneItems = MoveTemp(Hits);
	}
	if (Scene)
	{
		Add(*Scene, SceneItems);
		Pending.RemoveAll([&SceneItems](int32 I) { return SceneItems.Contains(I); });
	}
	if (Fallback)
	{
		Pending.RemoveAll([&S, Fallback](int32 I) { return S.Conduct[I].Assess.Severity < Fallback->MinSeverity; });
		if (Pending.Num() > 0)
		{
			Add(*Fallback, Pending);
		}
	}
}

void FStoryConductService::PreviewArrival(FName Zone, TArray<FStoryExpectedAcknowledgement>& Out) const
{
	Preview(StoryConductPrivate::ZoneTrigger(Zone), Out);
}

void FStoryConductService::PreviewMissionStart(TArray<FStoryExpectedAcknowledgement>& Out) const
{
	Preview(StoryConductPrivate::MissionStartTrigger, Out);
}

void FStoryConductService::GetOwed(TArray<FStoryOwedAcknowledgement>& Out) const
{
	Out.Reset();
	const FStoryContent& C = State.World().Content();
	const FStoryProjection& S = State.World().State();
	for (const int32 I : FStoryRules::PendingAcks(C, S))
	{
		Out.AddDefaulted_GetRef().ConductId = S.Conduct[I].Record.Id;
	}
	if (Out.Num() == 0)
	{
		return;
	}
	TArray<FName> Triggers;
	for (const FStoryReactionDef& R : C.Reactions)
	{
		Triggers.AddUnique(R.Trigger);
	}
	TArray<FStoryExpectedAcknowledgement> Expected;
	for (const FName Trigger : Triggers)
	{
		Preview(Trigger, Expected);
		for (const FStoryExpectedAcknowledgement& E : Expected)
		{
			for (FStoryOwedAcknowledgement& Owed : Out)
			{
				if (E.Items.Contains(Owed.ConductId))
				{
					Owed.Expected.Add(E);
				}
			}
		}
	}
}

bool FStoryConductService::OwesWords(FName Person) const
{
	if (Person.IsNone())
	{
		return false;
	}
	TArray<FStoryOwedAcknowledgement> Owed;
	GetOwed(Owed);
	return Owed.ContainsByPredicate([Person](const FStoryOwedAcknowledgement& O)
	{
		return O.Expected.ContainsByPredicate([Person](const FStoryExpectedAcknowledgement& E) { return E.Speaker == Person; });
	});
}

// ---- saving ----

void FStoryConductService::SaveTo(FStorySavePhysical& Physical)
{
	// Conduct and acknowledgements are the journal's. The one thing it does not hold is whether a scene has played.
	if (Awaiting.Num() == 0)
	{
		Physical.Entities.RemoveEntity(SaveKey());
		return;
	}
	TArray<TSharedPtr<FJsonValue>> Ordinals;
	for (const FStoryAcknowledgementDue& Due : Awaiting)
	{
		Ordinals.Add(MakeShared<FJsonValueNumber>(Due.Ordinal));
	}
	const TSharedRef<FJsonObject> Entity = MakeShared<FJsonObject>();
	Entity->SetNumberField(TEXT("v"), StoryConductPrivate::AwaitingVersion);
	Entity->SetArrayField(TEXT("ordinals"), Ordinals);
	Physical.Entities.WriteEntity(SaveKey(), Entity);
}

void FStoryConductService::LoadFrom(const FStorySavePhysical& Physical)
{
	Awaiting.Reset();
	NoteJournal();
	const TSharedPtr<FJsonObject> Entity = Physical.Entities.ReadEntity(SaveKey());
	int32 Version = 0;
	const TArray<TSharedPtr<FJsonValue>>* Ordinals = nullptr;
	if (!Entity.IsValid() || !Entity->TryGetNumberField(TEXT("v"), Version) || Version > StoryConductPrivate::AwaitingVersion
		|| !Entity->TryGetArrayField(TEXT("ordinals"), Ordinals))
	{
		return;
	}
	const TArray<FStoryEvent>& Events = State.World().Journal();
	for (const TSharedPtr<FJsonValue>& Value : *Ordinals)
	{
		int32 Ordinal = 0;
		if (!Value.IsValid() || !Value->TryGetNumber(Ordinal))
		{
			continue;
		}
		// The journal decides: a number that is not an acknowledgement there means nothing.
		const bool bKnown = Awaiting.ContainsByPredicate([Ordinal](const FStoryAcknowledgementDue& Due) { return Due.Ordinal == Ordinal; });
		if (!bKnown && Events.IsValidIndex(Ordinal - 1) && Events[Ordinal - 1].Type == EStoryEventType::Acknowledged)
		{
			Awaiting.Add(MakeDue(Events[Ordinal - 1]));
		}
	}
}

// ---- development ----

#if !UE_BUILD_SHIPPING
FString FStoryConductService::DebugDump() const
{
	using namespace StoryConductPrivate;
	TArray<FString> Lines;
	for (const FStoryConductItem& Item : State.World().State().Conduct)
	{
		const FStoryConductView V = MakeView(Item);
		Lines.Add(FString::Printf(TEXT("%s %s: %s against %s%s in %s, %s; seen by [%s], identified %s%s%s"),
			*V.Id.ToString(), *FStoryDay::Format(V.Date), *V.Act.ToString(), *V.VictimClass.ToString(),
			V.VictimId.IsNone() ? TEXT("") : *FString::Printf(TEXT(" (%s)"), *V.VictimId.ToString()), *V.Zone.ToString(),
			V.Mission.IsNone() ? TEXT("free roam") : *V.Mission.ToString(), *JoinIds(V.Witnesses), *V.Identified.ToString(),
			V.bWarrant ? TEXT(", warrant") : TEXT(""),
			!V.bNeedsAnswer ? TEXT("") : !V.bAnswered ? TEXT(", unanswered")
				: V.AnsweredBy.IsNone() ? TEXT(", answered by its mission") : *FString::Printf(TEXT(", answered by %s"), *V.AnsweredBy.ToString())));
	}
	TArray<FStoryOwedAcknowledgement> Owed;
	GetOwed(Owed);
	for (const FStoryOwedAcknowledgement& O : Owed)
	{
		for (const FStoryExpectedAcknowledgement& E : O.Expected)
		{
			Lines.Add(FString::Printf(TEXT("owed for %s: %s at %s, by %s"), *O.ConductId.ToString(), *E.ReactionId.ToString(), *E.Trigger.ToString(),
				E.Speaker.IsNone() ? TEXT("whoever is there") : *E.Speaker.ToString()));
		}
	}
	for (const FStoryAcknowledgementDue& Due : Awaiting)
	{
		Lines.Add(FString::Printf(TEXT("waiting to be shown: %s for %s"), *Due.ReactionId.ToString(), *JoinIds(Due.Items)));
	}
	return Lines.Num() > 0 ? FString::Join(Lines, TEXT("\n")) : FString(TEXT("No conduct recorded."));
}
#endif
