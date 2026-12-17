// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-01 Mercy daily life: adapters from the published contracts to daily life's narrow interfaces.
// Private so TNWKAI's public headers never expose TNWKStory or TNWKRender types.

#pragma once

#include "CoreMinimal.h"
#include "DailyLife/TNWKDailyLifeInterfaces.h"
#include "UObject/WeakObjectPtrTemplates.h"

class IStoryState;
class UTNWKAtmosphereDirector;
class UTNWKRoutinePlaceComponent;
class UTNWKStorySubsystem;
class UWorld;
struct FStoryBeat;
struct FStoryCoreValue;

/** IStoryState (narrative-systems) as ITNWKDailyLifeStoryView. Counts OnDateChanged, OnOutcomeSet and OnBeatChanged into a revision. */
class FTNWKStoryStateAdapter final : public ITNWKDailyLifeStoryView
{
public:
    explicit FTNWKStoryStateAdapter(UTNWKStorySubsystem* InSubsystem);
    virtual ~FTNWKStoryStateAdapter() override;

    virtual uint32 GetRevision() const override;
    virtual int32 GetBeatPosition() const override;
    virtual int32 GetBeatPositionOf(FName BeatId) const override;
    virtual bool HasFact(FName FactId) const override;
    virtual bool HasOutcome(FName OutcomeKey, FName Value) const override;
    virtual void GetPlayedAcknowledgements(TArray<FTNWKAcknowledgementRecord>& OutRecords) const override;

    /** True when a story value counts as holding (JS truthiness, as rules.js reads facts). */
    static bool IsTruthy(const FStoryCoreValue& Value);
    /** True when the stored outcome equals or contains Value. */
    static bool Matches(const FStoryCoreValue& Stored, FName Value);

private:
    IStoryState* EnsureBound() const;
    void Unbind();
    void HandleDate(int32, int32) { ++Revision; }
    void HandleOutcome(FName, const FStoryCoreValue&) { ++Revision; }
    void HandleBeat(const FStoryBeat&) { ++Revision; }

    TWeakObjectPtr<UTNWKStorySubsystem> Subsystem;
    mutable IStoryState* Bound = nullptr;
    mutable FDelegateHandle DateHandle;
    mutable FDelegateHandle OutcomeHandle;
    mutable FDelegateHandle BeatHandle;
    mutable uint32 Revision = 1;
    /** "P01" -> 0, "P01+" -> 1, "P02" -> 2 ... matching FStoryBeat::Ordinal. Built once. */
    TMap<FName, int32> BeatPositions;
};

/** The Atmosphere Director's game clock (rendering-lighting) and the story date (narrative-systems) as ITNWKDailyLifeClock. */
class FTNWKAtmosphereClockAdapter final : public ITNWKDailyLifeClock
{
public:
    FTNWKAtmosphereClockAdapter(UWorld* InWorld, UTNWKStorySubsystem* InStory);

    virtual FTNWKStoryDate GetStoryDate() const override;
    virtual float GetMinuteOfDay() const override;

private:
    TWeakObjectPtr<UWorld> World;
    TWeakObjectPtr<UTNWKStorySubsystem> Story;
    mutable TWeakObjectPtr<UTNWKAtmosphereDirector> Director;
};

/** Places and slots from UTNWKRoutinePlaceComponent markers. Nothing is used externally until the interactable adapter exists. */
class FTNWKPlaceRegistry final : public ITNWKRoutineObjectProvider
{
public:
    FTNWKPlaceRegistry();

    void Add(UTNWKRoutinePlaceComponent* Place);
    void Remove(UTNWKRoutinePlaceComponent* Place);

    virtual int32 GetSlotCount(FName InteractableId) const override;
    virtual bool GetSlot(FName InteractableId, int32 SlotIndex, FTNWKRoutineSlot& OutSlot) const override;
    virtual bool IsSlotUsedExternally(const FTNWKRoutineSlotHandle& Handle) const override;
    virtual bool GetPlaceTransform(FName PlaceId, FTransform& OutTransform) const override;

private:
    const UTNWKRoutinePlaceComponent* FindByInteractable(FName InteractableId) const;

    TArray<TWeakObjectPtr<UTNWKRoutinePlaceComponent>> Places;
};
