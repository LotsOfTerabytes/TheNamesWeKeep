// The Names We Keep: unofficial fan concept. Free roam (US-GPL-08): the time between missions belongs to the player.
//
// The director knows what can be done here, which missions are on offer and by whom, which places have been found,
// where the edges are and where it is safe to come back to. It never hurries anyone: a mission waits until it is
// asked for, a hail is said once, and the story date stops by itself at the last day the next mission can wait for.
//
// It reads IStoryState and writes two things only: a mission start, through US-GPL-01's director, and days passing
// (FStoryWorld::AdvanceDays, which holds at the ceiling). No facts, no tracks, no fund (D-WS-02).
//
// Use:
//   Roam->BeginSession(Hooks);
//   TNWKFreeRoamKit::RegisterMercy(*Roam, Spots);
//   Roam->FindStart(TEXT("P02"))->PlaceAt(WagonLocation);
//   ... every frame, after the mission's own prompts:  Roam->TickForPlayer(*PlayerController, DeltaSeconds, bMissionRunning);
//
// Step() is the whole of the logic, with no world behind it: tests drive it with plain frames.

#pragma once

#include "CoreMinimal.h"
#include "Cover/TNWKCoverTypes.h"
#include "FreeRoam/TNWKFreeRoamActivity.h"
#include "FreeRoam/TNWKRoadGraph.h"
#include "GameFramework/Actor.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "TNWKGameInstanceSubsystem.h"
#include "WorldState/StoryCoreTypes.h"
#include "TNWKFreeRoamDirector.generated.h"

class ATNWKPlayerController;
class FStoryJournalState;
class FTNWKFreeRoamSave;
class UTNWKCoverSubsystem;
struct FStoryBeat;
struct FStorySavePhysical;
struct FTNWKMissionEvent;

TNWKGAME_API DECLARE_LOG_CATEGORY_EXTERN(LogTNWKFreeRoam, Log, All);

enum class ETNWKPlaceMemory : uint8
{
    Unknown,
    /** Somebody or some signpost has named it. */
    Heard,
    Found
};

struct TNWKGAME_API FTNWKRoamPlace
{
    FName Id;
    FText Name;
    FVector Location = FVector::ZeroVector;
    float Radius = 1500.0f;
    /** Arriving here makes a safe point. */
    bool bSafe = false;
};

/** How far the player may wander before someone says so. Never a wall. */
struct TNWKGAME_API FTNWKRoamBounds
{
    FVector Centre = FVector::ZeroVector;
    /** Past this, TurnBack is said once. */
    float Inner = 0.0f;
    /** Past this, the player is brought back to the last place inside, behind a cover. 0 never does. */
    float Outer = 0.0f;
    /** None is whoever is being played. */
    FName Speaker;
    FText TurnBack;

    bool IsSet() const { return Inner > 0.0f; }
};

/** One frame of what the director needs to know. */
struct TNWKGAME_API FTNWKRoamFrame
{
    float DeltaSeconds = 0.0f;
    FVector Player = FVector::ZeroVector;
    float PlayerYaw = 0.0f;
    FVector CameraForward = FVector::ForwardVector;
    TOptional<FVector> Horse;
    /** Minutes since midnight, or below 0 when nothing keeps time. */
    float ClockMinutes = -1.0f;
    /** The player has control of a visible world. */
    bool bFree = true;
    /** A mission's own prompt is up: it always wins. */
    bool bOtherPrompt = false;
    bool bMissionRunning = false;
    bool bMounted = false;
    bool bMoving = false;
    /** No fight, no carry, no witness in the player's care. */
    bool bCalm = true;
    bool bPrimaryPressed = false;
    bool bPrimaryDown = false;
    bool bBackPressed = false;
};

enum class ETNWKRoamEventKind : uint8
{
    PlaceFound,
    ActivityBegan,
    ActivityStroke,
    ActivityEnded,
    /** A line for the protagonist (Id is the speaker). */
    Line,
    /** Someone calls out (Id is the speaker, Text the line). */
    Hail,
    OfferTaken,
    TurnBack,
    /** Too far out: Location and Yaw are where to put the player. */
    BringBack,
    SafePoint,
    PageWanted,
    RestWanted,
    CarrySetDown
};

struct TNWKGAME_API FTNWKRoamEvent
{
    ETNWKRoamEventKind Kind = ETNWKRoamEventKind::Line;
    FName Id;
    FText Text;
    FName SoundCue;
    FVector Location = FVector::ZeroVector;
    float Yaw = 0.0f;
    int32 Count = 0;
    bool bCompleted = false;
    /** The activity concerned, during the call only. */
    const UTNWKFreeRoamActivity* Activity = nullptr;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnRoamEvent, const FTNWKRoamEvent&);

UENUM(BlueprintType)
enum class ETNWKRestUntil : uint8
{
    Morning,
    Noon,
    Evening,
    Night
};

struct TNWKGAME_API FTNWKRestPlan
{
    float ToMinutes = 0.0f;
    /** Midnights slept through: 0 or 1. */
    int32 Days = 0;
    FText Title;
};

/** What the level knows how to do. Every one is optional. */
struct TNWKGAME_API FTNWKFreeRoamHooks
{
    /** Otherwise UTNWKMissionDirector::RequestStart. */
    TFunction<void(FName /*Mission*/)> StartMission;
    /** Puts the player somewhere behind a cover. */
    TFunction<void(const FVector& /*Feet*/, float /*Yaw*/)> PlacePlayer;
    TFunction<void(const FVector& /*Seat*/, float /*Yaw*/)> SeatPlayer;
    TFunction<void(const FVector& /*Feet*/, float /*Yaw*/)> StandPlayer;
    /** Otherwise the Atmosphere Director's clock. Called behind a cover. */
    TFunction<void(float /*Minutes*/)> SetClock;
    /** After three restarts from one checkpoint: offer the assist settings, plainly. */
    TFunction<void(FName /*Mission*/, FName /*Stage*/)> OfferHelp;
};

UCLASS()
class TNWKGAME_API UTNWKFreeRoamDirector final : public UTNWKGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    static constexpr float SafePointSeconds = 300.0f;
    static constexpr float SafePointGapSeconds = 60.0f;
    static constexpr float HailGapSeconds = 240.0f;
    static constexpr int32 MaxHails = 2;
    static constexpr int32 RestartsBeforeHelp = 3;

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    static UTNWKFreeRoamDirector* Get(const UObject* WorldContext);

    // ---- setting up ----

    /** Clears everything belonging to a level (activities, starts' places, bounds) and keeps what the player knows. */
    void BeginSession(const FTNWKFreeRoamHooks& InHooks);
    /** A new game: forgets places, counts and safe points too. */
    void ForgetEverything();
    /** Call from the level's EndPlay: nothing here may outlive the actors the hooks point at. */
    void EndSession();

    /** Story state to read and pass days on. Initialize binds the game's own; tests bind theirs. Null unbinds. */
    void BindStory(FStoryJournalState* InJournal);

    void AddActivity(UTNWKFreeRoamActivity* Activity);
    void RemoveActivity(FName ActivityId);
    UTNWKFreeRoamActivity* FindActivity(FName ActivityId) const;
    int32 NumActivities() const { return Activities.Num(); }

    void AddPlace(const FTNWKRoamPlace& Place);
    /** One start for every mission record, from the record's own words. Placed ones can be walked up to. */
    void MakeStartsFromRecords();
    void AddStart(UTNWKMissionStartAsset* Start);
    UTNWKMissionStartAsset* FindStart(FName MissionId) const;

    FTNWKRoadGraph& GetRoads() { return Roads; }
    const FTNWKRoadGraph& GetRoads() const { return Roads; }

    void SetBounds(EStoryFreeRoam Scope, const FTNWKRoamBounds& Bounds);
    /** While a mission wants the player near something. Clear with an unset FTNWKRoamBounds. */
    void SetMissionArea(const FTNWKRoamBounds& Bounds);
    /** Follows the player's own horse, for watering it and settling it. */
    void SetHorse(AActor* InHorse) { Horse = InHorse; }

    // ---- running ----

    /** Builds a frame from the player, steps, and shows the prompt, lines and pages. */
    void TickForPlayer(const ATNWKPlayerController& PlayerController, float DeltaSeconds, bool bMissionRunning, bool bCalm = true);
    void Step(const FTNWKRoamFrame& Frame);

    const TOptional<FTNWKPlayPrompt>& GetPrompt() const { return Prompt; }
    /** The activity under way, or None. */
    FName GetActiveActivity() const;
    FName GetCarrying() const { return Carrying; }
    /** While something is under way: where the player stood when it began, and will stand again. */
    bool GetStoodPlace(FVector& OutFeet, float& OutYaw) const;
    /** Ends whatever is under way and puts down whatever is carried (a mission or a scene is starting). */
    void StopActivity();

    FTNWKOnRoamEvent OnRoamEvent;

    /** The player's setting: holds as a press to start and a press to stop (DESIGN.md, do 10). */
    bool bToggleHolds = false;
    /** The player's hold time; FTNWKHoldPolicy turns it into each activity's own. */
    float PlayerHoldSeconds = 0.8f;

    // ---- missions on offer ----

    /** Exactly IStoryState::AvailableMissions, in its order, while no mission runs. */
    const TArray<FName>& GetOffers();
    /** Where free roam is closed: the mission that follows on by itself, behind a cover. None otherwise. */
    FName GetNextWhenClosed() const;

    // ---- finding the way ----

    ETNWKPlaceMemory GetMemory(FName Place) const;
    void HearOf(FName Place);
    /** Spoken directions from the road nearest the player: "Take the east road, past ..." */
    FText DirectionsTo(FName RoadNode, const FVector& From) const;
    /** "Behind you, a short walk." For the objective's support line when the player asks for it again. */
    static FText DescribeWhere(const FVector& From, const FVector& CameraForward, const FVector& To);
    /** The notebook: jobs on offer, where to find them, and places known. A paper menu, or false if one is open. */
    bool OpenNotebook(const FVector& PlayerLocation);
    void GetNotebookLines(const FVector& PlayerLocation, TArray<FText>& Out);

    // ---- time ----

    static FTNWKRestPlan PlanRest(float NowMinutes, ETNWKRestUntil Until);
    /** Behind a cover: the clock moves, days pass, the player wakes. */
    void Rest(ETNWKRestUntil Until);
    /** Days the story date actually moved: 0 at the ceiling, though the sun still rises. */
    int32 PassDays(int32 Days);

    // ---- coming back ----

    bool HasSafePoint() const { return bHasSafe; }
    const FVector& GetSafeLocation() const { return SafeLocation; }
    float GetSafeYaw() const { return SafeYaw; }
    /** Completing a mission, or anywhere the level knows is home. */
    void MarkSafe(const FVector& Location, float Yaw);
    /** Hurt or worse in free roam: covered during the fall, then the last safe place. No death is shown. */
    void ReturnToSafe();
    /** Counts a restart; true when help should be offered now (once per checkpoint). */
    bool NoteRestart(FName Mission, FName Stage);

    /** Plain words for a restart: "Back to the pass, before it came." Falls back to a line that fits anywhere. */
    static FText RestartLine(const FText& Where);
    /** False for scolding or scoring words: a lint for restart and turn-back text. */
    static bool IsKindWording(const FString& Text);

    void SaveTo(FStorySavePhysical& Physical) const;
    void LoadFrom(const FStorySavePhysical& Physical);

private:
    enum class ETarget : uint8 { None, Activity, Start };

    struct FTarget
    {
        ETarget Kind = ETarget::None;
        int32 Index = INDEX_NONE;

        bool operator==(const FTarget& Other) const { return Kind == Other.Kind && Index == Other.Index; }
        bool operator!=(const FTarget& Other) const { return !(*this == Other); }
    };

    struct FHail
    {
        int32 Times = 0;
        double NextAt = 0.0;
    };

    void Raise(FTNWKRoamEvent& Event);
    void RaiseSimple(ETNWKRoamEventKind Kind, FName Id, const FText& Text);
    void RaiseFor(ETNWKRoamEventKind Kind, const UTNWKFreeRoamActivity& Activity, int32 Count, bool bCompleted);

    void StepClock(const FTNWKRoamFrame& Frame);
    void StepPlaces(const FTNWKRoamFrame& Frame);
    void StepBounds(const FTNWKRoamFrame& Frame);
    void StepSafety(const FTNWKRoamFrame& Frame);
    void StepHails(const FTNWKRoamFrame& Frame);
    void StepActive(const FTNWKRoamFrame& Frame);
    void StepChoice(const FTNWKRoamFrame& Frame);

    FTarget Choose(const FTNWKRoamFrame& Frame) const;
    float ScoreAt(const FTNWKRoamFrame& Frame, const FVector& Where, float Range) const;
    bool CanDo(const UTNWKFreeRoamActivity& Activity, const FTNWKRoamFrame& Frame) const;
    bool ComputeInSpan(const UTNWKFreeRoamActivity& Activity) const;
    /** Offers and spans, only when the story has moved. */
    void RefreshStory();
    int32 FindActivityIndex(FName ActivityId) const;
    void Begin(int32 Index, const FTNWKRoamFrame& Frame);
    void End(bool bCompleted);
    void SayNextLine(const UTNWKFreeRoamActivity& Activity);
    void TakeOffer(FName MissionId);
    void SetPrompt(const FText& Verb, ETNWKPromptButton Button, bool bHold, float Progress);

    // Engine side (TNWKFreeRoamPresenter.cpp).
    void Present(const FTNWKRoamEvent& Event);
    void ShowLine(FName Speaker, const FText& Text, float Seconds) const;
    void ShowPage(const UTNWKFreeRoamActivity& Activity);
    void AskRest();
    void RunCovered(ETNWKCoverReason Reason, const FTNWKCoverCard& Card, TFunction<void()> Work);
    void PollCover();
    void HandleMissionEvent(const FTNWKMissionEvent& Event);
    void HandleBeat(const FStoryBeat& Beat);

    UPROPERTY(Transient)
    TArray<TObjectPtr<UTNWKFreeRoamActivity>> Activities;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UTNWKMissionStartAsset>> Starts;

    FTNWKFreeRoamHooks Hooks;
    FTNWKRoadGraph Roads;
    TArray<FTNWKRoamPlace> Places;
    FTNWKRoamBounds ScopeBounds[3];
    FTNWKRoamBounds MissionArea;
    TWeakObjectPtr<AActor> Horse;

    // What the player knows and has done. Saved.
    TMap<FName, ETNWKPlaceMemory> Memory;
    TMap<FName, int32> TimesDone;
    bool bHasSafe = false;
    FVector SafeLocation = FVector::ZeroVector;
    float SafeYaw = 0.0f;

    // The moment.
    double RoamSeconds = 0.0;
    float ScanIn = 0.0f;
    FTarget Shown;
    bool bArmed = false;
    float Held = 0.0f;
    int32 ActiveIndex = INDEX_NONE;
    float ActiveSeconds = 0.0f;
    int32 Strokes = 0;
    bool bMayWalkOff = false;
    FVector StoodAt = FVector::ZeroVector;
    float StoodYaw = 0.0f;
    FName Carrying;
    TOptional<FTNWKPlayPrompt> Prompt;
    TMap<FName, double> ReadyAt;
    TMap<FName, FHail> Hails;
    FName InsidePlace;
    float LastClock = -1.0f;
    bool bSaidTurnBack = false;
    bool bBroughtBack = false;
    bool bHasInside = false;
    FVector LastInside = FVector::ZeroVector;
    double LastSafeAt = -1.0e9;
    float CalmSeconds = 0.0f;

    TArray<FName> Offers;
    /** Beside Activities: whether each one's story span holds now. */
    TArray<bool> InSpan;
    bool bStoryStale = true;
    uint64 SeenRevision = 0;
    /** The primary button as a hold: its own state, or a press to start and a press to stop. */
    bool bWorking = false;

    FName RestartMission;
    FName RestartStage;
    int32 RestartCount = 0;

    FStoryJournalState* Journal = nullptr;
    FDelegateHandle BeatHandle;
    FDelegateHandle MissionHandle;

    // Presentation.
    FText MyVerb;
    bool bMyPrompt = false;
    bool bSafeSaved = false;
    FTNWKCoverToken CoverToken;
    TFunction<void()> CoverWork;
    TSharedPtr<FTNWKFreeRoamSave> SaveSlice;
};
