// The Names We Keep: an unofficial fan concept. Original work.

#include "DailyLife/TNWKDailyLifeAdapters.h"

#include "Atmosphere/TNWKAtmosphereDirector.h"
#include "DailyLife/TNWKRoutinePlaceComponent.h"
#include "Engine/World.h"
#include "WorldState/StoryCoreTypes.h"
#include "WorldState/StoryState.h"
#include "WorldState/TNWKStorySubsystem.h"

namespace
{
    // The 36 required missions in bible order (docs/STORY_BIBLE.md), as FStoryBeat::Ordinal counts them:
    // Running(X) = 2 x index, After(X) = 2 x index + 1. Request to narrative-systems: expose a beat-ordinal
    // lookup on IStoryState so this copy can go.
    const TCHAR* const RequiredMissions[] = {
        TEXT("P01"), TEXT("P02"),
        TEXT("C1_01"), TEXT("C1_02"), TEXT("C1_03"), TEXT("C1_04"), TEXT("C1_05"),
        TEXT("C2_01"), TEXT("C2_02"), TEXT("C2_03"), TEXT("C2_04"), TEXT("C2_05"),
        TEXT("C3_01"), TEXT("C3_02"), TEXT("C3_03"), TEXT("C3_04"), TEXT("C3_05"),
        TEXT("C4_01"), TEXT("C4_02"), TEXT("C4_03"), TEXT("C4_04"), TEXT("C4_05"),
        TEXT("C5_01"), TEXT("C5_02"), TEXT("C5_03"), TEXT("C5_04"), TEXT("C5_05"),
        TEXT("C6_01"), TEXT("C6_02"), TEXT("C6_03"), TEXT("C6_04"), TEXT("C6_05"),
        TEXT("E01"), TEXT("E02"), TEXT("E03"), TEXT("E04"),
    };
}

// ---- Story state ---------------------------------------------------------------------------------

FTNWKStoryStateAdapter::FTNWKStoryStateAdapter(UTNWKStorySubsystem* InSubsystem)
    : Subsystem(InSubsystem)
{
    const int32 MissionCount = static_cast<int32>(UE_ARRAY_COUNT(RequiredMissions));
    BeatPositions.Reserve(MissionCount * 2);
    for (int32 Index = 0; Index < MissionCount; ++Index)
    {
        const FString Id(RequiredMissions[Index]);
        BeatPositions.Add(FName(*Id), Index * 2);
        BeatPositions.Add(FName(*(Id + TEXT("+"))), Index * 2 + 1);
    }
}

FTNWKStoryStateAdapter::~FTNWKStoryStateAdapter()
{
    Unbind();
}

void FTNWKStoryStateAdapter::Unbind()
{
    // Remove only from a story state that still exists (the subsystem replaces it on load).
    UTNWKStorySubsystem* Owner = Subsystem.Get();
    if (Bound != nullptr && Owner != nullptr && Owner->GetStoryState() == Bound)
    {
        Bound->OnDateChanged().Remove(DateHandle);
        Bound->OnOutcomeSet().Remove(OutcomeHandle);
        Bound->OnBeatChanged().Remove(BeatHandle);
    }
    Bound = nullptr;
    DateHandle.Reset();
    OutcomeHandle.Reset();
    BeatHandle.Reset();
}

IStoryState* FTNWKStoryStateAdapter::EnsureBound() const
{
    UTNWKStorySubsystem* Owner = Subsystem.Get();
    IStoryState* Current = Owner != nullptr ? Owner->GetStoryState() : nullptr;
    if (Current != Bound)
    {
        FTNWKStoryStateAdapter* Self = const_cast<FTNWKStoryStateAdapter*>(this);
        Self->Unbind();
        Bound = Current;
        if (Bound != nullptr)
        {
            DateHandle = Bound->OnDateChanged().AddRaw(Self, &FTNWKStoryStateAdapter::HandleDate);
            OutcomeHandle = Bound->OnOutcomeSet().AddRaw(Self, &FTNWKStoryStateAdapter::HandleOutcome);
            BeatHandle = Bound->OnBeatChanged().AddRaw(Self, &FTNWKStoryStateAdapter::HandleBeat);
        }
        ++Revision;
    }
    return Bound;
}

uint32 FTNWKStoryStateAdapter::GetRevision() const
{
    EnsureBound();
    return Revision;
}

int32 FTNWKStoryStateAdapter::GetBeatPosition() const
{
    const IStoryState* State = EnsureBound();
    return State != nullptr ? State->CurrentBeat().Ordinal : -1;
}

int32 FTNWKStoryStateAdapter::GetBeatPositionOf(FName BeatId) const
{
    const int32* Position = BeatPositions.Find(BeatId);
    return Position != nullptr ? *Position : INDEX_NONE;
}

bool FTNWKStoryStateAdapter::IsTruthy(const FStoryCoreValue& Value)
{
    switch (Value.Type)
    {
    case EStoryCoreValueType::Bool:
        return Value.bBool;
    case EStoryCoreValueType::Number:
        return Value.Number != 0.0;
    case EStoryCoreValueType::String:
        return !Value.String.IsEmpty();
    case EStoryCoreValueType::List:
        return true;
    default:
        return false;
    }
}

bool FTNWKStoryStateAdapter::Matches(const FStoryCoreValue& Stored, FName Value)
{
    const FString Wanted = Value.ToString();
    switch (Stored.Type)
    {
    case EStoryCoreValueType::Bool:
        return Wanted.Equals(Stored.bBool ? TEXT("true") : TEXT("false"), ESearchCase::IgnoreCase);
    case EStoryCoreValueType::Number:
        return Wanted.IsNumeric() && FCString::Atod(*Wanted) == Stored.Number;
    case EStoryCoreValueType::String:
        // FName keeps one spelling per name, so compare without case; world-state values are lower case.
        return Stored.String.Equals(Wanted, ESearchCase::IgnoreCase);
    case EStoryCoreValueType::List:
        return Stored.List.ContainsByPredicate([&Wanted](const FString& Item) { return Item.Equals(Wanted, ESearchCase::IgnoreCase); });
    default:
        return false;
    }
}

bool FTNWKStoryStateAdapter::HasFact(FName FactId) const
{
    const IStoryState* State = EnsureBound();
    if (State == nullptr)
    {
        return false;
    }
    const TOptional<FStoryCoreValue> Value = State->Fact(FactId);
    return Value.IsSet() && IsTruthy(Value.GetValue());
}

bool FTNWKStoryStateAdapter::HasOutcome(FName OutcomeKey, FName Value) const
{
    const IStoryState* State = EnsureBound();
    if (State == nullptr)
    {
        return false;
    }
    const TOptional<FStoryCoreValue> Stored = State->Outcome(OutcomeKey);
    return Stored.IsSet() && Matches(Stored.GetValue(), Value);
}

void FTNWKStoryStateAdapter::GetPlayedAcknowledgements(TArray<FTNWKAcknowledgementRecord>& OutRecords) const
{
    // IStoryState has PendingAcks (owed) but no record of acknowledgements already played with their journal
    // position and time. Until narrative-systems adds one (US-AI-01 open question: "no event for played
    // acknowledgements"), acknowledgement-driven reactions such as ack.supper.refusal never trigger in game;
    // gate-only reactions (C4_04, bea.died) work. Tests drive acknowledgements through a fake view.
}

// ---- Clock ---------------------------------------------------------------------------------------

FTNWKAtmosphereClockAdapter::FTNWKAtmosphereClockAdapter(UWorld* InWorld, UTNWKStorySubsystem* InStory)
    : World(InWorld)
    , Story(InStory)
{
}

FTNWKStoryDate FTNWKAtmosphereClockAdapter::GetStoryDate() const
{
    FTNWKStoryDate Date; // Defaults to calendar.json's start date, 1903-04-18.
    if (const UTNWKStorySubsystem* Subsystem = Story.Get())
    {
        int32 Year = 0;
        int32 Month = 0;
        int32 Day = 0;
        if (Subsystem->GetStoryDateCivil(Year, Month, Day))
        {
            Date.Year = Year;
            Date.Month = Month;
            Date.Day = Day;
        }
    }
    return Date;
}

float FTNWKAtmosphereClockAdapter::GetMinuteOfDay() const
{
    // The Atmosphere Director owns the game clock; daily life never keeps its own.
    if (!Director.IsValid() && World.IsValid())
    {
        Director = UTNWKAtmosphereDirector::Get(World.Get());
    }
    const UTNWKAtmosphereDirector* Atmosphere = Director.Get();
    return Atmosphere != nullptr ? Atmosphere->GetClockMinutes() : 720.0f;
}

// ---- Places --------------------------------------------------------------------------------------

FTNWKPlaceRegistry::FTNWKPlaceRegistry()
{
    Places.Reserve(400);
}

void FTNWKPlaceRegistry::Add(UTNWKRoutinePlaceComponent* Place)
{
    if (Place != nullptr)
    {
        Places.AddUnique(Place);
    }
}

void FTNWKPlaceRegistry::Remove(UTNWKRoutinePlaceComponent* Place)
{
    Places.RemoveSingleSwap(Place, EAllowShrinking::No);
}

const UTNWKRoutinePlaceComponent* FTNWKPlaceRegistry::FindByInteractable(FName InteractableId) const
{
    for (const TWeakObjectPtr<UTNWKRoutinePlaceComponent>& Weak : Places)
    {
        const UTNWKRoutinePlaceComponent* Place = Weak.Get();
        if (Place != nullptr && Place->InteractableId == InteractableId)
        {
            return Place;
        }
    }
    return nullptr;
}

int32 FTNWKPlaceRegistry::GetSlotCount(FName InteractableId) const
{
    const UTNWKRoutinePlaceComponent* Place = InteractableId.IsNone() ? nullptr : FindByInteractable(InteractableId);
    return Place != nullptr ? Place->SlotTransforms.Num() : 0;
}

bool FTNWKPlaceRegistry::GetSlot(FName InteractableId, int32 SlotIndex, FTNWKRoutineSlot& OutSlot) const
{
    const UTNWKRoutinePlaceComponent* Place = InteractableId.IsNone() ? nullptr : FindByInteractable(InteractableId);
    if (Place == nullptr || !Place->GetSlotWorldTransform(SlotIndex, OutSlot.Approach))
    {
        return false;
    }
    OutSlot.Handle.InteractableId = InteractableId;
    OutSlot.Handle.SlotIndex = SlotIndex;
    return true;
}

bool FTNWKPlaceRegistry::IsSlotUsedExternally(const FTNWKRoutineSlotHandle& Handle) const
{
    // Needs character-animation's slot claims (UTNWKInteractableSubsystem) to see the player at the tubs.
    return false;
}

bool FTNWKPlaceRegistry::GetPlaceTransform(FName PlaceId, FTransform& OutTransform) const
{
    for (const TWeakObjectPtr<UTNWKRoutinePlaceComponent>& Weak : Places)
    {
        const UTNWKRoutinePlaceComponent* Place = Weak.Get();
        if (Place != nullptr && Place->PlaceId == PlaceId)
        {
            OutTransform = Place->GetComponentTransform();
            return true;
        }
    }
    return false;
}
