// The Names We Keep: unofficial fan concept. Everything people say that no mission asked for (US-AUD-04).
#pragma once

#include "Barks/TNWKBarkScheduler.h"
#include "Barks/TNWKBarkTypes.h"
#include "Barks/TNWKConversationFocus.h"
#include "Barks/TNWKRidingTalk.h"
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "TNWKTalkDirector.generated.h"

class ITNWKLineStoryView;
class UTNWKConversationDirector;
class UTNWKLineDatabase;

/** A gesture the speaker has a hand free for (DLG-07). `Hint` is the line's own; an empty one is never sent. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FTNWKOnTalkGesture, FName /*Speaker*/, FName /*Hint*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnTalkFocusChanged, FTNWKConversationHandle /*Focus*/);

/**
 * Greetings, remarks, reactions, talk between riders, and which of several conversations is in focus. Every line
 * still goes through the one conversation director (D-CH-05); this only decides what to ask it for.
 *
 *     UTNWKTalkDirector* Talk = UTNWKTalkDirector::Get(World);
 *     Talk->SetLines(LineDatabase, StoryView);   // beside the conversation director's SetLineDatabase
 *     Talk->AddResident(TEXT("tom"));             // anyone registered as a participant
 *     Talk->SetRide(Ride);                        // each frame two people ride together; ClearRide() after
 *     Talk->React(TEXT("amos"), TNWKBarkEvents::WontFit());
 *
 * It speaks only lines in the database, only when the story allows them, and never across a conversation.
 * Budget: 0.255 ms of game thread, measured under `stat TNWK`; it works at 10 Hz.
 */
UCLASS()
class TNWKAUDIO_API UTNWKTalkDirector final : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    /** Null outside game and PIE worlds. */
    static UTNWKTalkDirector* Get(const UObject* WorldContextObject);

    /** Both must outlive this world or be cleared with nulls first. Until this is called nobody says anything. */
    void SetLines(const UTNWKLineDatabase* Database, const ITNWKLineStoryView* Story);

    /** Whoever the player is: `amos`, then `nell`. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Talk")
    void SetPlayer(FName Participant) { Player = Participant; }

    /** The mission running now, or None. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Talk")
    void SetMission(FName Mission) { RunningMission = Mission; }

    /** Somebody who may greet the player and make remarks. They must be a registered participant to be heard. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Talk")
    void AddResident(FName Participant) { Residents.AddUnique(Participant); }

    UFUNCTION(BlueprintCallable, Category = "TNWK|Talk")
    void RemoveResident(FName Participant);

    /** Off while a scene or a mission stage wants the yard to itself. Reactions and riding talk stop too. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Talk")
    void SetQuiet(bool bInQuiet) { bQuiet = bInQuiet; }

    /** Something happened that Speaker may remark on, now or not at all. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Talk")
    void React(FName Speaker, FName Event);

    /** Two people are travelling together. They begin to talk when they have ridden side by side for a little while. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Talk")
    void SetRide(const FTNWKRideState& InRide);

    /** They have got down, or parted for good. A talk under way ends at the next phrase. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Talk")
    void ClearRide();

    /** Also hold somebody else's riding conversation (a mission's own) at a gallop or a hazard. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Talk")
    void AdoptRideTalk(FTNWKConversationHandle Handle) { RideTalk = Handle; }

    /** From the interactable's carrier slots: hands on a handle make no gestures. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Talk")
    void SetHandsBusy(FName Speaker, bool bLeft, bool bRight);

    /** `ui-ux`: whether this conversation's subtitles are in focus or behind. */
    ETNWKSubtitleChannel GetChannel(FTNWKConversationHandle Handle) const { return Focus.GetChannel(Handle); }
    FTNWKConversationHandle GetFocus() const { return Focus.GetFocus(); }

    /** Optional data; replaces the rows in code. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Talk")
    void ApplyBarkSet(const UTNWKBarkSet* Set);

    /** What has been said, for the save. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Talk")
    FTNWKTalkMemory GetMemory() const;

    UFUNCTION(BlueprintCallable, Category = "TNWK|Talk")
    void SetMemory(const FTNWKTalkMemory& Memory);

    /** True if a gesture hint can be made with the hands that are free. `..._left`, `..._right`, `..._both`; any other name needs none. */
    static bool CanGesture(FName Hint, bool bLeftBusy, bool bRightBusy);

    FTNWKOnTalkGesture OnGesture;
    FTNWKOnTalkFocusChanged OnFocusChanged;

    // USubsystem
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // FTickableGameObject
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    /** A conversation with somebody speaking in it now. */
    struct FSpeaking
    {
        FTNWKConversationHandle Handle;
        FName Speaker;
        FName LineId;
        FVector Location = FVector::ZeroVector;
        bool bHasLocation = false;
        bool bSounding = false;
        /** The mix last given to this line's voice. */
        bool bBehind = false;
    };
    struct FHands
    {
        FName Speaker;
        bool bLeft = false;
        bool bRight = false;
    };

    void HandleLineStarted(const FTNWKLineEvent& Event);
    void HandleLineEnded(const FTNWKLineEvent& Event);
    void HandleConversationEnded(const FTNWKConversationEndEvent& Event);

    void UpdateResidents(float DeltaSeconds);
    void UpdateBarks(float DeltaSeconds);
    void UpdateRide(float DeltaSeconds);
    void UpdateFocus(float DeltaSeconds);
    void Mix(FSpeaking& Voice, bool bBehind) const;

    bool HasLine(FName LineId) const;
    bool IsComplete(FName Mission) const;
    bool IsAllowed(const FTNWKBarkLine& Line) const;
    /** True while anything more important than a passing remark is live. */
    bool IsConversationLive() const;
    bool SayBark(const FTNWKBarkLine& Line);

    TWeakObjectPtr<UTNWKConversationDirector> Conversations;
    TWeakObjectPtr<const UTNWKLineDatabase> Lines;
    const ITNWKLineStoryView* StoryView = nullptr;

    FTNWKBarkScheduler Barks;
    FTNWKRidingTalk Riding;
    FTNWKConversationFocus Focus;

    TArray<FTNWKRideTalk> RideTalks;
    TArray<FName> RideTalksHeard;
    TArray<FName> Residents;
    TArray<FSpeaking, TInlineAllocator<8>> Speaking;
    TArray<FHands, TInlineAllocator<8>> Hands;

    FTNWKRideState Ride;
    FTNWKConversationHandle RideTalk;
    FName Player = FName(TEXT("amos"));
    FName RunningMission;
    float SinceStep = 0.f;
    bool bRiding = false;
    bool bQuiet = false;
};
