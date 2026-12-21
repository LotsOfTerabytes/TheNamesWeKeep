#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UObject/Interface.h"
#include "WorldState/StoryCoreTypes.h"
#include "StoryState.generated.h"

enum class EStoryBeatPhase : uint8 { Running, After };

struct TNWKSTORY_API FStoryBeat
{
    FName Mission;
    EStoryBeatPhase Phase = EStoryBeatPhase::Running;
    int32 Ordinal = INDEX_NONE;

    bool operator==(const FStoryBeat& Other) const = default;
};

struct TNWKSTORY_API FStoryDate
{
    int32 Day = FStoryDay::None;

    FString ToString() const { return FStoryDay::Format(Day); }
    bool operator==(const FStoryDate& Other) const = default;
};

using FStoryValue = FStoryCoreValue;
using EStoryBand = EStoryCoreBand;

struct TNWKSTORY_API FStoryVariant
{
    FName Variant;
    FName Asset;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FStoryBeatChanged, const FStoryBeat&);
DECLARE_MULTICAST_DELEGATE_OneParam(FStoryDateChanged, const FStoryDate&);
DECLARE_MULTICAST_DELEGATE_TwoParams(FStoryOutcomeSet, FName, const TOptional<FStoryValue>&);

/** An immutable snapshot for callers that need a consistent view across several reads. */
struct TNWKSTORY_API FStoryView
{
    FStoryBeat Beat;
    FStoryDate Date;
    FName Chapter;
    FName Protagonist;
    TMap<FName, FStoryValue> Facts;
    TMap<FName, FStoryValue> Outcomes;
    TMap<FName, EStoryBand> Bands;
    TMap<FName, TMap<FName, EStoryBand>> PersonBands;
    TMap<FName, FStoryVariant> Objects;
    EStoryFreeRoam FreeRoam = EStoryFreeRoam::Closed;
    TArray<FName> AvailableMissions;
    TMap<FName, TArray<FString>> StartBlocks;
    TMap<FName, TArray<FName>> ExpiringArcs;
    TMap<FName, double> Values;
    TArray<FString> PendingAckIds;
    TMap<FName, TSet<FName>> Knowledge;
};

/** Native read seam for the story department. Consumers continue to use IStoryState. */
class TNWKSTORY_API IStoryBackend
{
public:
    virtual ~IStoryBackend() = default;
    virtual TSharedRef<const FStoryView> GetStoryView() const = 0;
};

UINTERFACE(MinimalAPI, meta=(CannotImplementInterfaceInBlueprint))
class UStoryState : public UInterface
{
    GENERATED_BODY()
};

class TNWKSTORY_API IStoryState
{
    GENERATED_BODY()

public:
    virtual TSharedRef<const FStoryView> GetStoryView() const = 0;
    FStoryBeat CurrentBeat() const;
    FStoryDate StoryDate() const;
    FName Chapter() const;
    FName Protagonist() const;
    TOptional<FStoryValue> Fact(FName Id) const;
    TOptional<FStoryValue> Outcome(FName Id) const;
    TOptional<FStoryVariant> Resolve(FName Id) const;
    TOptional<EStoryBand> Band(FName Track, FName Person = NAME_None) const;
    EStoryFreeRoam FreeRoam() const;
    TArray<FName> AvailableMissions() const;
    TArray<FString> WhyNotStart(FName Mission) const;
    TArray<FName> ExpiringArcs(FName BeforeMission) const;
    TOptional<double> Value(FName Id) const;
    TArray<FString> PendingAcks() const;
    bool Knows(FName Person, FName FactId) const;
    virtual FStoryBeatChanged& OnBeatChanged() = 0;
    virtual FStoryDateChanged& OnDateChanged() = 0;
    virtual FStoryOutcomeSet& OnOutcomeSet() = 0;
};

UCLASS()
class TNWKSTORY_API UTNWKStorySubsystem : public UGameInstanceSubsystem, public IStoryState
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual TSharedRef<const FStoryView> GetStoryView() const override;
    virtual FStoryBeatChanged& OnBeatChanged() override { return BeatChanged; }
    virtual FStoryDateChanged& OnDateChanged() override { return DateChanged; }
    virtual FStoryOutcomeSet& OnOutcomeSet() override { return OutcomeSet; }

#if !UE_BUILD_SHIPPING
    bool SelectCanonical(FName Profile, FName Mission, EStoryBeatPhase Phase);
    bool SelectFixture(FName Fixture);
    bool SelectOutcome(FName OutcomeId, FStringView Value);
#endif

private:
    mutable FRWLock ViewLock;
    TSharedRef<const FStoryView> EmptyView = MakeShared<FStoryView>();
    TSharedPtr<const IStoryBackend> Backend;
    FStoryBeatChanged BeatChanged;
    FStoryDateChanged DateChanged;
    FStoryOutcomeSet OutcomeSet;

#if !UE_BUILD_SHIPPING
    bool Select(FName Key);
    void RegisterCommands();
    void OpenPicker();
    void Publish(TSharedRef<const FStoryView> Next);
    TSharedPtr<class FSnapshotStoryBackend> SnapshotBackend;
    TArray<class IConsoleObject*> Commands;
    TWeakPtr<class SWindow> Picker;
    bool bPublishing = false;
    FName SelectedProfile = TEXT("generous");
#endif
};
