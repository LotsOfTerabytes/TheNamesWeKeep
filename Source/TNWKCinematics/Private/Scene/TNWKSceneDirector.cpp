// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01).

#include "Scene/TNWKSceneDirector.h"

#include "Components/SkinnedMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "LevelSequence.h"
#include "Scene/TNWKSceneAsset.h"
#include "Scene/TNWKSceneContractAdapters.h"
#include "Scene/TNWKSceneLimits.h"
#include "Scene/TNWKSceneLog.h"
#include "Scene/TNWKScenePrestreamer.h"
#include "Scene/TNWKSceneSequencerAdaptor.h"

namespace
{
    const FName LineGateHold(TEXT("LineGate"));
    const FName CoverHold(TEXT("Cover"));
    const FName DefaultPauseReason(TEXT("Player"));

    /**
     * Seen scenes for this session only. Stub: the profile-level record (persisted per Windows profile, outside the
     * save journal) belongs to the front end and settings work; it plugs in through SetSeenRecord.
     */
    class FTNWKSessionSeenRecord final : public ITNWKSceneSeenRecord
    {
    public:
        virtual bool HasSeenScene(FName SceneId) const override { return Seen.Contains(SceneId); }
        virtual void MarkSceneSeen(FName SceneId) override { Seen.Add(SceneId); }

    private:
        TSet<FName> Seen;
    };
}

UTNWKSceneDirector::UTNWKSceneDirector()
{
}

UTNWKSceneDirector* UTNWKSceneDirector::Get(const UObject* WorldContext)
{
    UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return World ? World->GetSubsystem<UTNWKSceneDirector>() : nullptr;
}

bool UTNWKSceneDirector::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTNWKSceneDirector::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Prestreamer = NewObject<UTNWKScenePrestreamer>(this, TEXT("ScenePrestreamer"));
    SeenRecord = MakeShared<FTNWKSessionSeenRecord>();
}

void UTNWKSceneDirector::Deinitialize()
{
    if (Phase != ETNWKScenePhase::Idle)
    {
        EndActiveScene(ETNWKSceneEndReason::WorldEnded);
    }
    if (Prestreamer)
    {
        Prestreamer->ReleaseAll();
    }
    ArmedScenes.Reset();
    FallbackCastSource.Reset();
    Super::Deinitialize();
}

TStatId UTNWKSceneDirector::GetStatId() const
{
    return GET_STATID(STAT_TNWKSceneDirectorTick);
}

bool UTNWKSceneDirector::IsTickable() const
{
    return Phase != ETNWKScenePhase::Idle;
}

void UTNWKSceneDirector::Tick(float DeltaTime)
{
    switch (Phase)
    {
    case ETNWKScenePhase::WaitingForPrestream:
    case ETNWKScenePhase::WaitingForCover:
        AdvanceWaiting();
        break;
    case ETNWKScenePhase::Playing:
        UpdatePlaying();
        break;
    default:
        break;
    }
}

double UTNWKSceneDirector::NowSeconds() const
{
    const UWorld* World = GetWorld();
    return World ? World->GetRealTimeSeconds() : FPlatformTime::Seconds();
}

// ---------------------------------------------------------------------------------------------------------------------
// Arm and play

bool UTNWKSceneDirector::ArmScene(const UTNWKSceneAsset* Scene)
{
    if (!Scene || Scene->SceneId.IsNone())
    {
        UE_LOG(LogTNWKScene, Warning, TEXT("ArmScene: no scene, or the scene has no SceneId."));
        return false;
    }
    UTNWKSceneAsset* Mutable = const_cast<UTNWKSceneAsset*>(Scene);
    ArmedScenes.Add(Scene->SceneId, Mutable);
    if (Prestreamer)
    {
        Prestreamer->Begin(*Scene);
    }
    return true;
}

void UTNWKSceneDirector::DisarmScene(FName SceneId)
{
    if (ActiveScene && ActiveScene->SceneId == SceneId)
    {
        return;
    }
    ArmedScenes.Remove(SceneId);
    if (Prestreamer)
    {
        Prestreamer->Release(SceneId);
    }
}

bool UTNWKSceneDirector::IsSceneReady(FName SceneId) const
{
    return ArmedScenes.Contains(SceneId) && Prestreamer && Prestreamer->IsComplete(SceneId);
}

bool UTNWKSceneDirector::PlayScene(FName SceneId)
{
    const TObjectPtr<UTNWKSceneAsset>* Found = ArmedScenes.Find(SceneId);
    if (Found && *Found && (*Found)->CoverPolicy == ETNWKSceneCoverPolicy::StartsBehindCover)
    {
        UE_LOG(LogTNWKScene, Warning, TEXT("%s starts behind cover; use PlaySceneBehindCover so its dressing swaps first."),
            *SceneId.ToString());
    }
    return BeginPlayRequest(SceneId, nullptr);
}

bool UTNWKSceneDirector::PlaySceneBehindCover(FName SceneId, int32 CoverTokenId)
{
    TSharedPtr<ITNWKSceneCoverGate> Gate = FTNWKCoverSceneGate::MakeForWorld(this, CoverTokenId);
    if (!Gate.IsValid())
    {
        UE_LOG(LogTNWKScene, Warning, TEXT("%s: no Cover API in this game instance; playing without cover."), *SceneId.ToString());
    }
    return BeginPlayRequest(SceneId, Gate);
}

bool UTNWKSceneDirector::PlaySceneWithCoverGate(FName SceneId, TSharedPtr<ITNWKSceneCoverGate> InCover)
{
    return BeginPlayRequest(SceneId, MoveTemp(InCover));
}

float UTNWKSceneDirector::HandOffScene(FName SceneId, float ViewAngleDegrees, float ViewDistanceCm)
{
    const TObjectPtr<UTNWKSceneAsset>* Found = ArmedScenes.Find(SceneId);
    if (!Found || !*Found || !(*Found)->bSeamless)
    {
        UE_LOG(LogTNWKScene, Warning, TEXT("HandOffScene: %s is not an armed seamless scene."), *SceneId.ToString());
        return -1.f;
    }
    const double Blend = FTNWKScenePlaybackRules::ComputeHandoffBlendSeconds(ViewAngleDegrees, ViewDistanceCm);
    if (!BeginPlayRequest(SceneId, nullptr))
    {
        return -1.f;
    }
    return static_cast<float>(Blend);
}

bool UTNWKSceneDirector::BeginPlayRequest(FName SceneId, TSharedPtr<ITNWKSceneCoverGate> InCover)
{
    if (Phase != ETNWKScenePhase::Idle)
    {
        UE_LOG(LogTNWKScene, Warning, TEXT("PlayScene %s refused: %s is active; one scene plays at a time."),
            *SceneId.ToString(), *GetActiveSceneId().ToString());
        return false;
    }
    const TObjectPtr<UTNWKSceneAsset>* Found = ArmedScenes.Find(SceneId);
    if (!Found || !*Found)
    {
        UE_LOG(LogTNWKScene, Warning, TEXT("PlayScene %s refused: arm the scene first so it can prestream (CIN-05)."),
            *SceneId.ToString());
        return false;
    }

#if !UE_BUILD_SHIPPING
    TArray<FString> Errors;
    if (!(*Found)->ValidateScene(Errors))
    {
        for (const FString& Error : Errors)
        {
            UE_LOG(LogTNWKScene, Warning, TEXT("%s"), *Error);
        }
    }
#endif

    ActiveScene = *Found;
    ActiveCover = MoveTemp(InCover);
    HoldState.Reset();
    bReachedEnd = false;
    bVoicePaused = false;
    bCoverHoldActive = false;
    CoverWorkHandle = 0;

    if (Prestreamer)
    {
        Prestreamer->Pin(SceneId, true);
    }
    if (ActiveCover.IsValid())
    {
        // Registered at once, so the cover cannot reveal before the scene's first frame is in place.
        CoverWorkHandle = ActiveCover->AddSceneWork(FName(*FString::Printf(TEXT("Scene.%s"), *SceneId.ToString())));
        if (CoverWorkHandle == 0)
        {
            UE_LOG(LogTNWKScene, Warning, TEXT("%s: the cover token is not live; the scene will not wait for it."), *SceneId.ToString());
            ActiveCover.Reset();
        }
    }

    Phase = ETNWKScenePhase::WaitingForPrestream;
    WaitStartedAt = NowSeconds();
    OnSceneLockChanged.Broadcast(true);
    AdvanceWaiting();
    return true;
}

void UTNWKSceneDirector::AdvanceWaiting()
{
    if (!ActiveScene)
    {
        EndActiveScene(ETNWKSceneEndReason::FailedToStart);
        return;
    }
    const FName SceneId = ActiveScene->SceneId;
    const double Elapsed = NowSeconds() - WaitStartedAt;

    if (Phase == ETNWKScenePhase::WaitingForPrestream)
    {
        const bool bReady = !Prestreamer || Prestreamer->IsComplete(SceneId);
        if (!bReady && Elapsed < TNWKScene::MaxPrestreamWaitSeconds)
        {
            return;
        }
        if (!bReady)
        {
            UE_LOG(LogTNWKScene, Warning, TEXT("%s: prestream not complete after %.1f s; starting anyway (CIN-05 risk)."),
                *SceneId.ToString(), Elapsed);
        }
        if (!ActiveCover.IsValid())
        {
            StartActiveScene();
            return;
        }
        Phase = ETNWKScenePhase::WaitingForCover;
        WaitStartedAt = NowSeconds();
    }

    if (Phase == ETNWKScenePhase::WaitingForCover)
    {
        const double CoverElapsed = NowSeconds() - WaitStartedAt;
        const bool bOpaque = ActiveCover.IsValid() && ActiveCover->IsCoverOpaque();
        const bool bGone = !ActiveCover.IsValid() || ActiveCover->IsRevealing();
        if (!bOpaque && !bGone && CoverElapsed < TNWKScene::MaxCoverSeconds)
        {
            return;
        }
        if (!bOpaque)
        {
            UE_LOG(LogTNWKScene, Warning, TEXT("%s: cover was not opaque when the scene started (never-in-view risk)."),
                *SceneId.ToString());
        }
        StartActiveScene();
    }
}

bool UTNWKSceneDirector::StartActiveScene()
{
    UTNWKSceneAsset* Scene = ActiveScene;
    UWorld* World = GetWorld();
    if (!Scene || !World)
    {
        EndActiveScene(ETNWKSceneEndReason::FailedToStart);
        return false;
    }
    const FName SceneId = Scene->SceneId;

    // D-WS-04: read story state once, now. Everything in the scene reads this snapshot, never live state.
    if (!StoryReader.IsValid())
    {
        StoryReader = FTNWKStoryStateSceneReader::MakeForWorld(this);
    }
    Snapshot = FTNWKScenePlaybackRules::TakeSnapshot(*Scene, StoryReader.Get());
    if (!Snapshot.bFromStory && (!Scene->ReadsOutcomeKeys.IsEmpty() || !Scene->ReadsObjectIds.IsEmpty()))
    {
        UE_LOG(LogTNWKScene, Warning, TEXT("%s: no story state; the scene plays its default variant."), *SceneId.ToString());
    }
    ActiveVariant = FTNWKScenePlaybackRules::SelectVariant(*Scene, Snapshot);

    // D-CH-07: live characters only. A character missing from play is missing from the scene.
    if (!CastSource.IsValid())
    {
        FallbackCastSource.Gather(World);
    }
    const ITNWKSceneCastSource* Source = CastSource.IsValid() ? CastSource.Get() : &FallbackCastSource;
    CastBinding = FTNWKScenePlaybackRules::BindCast(Scene->CastSlots, [Source](FName Role) { return Source->FindCastMember(Role); });
    if (!CastBinding.CanPlay())
    {
        for (const FName Role : CastBinding.MissingRequired)
        {
            UE_LOG(LogTNWKScene, Error, TEXT("%s: no live character for required role %s."), *SceneId.ToString(), *Role.ToString());
        }
        for (const FName Role : CastBinding.DuplicateActorRoles)
        {
            UE_LOG(LogTNWKScene, Error, TEXT("%s: role %s's character already plays another role."), *SceneId.ToString(), *Role.ToString());
        }
        for (const FName Role : CastBinding.InvalidSlots)
        {
            UE_LOG(LogTNWKScene, Error, TEXT("%s: cast slot %s is invalid."), *SceneId.ToString(), *Role.ToString());
        }
        EndActiveScene(ETNWKSceneEndReason::FailedToStart);
        return false;
    }
    for (const FName Role : CastBinding.MissingOptional)
    {
        UE_LOG(LogTNWKScene, Log, TEXT("%s: optional role %s is absent from play, so absent from the scene."), *SceneId.ToString(), *Role.ToString());
    }

    ULevelSequence* Sequence = Prestreamer ? Cast<ULevelSequence>(Prestreamer->LoadSequenceNow(*Scene)) : Scene->Sequence.LoadSynchronous();
    if (!Sequence)
    {
        UE_LOG(LogTNWKScene, Error, TEXT("%s: Level Sequence missing."), *SceneId.ToString());
        EndActiveScene(ETNWKSceneEndReason::FailedToStart);
        return false;
    }
    ActiveSequence = Sequence;

    Sequencer = MakeShared<FTNWKSceneSequencerAdaptor>();
    if (!Sequencer->Create(World, Sequence))
    {
        EndActiveScene(ETNWKSceneEndReason::FailedToStart);
        return false;
    }
    if (!Sequencer->IsFrameLocked())
    {
        UE_LOG(LogTNWKScene, Warning, TEXT("%s: sequence is not frame-locked; playback may differ between runs (PHY-10)."), *SceneId.ToString());
    }
    for (const FTNWKBoundCastMember& Member : CastBinding.Bound)
    {
        Sequencer->BindTag(Member.BindingTag, Member.Actor.Get());
    }

    SceneRandom.Initialize(Scene->GetEffectiveSeed());
    Gates.Reset(Scene->LineGates);
    PendingCues = Scene->Conversations;
    PendingCues.StableSort([](const FTNWKSceneConversationCue& A, const FTNWKSceneConversationCue& B) { return A.StartSeconds < B.StartSeconds; });
    StartedConversations.Reset();
    SpeakingLines.Reset();
    ActiveSilenceIndex = INDEX_NONE;

    SetInputSuppressed(true);
    if (SpeakerSink.IsValid())
    {
        TArray<AActor*> CastActors;
        for (const FTNWKBoundCastMember& Member : CastBinding.Bound)
        {
            if (AActor* Actor = Member.Actor.Get())
            {
                CastActors.Add(Actor);
            }
        }
        SpeakerSink->SetSceneCast(CastActors);
    }

    Phase = ETNWKScenePhase::Playing;
    if (ActiveCover.IsValid())
    {
        HoldState.AddHold(CoverHold);
        bCoverHoldActive = true;
    }
    // Evaluate the first frame now, so characters stand on their marks before anything can see them.
    Sequencer->JumpToSeconds(0.0);
    ApplyTimelineState();

    if (ActiveCover.IsValid() && CoverWorkHandle != 0)
    {
        ActiveCover->CompleteSceneWork(CoverWorkHandle);
        CoverWorkHandle = 0;
    }

    UE_LOG(LogTNWKScene, Log, TEXT("%s started: beat %s, variant %s, %d characters bound."), *SceneId.ToString(),
        *Snapshot.CurrentBeat.ToString(), *ActiveVariant.ToString(), CastBinding.Bound.Num());

    const UTNWKSceneAsset* SceneAtStart = ActiveScene;
    OnVariantSelected.Broadcast(SceneId, ActiveVariant);
    OnSceneStarted.Broadcast(SceneId);
    if (ActiveScene.Get() == SceneAtStart && Phase == ETNWKScenePhase::Playing)
    {
        UpdatePlaying();
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Playing

void UTNWKSceneDirector::UpdatePlaying()
{
    if (!ActiveScene || !Sequencer.IsValid() || !Sequencer->IsValid())
    {
        UE_LOG(LogTNWKScene, Warning, TEXT("%s: sequence player lost while playing."), *GetActiveSceneId().ToString());
        EndActiveScene(ETNWKSceneEndReason::FailedToStart);
        return;
    }
    const FName SceneId = ActiveScene->SceneId;

    if (bCoverHoldActive)
    {
        if (ActiveCover.IsValid() && !ActiveCover->IsRevealing())
        {
            return;
        }
        bCoverHoldActive = false;
        HoldState.RemoveHold(CoverHold);
        ActiveCover.Reset();
        ApplyTimelineState();
    }

    const double Time = Sequencer->GetCurrentSeconds();

    // Conversations start on scene time; all voice goes through the conversation director (D-CH-05).
    while (!PendingCues.IsEmpty() && PendingCues[0].StartSeconds <= Time)
    {
        const FName ConversationId = PendingCues[0].ConversationId;
        PendingCues.RemoveAt(0);
        StartedConversations.Add(ConversationId);
        if (Conversations.IsValid())
        {
            if (!Conversations->StartSceneConversation(SceneId, ConversationId, GetCastByRole()))
            {
                UE_LOG(LogTNWKScene, Warning, TEXT("%s: the conversation director refused %s."), *SceneId.ToString(), *ConversationId.ToString());
            }
        }
        else
        {
            UE_LOG(LogTNWKScene, Verbose, TEXT("%s: no conversation director; %s is silent."), *SceneId.ToString(), *ConversationId.ToString());
        }
    }

    // Line gates: the picture waits for the line, so localised voice of any length fits.
    if (const FTNWKSceneLineGate* Gate = Gates.FindBlockingGate(Time))
    {
        if (!HoldState.HasHold(LineGateHold))
        {
            const FName ConversationId = Gate->ConversationId;
            const FName LineId = Gate->LineId;
            const double GateSeconds = Gate->AtSeconds;
            HoldState.AddHold(LineGateHold);
            ApplyTimelineState();
            // Settle exactly on the gate frame; the overshoot is at most one frame.
            Sequencer->JumpToSeconds(GateSeconds);
            OnLineGateReached.Broadcast(SceneId, ConversationId, LineId);
        }
        return;
    }
    if (HoldState.HasHold(LineGateHold))
    {
        HoldState.RemoveHold(LineGateHold);
        ApplyTimelineState();
    }

    const FTNWKMusicSilenceWindow* Window = FTNWKScenePlaybackRules::FindSilenceWindow(ActiveScene->MusicSilence, Time);
    SetSilenceIndex(Window ? static_cast<int32>(Window - ActiveScene->MusicSilence.GetData()) : INDEX_NONE);

    if (!bReachedEnd && Sequencer->IsAtEnd())
    {
        HandleReachedEnd(false);
    }
}

void UTNWKSceneDirector::HandleReachedEnd(bool bSkipped)
{
    if (!ActiveScene)
    {
        return;
    }
    const FName SceneId = ActiveScene->SceneId;
    const UTNWKSceneAsset* SceneAtEnd = ActiveScene;
    bReachedEnd = true;
    if (SeenRecord.IsValid())
    {
        SeenRecord->MarkSceneSeen(SceneId);
    }
    SetSilenceIndex(INDEX_NONE);

    OnSceneReachedEnd.Broadcast(SceneId);
    if (ActiveScene.Get() != SceneAtEnd || Phase == ETNWKScenePhase::Idle)
    {
        return; // a listener released the scene
    }
    if (ActiveScene->EndBehaviour == ETNWKSceneEndBehaviour::ReleaseToPlay)
    {
        EndActiveScene(bSkipped ? ETNWKSceneEndReason::Skipped : ETNWKSceneEndReason::Completed);
    }
    else
    {
        Phase = ETNWKScenePhase::HeldAtEnd;
    }
}

void UTNWKSceneDirector::ApplyTimelineState()
{
    if (Phase == ETNWKScenePhase::Playing && Sequencer.IsValid())
    {
        if (HoldState.ShouldTimelineRun())
        {
            Sequencer->Play();
        }
        else
        {
            Sequencer->Pause();
        }
    }

    const bool bShouldPauseVoice = !HoldState.ShouldVoiceRun();
    if (bShouldPauseVoice != bVoicePaused && ActiveScene)
    {
        bVoicePaused = bShouldPauseVoice;
        if (Conversations.IsValid())
        {
            if (bVoicePaused)
            {
                Conversations->PauseSceneConversations(ActiveScene->SceneId);
            }
            else
            {
                Conversations->ResumeSceneConversations(ActiveScene->SceneId);
            }
        }
    }
}

void UTNWKSceneDirector::SetSilenceIndex(int32 NewIndex)
{
    if (NewIndex == ActiveSilenceIndex)
    {
        return;
    }
    FName Reason;
    if (ActiveScene)
    {
        const int32 ReasonIndex = NewIndex != INDEX_NONE ? NewIndex : ActiveSilenceIndex;
        if (ActiveScene->MusicSilence.IsValidIndex(ReasonIndex))
        {
            Reason = ActiveScene->MusicSilence[ReasonIndex].Reason;
        }
    }
    ActiveSilenceIndex = NewIndex;
    OnMusicSilenceChanged.Broadcast(GetActiveSceneId(), NewIndex != INDEX_NONE, Reason);
}

// ---------------------------------------------------------------------------------------------------------------------
// Hold, pause, skip, release

void UTNWKSceneDirector::HoldScene(FName Reason)
{
    if (Phase == ETNWKScenePhase::Idle || Reason.IsNone())
    {
        return;
    }
    HoldState.AddHold(Reason);
    ApplyTimelineState();
}

void UTNWKSceneDirector::ReleaseHold(FName Reason)
{
    HoldState.RemoveHold(Reason);
    ApplyTimelineState();
}

bool UTNWKSceneDirector::PauseScene(FName Reason)
{
    if (!FTNWKScenePlaybackRules::CanPause(Phase))
    {
        return false;
    }
    HoldState.AddPause(Reason.IsNone() ? DefaultPauseReason : Reason);
    ApplyTimelineState();
    return true;
}

void UTNWKSceneDirector::ResumeScene(FName Reason)
{
    HoldState.RemovePause(Reason.IsNone() ? DefaultPauseReason : Reason);
    ApplyTimelineState();
}

FTNWKSkipResult UTNWKSceneDirector::QuerySkip() const
{
    FTNWKSkipResult Result;
    if (Phase != ETNWKScenePhase::Playing || !ActiveScene || !Sequencer.IsValid() || bCoverHoldActive)
    {
        Result.Decision = ETNWKSkipDecision::NoActiveScene;
        return Result;
    }
    const bool bSeen = SeenRecord.IsValid() && SeenRecord->HasSeenScene(ActiveScene->SceneId);
    return FTNWKScenePlaybackRules::EvaluateSkip(*ActiveScene, bSeen, Sequencer->GetCurrentSeconds(), Sequencer->GetDurationSeconds());
}

FTNWKSkipResult UTNWKSceneDirector::RequestSkip()
{
    const FTNWKSkipResult Result = QuerySkip();
    if (!Result.IsAllowed())
    {
        return Result;
    }
    const FName SceneId = ActiveScene->SceneId;
    const double Target = Result.TargetSeconds;

    FName UntilConversation;
    FName UntilLine;
    if (ActiveScene->InteractiveSpans.IsValidIndex(Result.StopsAtSpan))
    {
        UntilConversation = ActiveScene->InteractiveSpans[Result.StopsAtSpan].ConversationId;
        UntilLine = ActiveScene->InteractiveSpans[Result.StopsAtSpan].LineId;
    }

    // Conversations due before the landing point are skipped, except the one that asks the choice.
    while (!PendingCues.IsEmpty() && PendingCues[0].StartSeconds < Target)
    {
        const FName ConversationId = PendingCues[0].ConversationId;
        PendingCues.RemoveAt(0);
        StartedConversations.Add(ConversationId);
        if (ConversationId == UntilConversation && Conversations.IsValid())
        {
            Conversations->StartSceneConversation(SceneId, ConversationId, GetCastByRole());
        }
    }
    Gates.PassGatesBefore(Target);
    HoldState.RemoveHold(LineGateHold);
    SpeakingLines.Reset();
    UpdateSpeakers();
    if (Conversations.IsValid())
    {
        Conversations->SkipSceneConversations(SceneId, UntilConversation, UntilLine);
    }

    Sequencer->JumpToSeconds(Target);
    const FTNWKMusicSilenceWindow* Window = FTNWKScenePlaybackRules::FindSilenceWindow(ActiveScene->MusicSilence, Target);
    SetSilenceIndex(Window ? static_cast<int32>(Window - ActiveScene->MusicSilence.GetData()) : INDEX_NONE);

    UE_LOG(LogTNWKScene, Log, TEXT("%s skipped to %.2f s."), *SceneId.ToString(), Target);
    if (Result.StopsAtSpan == INDEX_NONE)
    {
        HandleReachedEnd(true);
    }
    else
    {
        ApplyTimelineState();
    }
    return Result;
}

void UTNWKSceneDirector::ReleaseScene()
{
    if (Phase != ETNWKScenePhase::Idle)
    {
        EndActiveScene(ETNWKSceneEndReason::ReleasedByScript);
    }
}

void UTNWKSceneDirector::EndActiveScene(ETNWKSceneEndReason Reason)
{
    if (Phase == ETNWKScenePhase::Idle && !ActiveScene)
    {
        return;
    }
    const FName SceneId = GetActiveSceneId();

    if (Conversations.IsValid())
    {
        Conversations->StopSceneConversations(SceneId);
    }
    RestoreSpeakerDetail();
    if (SpeakerSink.IsValid())
    {
        SpeakerSink->ClearScene();
    }
    if (Sequencer.IsValid())
    {
        Sequencer->Destroy();
        Sequencer.Reset();
    }
    SetInputSuppressed(false);
    if (ActiveCover.IsValid() && CoverWorkHandle != 0)
    {
        ActiveCover->CompleteSceneWork(CoverWorkHandle);
    }
    CoverWorkHandle = 0;
    ActiveCover.Reset();
    bCoverHoldActive = false;
    SetSilenceIndex(INDEX_NONE);
    if (Prestreamer)
    {
        Prestreamer->Pin(SceneId, false);
    }

    ActiveScene = nullptr;
    ActiveSequence = nullptr;
    CastBinding = FTNWKCastBindingResult();
    HoldState.Reset();
    Gates.Reset(TConstArrayView<FTNWKSceneLineGate>());
    PendingCues.Reset();
    StartedConversations.Reset();
    SpeakingLines.Reset();
    ActiveVariant = NAME_None;
    bVoicePaused = false;
    bReachedEnd = false;
    Phase = ETNWKScenePhase::Idle;

    UE_LOG(LogTNWKScene, Log, TEXT("%s ended (%s)."), *SceneId.ToString(), *UEnum::GetValueAsString(Reason));
    OnSceneLockChanged.Broadcast(false);
    OnSceneEnded.Broadcast(SceneId, Reason);
}

// ---------------------------------------------------------------------------------------------------------------------
// Speakers, cast and input

void UTNWKSceneDirector::NotifyLineStarted(FName ConversationId, FName LineId, FName SpeakerRole)
{
    if (Phase == ETNWKScenePhase::Idle)
    {
        return;
    }
    SpeakingLines.Add(TPair<FName, FName>(ConversationId, LineId), SpeakerRole);
    UpdateSpeakers();
}

void UTNWKSceneDirector::NotifyLineFinished(FName ConversationId, FName LineId)
{
    if (Phase == ETNWKScenePhase::Idle)
    {
        return;
    }
    Gates.MarkLineFinished(ConversationId, LineId);
    if (SpeakingLines.Remove(TPair<FName, FName>(ConversationId, LineId)) > 0)
    {
        UpdateSpeakers();
    }
}

void UTNWKSceneDirector::UpdateSpeakers()
{
    TArray<AActor*> Speakers;
    for (const TPair<TPair<FName, FName>, FName>& Line : SpeakingLines)
    {
        if (AActor* Actor = CastBinding.FindActor(Line.Value))
        {
            Speakers.AddUnique(Actor);
        }
    }

    if (SpeakerSink.IsValid())
    {
        SpeakerSink->SetSpeakers(Speakers);
        return;
    }

    // Minimal CIN-08 path until US-ANI-07: speakers' meshes forced to LOD0 for the whole line, restored after.
    RestoreSpeakerDetail();
    for (AActor* Speaker : Speakers)
    {
        TInlineComponentArray<USkinnedMeshComponent*> Meshes(Speaker);
        for (USkinnedMeshComponent* Mesh : Meshes)
        {
            ForcedLodRestore.Emplace(Mesh, Mesh->GetForcedLOD());
            Mesh->SetForcedLOD(1); // 1 forces LOD0; 0 returns to automatic selection
        }
    }
}

void UTNWKSceneDirector::RestoreSpeakerDetail()
{
    for (const TPair<TWeakObjectPtr<USkinnedMeshComponent>, int32>& Entry : ForcedLodRestore)
    {
        if (USkinnedMeshComponent* Mesh = Entry.Key.Get())
        {
            Mesh->SetForcedLOD(Entry.Value);
        }
    }
    ForcedLodRestore.Reset();
}

TMap<FName, AActor*> UTNWKSceneDirector::GetCastByRole() const
{
    TMap<FName, AActor*> Result;
    for (const FTNWKBoundCastMember& Member : CastBinding.Bound)
    {
        if (AActor* Actor = Member.Actor.Get())
        {
            Result.Add(Member.Role, Actor);
        }
    }
    return Result;
}

void UTNWKSceneDirector::SetInputSuppressed(bool bSuppressed)
{
    // Stub until the input layer (engine-platform) and US-CIN-02's input handoff: the controller's ignore counters.
    if (bSuppressed)
    {
        UWorld* World = GetWorld();
        APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
        if (Controller && !SuppressedController.IsValid())
        {
            Controller->SetIgnoreMoveInput(true);
            Controller->SetIgnoreLookInput(true);
            SuppressedController = Controller;
        }
    }
    else if (APlayerController* Controller = SuppressedController.Get())
    {
        Controller->SetIgnoreMoveInput(false);
        Controller->SetIgnoreLookInput(false);
        SuppressedController.Reset();
    }
}

void UTNWKSceneDirector::RegisterCastMember(FName Role, AActor* Actor)
{
    FallbackCastSource.Register(Role, Actor);
}

void UTNWKSceneDirector::UnregisterCastMember(FName Role, AActor* Actor)
{
    FallbackCastSource.Unregister(Role, Actor);
}

// ---------------------------------------------------------------------------------------------------------------------
// Queries and ports

FName UTNWKSceneDirector::GetActiveSceneId() const
{
    return ActiveScene ? ActiveScene->SceneId : NAME_None;
}

float UTNWKSceneDirector::GetSceneTimeSeconds() const
{
    return Sequencer.IsValid() ? static_cast<float>(Sequencer->GetCurrentSeconds()) : 0.f;
}

TArray<FTNWKMusicSilenceWindow> UTNWKSceneDirector::GetMusicSilenceWindows(FName SceneId) const
{
    const TObjectPtr<UTNWKSceneAsset>* Found = ArmedScenes.Find(SceneId);
    return (Found && *Found) ? (*Found)->MusicSilence : TArray<FTNWKMusicSilenceWindow>();
}

AActor* UTNWKSceneDirector::GetBoundActor(FName Role) const
{
    return CastBinding.FindActor(Role);
}

void UTNWKSceneDirector::SetStreamingHints(TSharedPtr<ITNWKSceneStreamingHints> InHints)
{
    StreamingHints = MoveTemp(InHints);
    if (Prestreamer)
    {
        Prestreamer->SetStreamingHints(StreamingHints);
    }
}

void UTNWKSceneDirector::SetSeenRecord(TSharedPtr<ITNWKSceneSeenRecord> InRecord)
{
    SeenRecord = InRecord.IsValid() ? MoveTemp(InRecord) : TSharedPtr<ITNWKSceneSeenRecord>(MakeShared<FTNWKSessionSeenRecord>());
}
