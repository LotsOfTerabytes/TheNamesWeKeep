// The Names We Keep: unofficial fan concept. The early playable: P01, P02 and C1_01 from start to finish in grey-box
// (the slice US-GPL-18 describes). This actor stages each mission stage as a short list of steps; the mission director
// (US-GPL-01) decides stages, choices, failures and completion, and is the only thing that writes story state.
// The set, the cast and the step scripts are TEMP: production missions are UTNWKMissionScriptAsset data over real sets.

#pragma once

#include "CoreMinimal.h"
#include "Cover/TNWKCoverTypes.h"
#include "GameFramework/Actor.h"
#include "Player/TNWKPlayerTypes.h"
#include "Conversation/TNWKConversationTypes.h"
#include "Opening/TNWKOpeningSave.h"
#include "TNWKOpeningDirector.generated.h"

class ATNWKGreyboxPerson;
class ATNWKGreyboxFire;
class ATNWKOpeningBlaze;
class ATNWKOpeningFight;
struct FTNWKChoiceValue;
enum class ETNWKAtmosphereWeather : uint8;
namespace TNWKGreybox { enum class EShape : uint8; }
class ATNWKGreyboxSet;
class ATNWKGreyboxWagon;
class ATNWKHorse;
class ATNWKPlayerCharacter;
class ATNWKPlayerController;
class ATNWKLocationVolume;
class UBoxComponent;
class UPointLightComponent;
class FTNWKMissionCoverAdapter;
class UTNWKAtmosphereDirector;
class UTNWKConversationDirector;
class UTNWKCoverSubsystem;
class UTNWKFocusTargetComponent;
class UTNWKGreyboxFigure;
class UTNWKOpeningSound;
class UTNWKFreeRoamDirector;
class UTNWKFrontEndSubsystem;
class UTNWKMissionDirector;
class UTNWKPlayHudSubsystem;
class UTNWKStorySubsystem;
class UTNWKSubtitleSubsystem;
struct FTNWKMissionEvent;
struct FTNWKRoamEvent;
struct FTNWKPlayerSettings;
struct FTNWKWildlifeEvent;
enum class ETNWKSettingsPage : uint8;

DECLARE_LOG_CATEGORY_EXTERN(LogTNWKOpening, Log, All);

/** What an automated playthrough should do now. The player's own input is never routed through this. */
struct FTNWKOpeningGoal
{
    TOptional<FVector> MoveTo;
    float StopWithin = 70.0f;
    /** Hold the primary button (true for as long as it is wanted), or tap it. */
    bool bHoldPrimary = false;
    bool bTapPrimary = false;
    bool bTapMount = false;
    /** Fighting: what to look at, and what to press while looking at it. */
    TOptional<FVector> LookAt;
    bool bAim = false;
    bool bTapFire = false;
    bool bTapHands = false;
    bool bTapWarn = false;
    bool bTapAdjust = false;
};

/** One beat of play. Begin runs once; Tick runs until it returns true. */
struct FTNWKOpeningStep
{
    /** Shown when the step begins; empty keeps the current line. */
    FText Objective;
    TFunction<void()> Begin;
    TFunction<bool(float)> Tick;
    /** Runs while the screen is covered (a cover step). Every other step waits for the reveal. */
    bool bUnderCover = false;
};

/** Something to use: a place, a plain verb, and a hold if the act takes effort. */
struct FTNWKOpeningTarget
{
    FVector Location = FVector::ZeroVector;
    FText Verb;
    float HoldSeconds = 0.0f;
    float Range = 210.0f;
    /** Something that may move: Location is then a place on it, and the arrow goes where it goes. */
    TWeakObjectPtr<const AActor> On;
    /** How far above the place the arrow points. */
    double ArrowAbove = 60.0;

    FVector Place() const { return On.IsValid() ? On->GetActorTransform().TransformPosition(Location) : Location; }
};

UCLASS(NotBlueprintable)
class ATNWKOpeningDirector : public AActor
{
    GENERATED_BODY()

public:
    ATNWKOpeningDirector();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Tick(float DeltaSeconds) override;

    void OpenTitle();
    /** The controls page, over the title or the pause menu; Back returns to it. */
    void OpenControls(TFunction<void()> Back);
    void OpenSettings(TFunction<void()> Back);
    void OpenSettings(TFunction<void()> Back, ETNWKSettingsPage Page);
    /** The settings this level's own things answer to; UTNWKPlayerOptionsSubsystem does the input and the camera. */
    void ApplySettings(const FTNWKPlayerSettings& Settings);
    void StartNewGame();
    /** Loads the newest save that loads and goes on from it, saying so if a newer one would not. False if none did. */
    bool ContinueGame();
#if !UE_BUILD_SHIPPING
    /** Tests: begin in Mercy as if Completed had just been finished. */
    void DebugStartAfter(FName Completed);
    /** Tests and look-round shots: a free day, standing (or riding) anywhere in the valley. */
    void DebugFreeDay(FName Completed);
    void DebugPlace(const FVector2D& At, float Yaw);
    /** Tests: begin a mission as if the one before it had just been finished. */
    void DebugStartMission(FName Mission);
    /** Tests: the pause page. */
    void DebugPause() { OpenPause(); }
    /** Tests: into the saddle at once. */
    void DebugMount() { SitInSaddle(); }
    void DebugTalk(const TArray<FName>& Lines) { Talk(Lines); }
    /** Tests: the 1891 memory by itself. It ends where it would hand back to Mercy. */
    void DebugMemory();
    bool IsMemoryOver() const { return bMemoryOver; }
    /** Tests: who Amos is passing the time with, and how many conversations he has had. */
    FName GetChatWith() const { return ChatWith; }
    int32 GetTalksHeard() const { return TalksHeard.Num(); }
    FString DebugTalkState(FName With) const;
    static TArrayView<const FName> GetPlayableMissions() { return PlayableMissions(); }
    bool HasDone(FName Mission) const { return IsDone(Mission); }
    static bool IsMissionDraft(FName Mission) { return IsDraft(Mission); }
    const ATNWKGreyboxPerson* DebugPerson(FName Id) const { return Person(Id); }
#endif

    /** Automated playthrough: Option picks the first or second answer to every choice; bFailCoach lets the first coach go. */
    void SetAutoPlay(int32 Option, bool bInFailCoach);
    const FTNWKOpeningGoal& GetGoal() const { return Goal; }
    bool IsAtEnd() const { return bAtEnd; }
    bool IsRoaming() const { return bRoaming; }
    ATNWKHorse* GetHorse() const { return Horse; }
    ATNWKOpeningFight* GetFight() const { return Fight; }
    int32 GetRestarts() const { return Restarts; }
    /** Anything that went wrong: a refused start, a missing line. Empty after a clean run. */
    const TArray<FString>& GetProblems() const { return Problems; }
    /** Every stage reached, in order: "P01.carry" ... */
    const TArray<FString>& GetStagesReached() const { return StagesReached; }
    FString Describe() const;
    /** Names and target marks, drawn on the canvas so they read in any light. */
    void DrawLabels(class AHUD& Screen, float ScreenHeight) const;

    /** The one slot the first builds saved to. Now autosaves rotate, and automated runs have a folder of their own (FStorySaveFolder). */
    const TCHAR* SaveSlot() const;
    bool HasSave() const;
    ETNWKOpeningPhase GetPhase() const { return PlayPhase; }
    /** Why this is no moment to save, or null. */
    const TCHAR* WhyNotSave() const;
    FTNWKOpeningPlace WhereNow() const;

private:
    friend class FTNWKOpeningSaves;
    friend class ATNWKOpeningFight;

    // ---- keeping the player's place (TNWKOpeningSave.cpp) ----
    void SetupSaves();
    void EndSaves();
    void KeepPlace(EStoryAutosaveReason Reason);
    void HandleSaved(const FString& Slot, bool bOk, const FString& Error);
    /** One plain page with one button. */
    void Tell(const FText& Title, const FText& Line, const FText& Button, TFunction<void()> Then);
    /** New game, asking first if there is a save it would write over. */
    void AskNewGame();
    /** Picks play up from the save just loaded, behind the title's cover. */
    void GoOn();
    void GoOnWithMission(FName Mission);
    void GoOnWithDay(FName Completed);
    void SitInSaddle();
    void GetOffAtOnce();

    // ---- setup (TNWKOpeningDirector.cpp) ----
    bool BindServices();
    void RegisterScripts();
    void DressLevel();
    void AddPerson(FName Id, const FText& Name, const FLinearColor& Coat, bool bHat, bool bSkirt, float HeightScale = 1.0f, const FString& Art = FString());

    // ---- sets (TNWKOpeningSets.cpp) ----
    void BuildSets();

    // ---- flow ----
    void HandleMissionEvent(const FTNWKMissionEvent& Event);
    void StageReached(FName Mission, FName Stage);
    void RequestMission(FName Mission);
    /** What happens between missions, in Mercy. */
    void PlayInterlude(FName Completed, bool bFromSave);
    void ShowEnd();
    void OpenPause();
    void ShowObjectiveAgain();
    /** Pause, map, notebook, whistle and objective, on whatever keys the player has given them. */
    void HandleButtons();
    /** True while a held verb is going on: the button is down, or with one-press holds, between two presses. */
    bool IsWorking(bool& bWorking) const;
    float HoldTime(float Seconds) const;
    /** Keeps the current cover up until the world around the player has streamed in. */
    void HoldForStreaming(TFunction<void()> Release);
    static void CaptureSkyAtOnce(bool bAtOnce);
    void CutAfterCover(UWorld* World, ELevelTick TickType, float DeltaSeconds);
    void HoldTitleCover();
    void ReleaseTitleCover();
    FTNWKCoverCard CardFor(FName Reason) const;
    void Problem(const FString& What);

    void ClearSteps();
    void Add(FTNWKOpeningStep&& Step) { Steps.Add(MoveTemp(Step)); }
    void TickSteps(float DeltaSeconds);
    void UpdateControl();
    void KeepMouse(float DeltaSeconds);
    void CheckSpeakerSeen(float DeltaSeconds);
    void UpdateSound(float DeltaSeconds);
    /** At table: turns the view towards whoever is talking, unless the player is looking round for themself. */
    void LookToSpeaker(float DeltaSeconds);
    /** The camera starts again behind Amos, facing the way he does. */
    void FaceCamera();

    // ---- the days between missions (TNWKOpeningRoam.cpp) ----
    void SetupRoam();
    void EndRoam();
    void HandleRoamEvent(const FTNWKRoamEvent& Event);
    void StageDay();
    void AddFreeDay(FName Completed);
    /** Where the next mission is taken up, whenever the player likes. */
    void AddSetOut(FName Completed);
    /** What follows once the day has begun: what there is to set out on, if anything. */
    void AddAfterMorning(FName Completed);
    void AddNotice(FName Mission, FName Completed);
    /** P02's content notice. The answer comes once; the token is as FTNWKOnNoticeAnswered says. */
    void ShowContentNotice(FName Mission, TFunction<void(bool bGo, FTNWKCoverToken Token)> Answered);
    void StopRoaming();
    void TickRoam(float DeltaSeconds);
    void OpenNotebook();

    // ---- small talk (TNWKOpeningTalk.cpp) ----
    struct FSmallTalk
    {
        FName With;
        /** The mission it opens after; none for what they say when nothing is new. */
        FName After;
        /** Who is asking: amos, or nell in 1910. */
        FName As = TEXT("amos");
        TArray<FName> Lines;
    };
    void SetupSmallTalk();
    const FSmallTalk* NextTalk(FName With) const;
    bool IsStoryTalking() const;
    bool StartChat(FName With);
    void EndChat();
    /** True while a talk prompt is up. */
    bool TickChat(float DeltaSeconds);
    FText ChatVerb(FName With) const;
    void ClearChatPrompt();
    TArray<FSmallTalk> SmallTalks;
    /** By their first line. Saved. */
    TSet<FName> TalksHeard;
    UPROPERTY(Transient)
    TMap<FName, TObjectPtr<UTNWKFocusTargetComponent>> Ears;
    FTNWKConversationHandle ChatHandle;
    FName ChatWith;
    /** People the day's own step is about: that step does the talking. */
    TSet<FName> ChatHeldBy;
    float ChatRest = 0.0f;
    float ChatFor = 0.0f;
    /** Whose talk prompt is up, if this put it there. */
    FName ChatPrompted;

    // ---- what lives and sounds in the valley (TNWKOpeningWorld.cpp) ----
    void SetupLiving();
    void EndLiving();
    void TickLiving(float DeltaSeconds);
    void HandleWildlife(const FTNWKWildlifeEvent& Event);
    /** Calls the horse, on a free day. */
    void Whistle();
    void OpenMap();
    void OpenPaper(bool bMap);
    bool IsReading() const;
    /** Lamps, fire and indoor light for the hour. */
    void DressForHour(int32 Hour);

    // ---- steps ----
    FTNWKOpeningStep Do(TFunction<void()> Work);
    FTNWKOpeningStep Wait(float Seconds);
    FTNWKOpeningStep Until(const FText& Objective, TFunction<bool(float)> Done);
    FTNWKOpeningStep Say(TArray<FName> Lines);
    FTNWKOpeningStep GoTo(const FText& Objective, const FVector& Location, float Radius);
    FTNWKOpeningStep Use(const FText& Objective, const FVector& Location, const FText& Verb, float HoldSeconds = 0.0f, float Range = 210.0f);
    /** The same, on a thing that can move: Where is a place on it. */
    FTNWKOpeningStep UseOn(const FText& Objective, const AActor* On, const FVector& Where, const FText& Verb, float Range, double ArrowAbove);
    FTNWKOpeningStep UseOneOf(const FText& Objective, TArray<FTNWKOpeningTarget> Targets, TFunction<void(int32)> OnUsed);
    /** Amos and the camera turn to face a place, once, at a person's pace. */
    FTNWKOpeningStep TurnTo(const FVector& Where);
    FTNWKOpeningStep Slide(AActor* What, const FTransform& To, float Seconds);
    FTNWKOpeningStep Cover(const FTNWKCoverCard& Card, TFunction<void()> Work);
    FTNWKOpeningStep MountUp(const FText& Objective);
    FTNWKOpeningStep GetDown(const FText& Objective);
    /** Two spoken options on the dialogue choice panel. */
    FTNWKOpeningStep Choose(TArray<FText> Options, TFunction<void(int32)> OnChosen);

    // ---- missions (TNWKOpeningMissions.cpp) ----
    void BuildP01(FName Stage);
    void BuildP02(FName Stage);
    void BuildC1_01(FName Stage);

    // ---- the whole story (TNWKOpeningStory.cpp): see docs/MISSION_SCRIPTING.md ----
    /** One required mission as this build plays it. Stages, choices' options, dates and effects stay in the record. */
    struct FStoryMission
    {
        FName Id;
        void (ATNWKOpeningDirector::*Build)(FName Stage) = nullptr;
        FText Title;
        /** The card's second line: where and when. */
        FText When;
        /** Set on a chapter's first mission: "Chapter Two", and its name. */
        FText Number;
        FText Chapter;
        /** Who offers it on a free day, and Amos's (or Nell's) answer that sets out. */
        FName Giver;
        FText Ready;
        /** What the day says when this is the next thing to do. */
        FText DayLine;
        /** With no giver: a place to go and a verb there. */
        FVector GiverAt = FVector::ZeroVector;
        /** Each choice flag the record has, and the stage whose steps commit it. */
        TArray<TPair<FName, FName>> Choices;
        /** Shown and answered before it starts, when set (P02, C5_04). */
        FText Notice;
    };
    static const TArray<FStoryMission>& StoryMissions();
    static const FStoryMission* FindStoryMission(FName Id);
    static void ChapterOneMissions(TArray<FStoryMission>& Out);
    static void ChapterTwoMissions(TArray<FStoryMission>& Out);
    static void ChapterThreeMissions(TArray<FStoryMission>& Out);
    static void ChapterFourMissions(TArray<FStoryMission>& Out);
    static void ChapterFiveMissions(TArray<FStoryMission>& Out);
    static void ChapterSixMissions(TArray<FStoryMission>& Out);
    static void EpilogueMissions(TArray<FStoryMission>& Out);
    void BuildC2_01(FName Stage);
    void BuildC2_02(FName Stage);
    void BuildC2_03(FName Stage);
    void BuildC2_04(FName Stage);
    void BuildC2_05(FName Stage);
    void BuildC3_01(FName Stage);
    void BuildC3_02(FName Stage);
    void BuildC3_03(FName Stage);
    void BuildC3_04(FName Stage);
    void BuildC3_05(FName Stage);
    void BuildC4_01(FName Stage);
    void BuildC4_02(FName Stage);
    void BuildC4_03(FName Stage);
    void BuildC4_04(FName Stage);
    void BuildC4_05(FName Stage);
    void BuildC5_01(FName Stage);
    void BuildC5_02(FName Stage);
    void BuildC5_03(FName Stage);
    void BuildC5_04(FName Stage);
    void BuildC5_05(FName Stage);
    void BuildC6_01(FName Stage);
    void BuildC6_02(FName Stage);
    void BuildC6_03(FName Stage);
    void BuildC6_04(FName Stage);
    void BuildC6_05(FName Stage);
    void BuildE01(FName Stage);
    void BuildE02(FName Stage);
    void BuildE03(FName Stage);
    void BuildE04(FName Stage);
    /** Places, things and people a chapter adds: once, as the level opens. */
    void BuildSetsC2();
    void BuildSetsC3();
    void BuildSetsC4();
    void BuildSetsC5();
    void BuildSetsC6();
    void BuildSetsE();
    /** A chapter's things as the story has left them. Runs under every cover that stages Mercy: show and hide only. */
    void DressC2();
    void DressC3();
    void DressC4();
    void DressC5();
    void DressC6();
    void DressE();
    /** A mission nobody has staged yet: its choices take their first option and it says so. */
    void BuildUnstaged(FName Mission, FName Stage);
    bool IsDone(FName Mission) const;
    /** A recorded choice or outcome, as text: "returned", "true", or "undefined". */
    FString FlagOf(FName Flag) const;
    /** Whether somebody spends free days in Mercy now. */
    bool IsAround(FName Who) const;
    /** 1910: everybody seven years on. */
    bool IsEpilogue() const;
    /** Who the player is: amos or nell. */
    void SetLead(FName Who);
    FName Lead = TEXT("amos");
    UPROPERTY(Transient)
    TMap<FName, TObjectPtr<UTNWKGreyboxFigure>> LeadFigures;

    // Things by name, so a chapter needs no members of its own.
    ATNWKGreyboxSet* MakeThing(FName Id, const FVector& At, float Yaw, TNWKGreybox::EShape Shape, const FVector& Size, const FLinearColor& Colour, const TCHAR* Mesh, bool bSolid = false);
    ATNWKGreyboxSet* Thing(FName Id);
    void ShowThing(FName Id, bool bShow);
    void PlaceThing(FName Id, const FVector& At, float Yaw = 0.0f);
    /** A closed room: floor, walls, ceiling, daylight or a lamp. Inner is its inside size. Its door is in the -y wall. */
    ATNWKGreyboxSet* MakeRoom(FName Id, const FVector& At, const FVector& Inner, const TCHAR* Mesh, bool bLamp = false);
    /** Open ground of its own at X = 300000 (or X = -300000 for bare night ground), with a road along +Y, scrub, trees and hills. */
    ATNWKGreyboxSet* MakeGround(FName Id, const FVector& Centre, double Length, int32 Seed, double HillsRadius = 30000.0);
    ATNWKGreyboxWagon* MakeWagon(FName Id, const FVector& At, float Yaw);
    ATNWKGreyboxWagon* OtherWagon(FName Id);
    UPROPERTY(Transient)
    TMap<FName, TObjectPtr<ATNWKGreyboxSet>> Things;
    UPROPERTY(Transient)
    TMap<FName, TObjectPtr<ATNWKGreyboxWagon>> Wagons;

    /** SetTime with the sky's weather, and how wet or white the ground is (0 to 1). */
    void SetSky(int32 Hour, int32 Minute, ETNWKAtmosphereWeather Sky, float Wet = 0.0f, float Snow = 0.0f);
    /** Somebody lifted in Amos's arms, and set down. */
    FTNWKOpeningStep LiftPerson(FName Who);
    FTNWKOpeningStep SetPersonDown(FName Who, const FVector& At, float Yaw);
    /** Somebody walks to a place; the step ends when they are there, or after Patience seconds. */
    FTNWKOpeningStep WaitFor(FName Who, const FVector& At, float Speed = 150.0f, float Patience = 14.0f);
    /** Until the player has looked at it, or walked on. */
    FTNWKOpeningStep TurnToPerson(FName Who);
    void ShowCredits();
    /** This stage lets Amos draw. Off again when the stage's steps are cleared. */
    bool bGunAllowed = false;
    /** No autosaves while a stage is in the middle of something. Off again with its steps. */
    bool bHoldSaves = false;

    // ---- the rest of Chapter One (TNWKOpeningChapterOne.cpp) ----
    /** Every mission this build plays, in the order a chapter tells them. */
    static TArrayView<const FName> PlayableMissions();
    void BuildC1_02(FName Stage);
    void BuildC1_03(FName Stage);
    void BuildC1_04(FName Stage);
    void BuildC1_05(FName Stage);
    void BuildChapterSets();
    void ShowChapterThings();
    /** Missions whose turn has come: everything before them is done. */
    TArray<FName> OpenMissions() const;
    static bool IsDraft(FName Mission);
    void AddOffers(FName Completed);
    void PassErrandDays();
    /** Into Amos's arms, and out of them: onto On (At is then a place on it), or the ground. */
    FTNWKOpeningStep TakeUp(ATNWKGreyboxSet* What, const FVector& Held);
    FTNWKOpeningStep PutDown(ATNWKGreyboxSet* What, AActor* On, const FVector& At, float Yaw = 0.0f);
    ATNWKGreyboxPerson* ShowPerson(FName Who, const FVector& At, float Yaw);
    void Commit(FName Flag, const FTNWKChoiceValue& Value);
    FTNWKOpeningStep CarryTable(const FText& Objective, const FVector& Destination, float Radius);
    FTNWKOpeningStep RideTo(const FText& Objective, const FVector& Destination, float Radius, TArray<FName> Lines);
    FTNWKOpeningStep Scuffle(const FText& Objective);
    FTNWKOpeningStep StopCoachAtTree();
    FTNWKOpeningStep StopCoachOnTheBend();
    void StageMercy(bool bDoorOff, bool bTableInside);
    void SeatSupper(bool bPlayerToo);
    /** Black Creek with nothing burning and nobody carried, however it was left. */
    void QuietBlackCreek();
    void UpdateWagonEscort(double StopY);

    /** The combat kit in play (TNWKOpeningFight.cpp). */
    UPROPERTY(Transient)
    TObjectPtr<ATNWKOpeningFight> Fight;

    // ---- helpers ----
    ATNWKGreyboxPerson* Person(FName Id) const;
    ATNWKPlayerCharacter* Player() const;
    ATNWKPlayerController* Controller() const;
    ATNWKHorse* PlayerHorse() const { return Horse; }
    const FTNWKPlayerInputFrame& Input() const;
    /** The player, or the horse they are on. */
    FVector PlayerLocation() const;
    void PlacePlayer(const FVector& Location, float Yaw);
    void SeatPlayer(const FVector& Location, float Yaw, float SeatHeight = 46.0f);
    void StandPlayer(const FVector& Location, float Yaw);
    void PlaceHorse(const FVector& Location, float Yaw);
    void SetTime(int32 Hour, int32 Minute);
    /** Moves two of the crew out to the yard's fire for the evening after Completed. */
    void SeatFireside(FName Completed);
    FTNWKConversationHandle Talk(const TArray<FName>& Lines);
    bool IsTalking(const FTNWKConversationHandle& Handle) const;
    void HandleLineStarted(const FTNWKLineEvent& Event);
    void HandleLineEnded(const FTNWKLineEvent& Event);
    void Caption(const FText& Text, float Seconds);
    void ShowMarker(int32 Index, const FVector& Location);
    void HideMarkers();
    /** Sets the automated goal: straight there, or through the door first. */
    void SetGoal(const FVector& Target, float StopWithin);
    /** Waypoint through the reading-room door when the target is on the other side of the wall. */
    FVector RouteTo(const FVector& From, const FVector& Target) const;
    ATNWKGreyboxSet* NewSet(const FVector& Origin, float Yaw = 0.0f);

    // ---- services ----
    TWeakObjectPtr<UTNWKStorySubsystem> Story;
    TWeakObjectPtr<UTNWKMissionDirector> Missions;
    TWeakObjectPtr<UTNWKCoverSubsystem> CoverApi;
    TWeakObjectPtr<UTNWKPlayHudSubsystem> Hud;
    TWeakObjectPtr<UTNWKFrontEndSubsystem> FrontEnd;
    TWeakObjectPtr<UTNWKSubtitleSubsystem> Subtitles;
    TWeakObjectPtr<UTNWKConversationDirector> Conversations;
    TWeakObjectPtr<UTNWKAtmosphereDirector> Atmosphere;
    TSharedPtr<FTNWKMissionCoverAdapter> CoverAdapter;

    // ---- the grey-box world ----
    UPROPERTY(Transient)
    TMap<FName, TObjectPtr<ATNWKGreyboxPerson>> People;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UTNWKFocusTargetComponent>> LiveTargets;
    UPROPERTY(Transient)
    TObjectPtr<UTNWKGreyboxFigure> PlayerFigure;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKHorse> Horse;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxWagon> Wagon;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxWagon> Coach;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxSet> Table;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxSet> SupperThings;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxSet> Door;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxSet> CalendarMark;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxSet> Lamp;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKLocationVolume> LampRoom;
    UPROPERTY(Transient)
    TObjectPtr<UPointLightComponent> LampGlow;
    /** Solid when it stands; let go while it is carried. */
    UPROPERTY(Transient)
    TObjectPtr<UBoxComponent> TableBlock;
    /** Daylight that finds its way into the reading room by the door and the gaps, now that it has a roof. */
    UPROPERTY(Transient)
    TObjectPtr<UPointLightComponent> DayGlow;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxFire> Fire;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxSet> NightLamps;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKOpeningBlaze> Blaze;
    /** The girl of ten, in Amos's arms at the end of the memory. Never seen otherwise. */
    UPROPERTY(Transient)
    TObjectPtr<UTNWKGreyboxFigure> Girl;
    /** The evenings whose talk by the fire has been heard: staying in Mercy does not repeat it. Saved. */
    TSet<FName> FiresidesHeard;
    /** Missions whose content notice this player has answered. Saved. */
    TSet<FName> NoticesGiven;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxSet> PressFrame;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxSet> PressWhole;
    UPROPERTY(Transient)
    TArray<TObjectPtr<ATNWKGreyboxSet>> PressPieces;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxSet> TypeCase;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxSet> Sheet;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxSet> Tub;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxSet> Trunk;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxSet> OneChair;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxSet> Log;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxSet> Sack;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxSet> Bar;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxSet> Tree;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxSet> Strongbox;
    UPROPERTY(Transient)
    TObjectPtr<UTNWKOpeningSound> Sound;
    TArray<FVector> Markers;
    TSet<TWeakObjectPtr<AActor>> Dressed;
    bool bRoomDressed = false;

    TWeakObjectPtr<UTNWKFreeRoamDirector> Roam;
    FDelegateHandle RoamHandle;
    bool bRoaming = false;
    bool bHorseHeld = false;
    bool bWasRiding = false;
    float LivingIn = 0.0f;
    bool bMemoryOver = false;
    int32 DressedHour = -1;
    TArray<int32> DayStops;
    TArray<float> DayWaits;

    // ---- running state ----
    TSharedPtr<FTNWKOpeningSaves> Keeper;
    ETNWKOpeningPhase PlayPhase = ETNWKOpeningPhase::None;
    FTNWKConversationHandle LatestTalk;
    bool bScuffling = false;
    /** The stage about to be entered was entered before: a restart, or a save picked up. */
    bool bStageAgain = false;
    TArray<FTNWKOpeningStep> Steps;
    int32 StepIndex = 0;
    bool bStepBegun = false;
    /** Bumped whenever Steps is replaced, so a step that replaced the list ends the loop. */
    int32 StepsSerial = 0;
    TFunction<void(float)> Escort;
    TFunction<void()> AfterSteps;
    FName RunningMission;
    FName RunningStage;
    FName PendingMission;
    FTNWKCoverToken TitleCover;
    FTNWKCoverToken StepCover;
    int32 CutFrames = 0;
    FDelegateHandle CutHandle;
    FTNWKOpeningGoal Goal;

    bool bHasControl = true;
    bool bCameraStale = false;
    bool bPlayerSeated = false;
    bool bMotionChanged = false;
    bool bCarrying = false;
    bool bAtEnd = false;
    bool bTreeDown = false;
    float TableYaw = 90.0f;
    float DressIn = 0.0f;
    float CaptureIn = 0.0f;
    /** Who began a line, and when to look whether the camera can see them. */
    FName HeardFrom;
    FName HeardLine;
    float LookFor = 0.0f;
    float SinceLook = 0.0f;
    float BellIn = 0.0f;
    TFunction<void()> StreamingDone;
    float StreamingFor = 0.0f;
    int32 AutoOption = INDEX_NONE;
    bool bFailCoach = false;
    int32 Restarts = 0;
    TArray<FString> Problems;
    TArray<FString> StagesReached;

    friend struct FTNWKOpeningPlaces;
};
