// The Names We Keep: unofficial fan concept.
#include "Conversation/TNWKConversationDirector.h"

#include "Conversation/TNWKConversationAssets.h"
#include "Conversation/TNWKDialogueLog.h"
#include "Conversation/TNWKSoundBaseVoiceBackend.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "UObject/Class.h"

namespace TNWKConversationDirector
{
#if !UE_BUILD_SHIPPING
    static TAutoConsoleVariable<int32> CVarDialogueDebug(
        TEXT("tnwk.dlg.debug"),
        0,
        TEXT("1 shows live conversations, beats, interruption sources and the playing line on screen."),
        ECVF_Cheat);

    /** On-screen message keys reserved for the overlay. */
    constexpr int32 DebugKeyBase = 0x7D1A0000;
#endif
}

void UTNWKConversationDirector::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    Scheduler = MakeUnique<FTNWKConversationScheduler>(Tuning);
    Scheduler->SetLineSource(&LineTable);
    Scheduler->SetParticipantLocator(this);
    Backend = MakeShared<FTNWKSoundBaseVoiceBackend>(GetWorld());
    Scheduler->SetBackend(Backend);
    BindSchedulerEvents();
}

void UTNWKConversationDirector::Deinitialize()
{
    if (Scheduler.IsValid())
    {
        Scheduler->SetBackend(nullptr);
        Scheduler.Reset();
    }
    DatabaseLines.Reset();
    Backend.Reset();
    DefinitionCache.Reset();
    Participants.Reset();
    CastRoleAliases.Reset();
    Super::Deinitialize();
}

bool UTNWKConversationDirector::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTNWKConversationDirector::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (!Scheduler.IsValid())
    {
        return;
    }
    Scheduler->Tick(DeltaTime);

#if !UE_BUILD_SHIPPING
    DebugAccumulator += DeltaTime;
    const float Interval = 1.f / FMath::Max(Tuning.ScheduleRateHz, 1.f);
    if (DebugAccumulator >= Interval)
    {
        DebugAccumulator = 0.f;
        if (TNWKConversationDirector::CVarDialogueDebug.GetValueOnGameThread() > 0)
        {
            DrawDebug();
        }
    }
#endif
}

TStatId UTNWKConversationDirector::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UTNWKConversationDirector, STATGROUP_Tickables);
}

FTNWKConversationHandle UTNWKConversationDirector::StartConversation(const UTNWKConversationAsset* Conversation,
    const FTNWKConversationStartParams& Params)
{
    if (Conversation == nullptr || !Scheduler.IsValid())
    {
        return FTNWKConversationHandle();
    }

    // The definition is copied once per asset per world; the scheduler shares it immutably.
    const FObjectKey Key(Conversation);
    const TSharedRef<const FTNWKConversationDefinition>* Cached = DefinitionCache.Find(Key);
    if (Cached == nullptr)
    {
        Cached = &DefinitionCache.Add(Key, TSharedRef<const FTNWKConversationDefinition>(MakeShared<FTNWKConversationDefinition>(Conversation->Definition)));
    }
    return Scheduler->Start(*Cached, Params);
}

FTNWKConversationHandle UTNWKConversationDirector::StartConversationFromDefinition(
    const TSharedRef<const FTNWKConversationDefinition>& Definition, const FTNWKConversationStartParams& Params)
{
    return Scheduler.IsValid() ? Scheduler->Start(Definition, Params) : FTNWKConversationHandle();
}

bool UTNWKConversationDirector::Interrupt(FTNWKConversationHandle Handle, ETNWKInterruptSource Source)
{
    return Scheduler.IsValid() && Scheduler->Interrupt(Handle, Source);
}

bool UTNWKConversationDirector::Resume(FTNWKConversationHandle Handle, ETNWKInterruptSource Source)
{
    return Scheduler.IsValid() && Scheduler->Resume(Handle, Source);
}

bool UTNWKConversationDirector::Stop(FTNWKConversationHandle Handle)
{
    return Scheduler.IsValid() && Scheduler->Stop(Handle);
}

bool UTNWKConversationDirector::GetProgress(FTNWKConversationHandle Handle, FTNWKConversationProgress& OutProgress) const
{
    if (!Scheduler.IsValid())
    {
        OutProgress = FTNWKConversationProgress();
        return false;
    }
    return Scheduler->GetProgress(Handle, OutProgress);
}

bool UTNWKConversationDirector::SelectChoice(FTNWKConversationHandle Handle, int32 OptionIndex)
{
    return Scheduler.IsValid() && Scheduler->SelectChoice(Handle, OptionIndex);
}

void UTNWKConversationDirector::BeginThreat(FName ThreatId, const TArray<FName>& InParticipants)
{
    if (Scheduler.IsValid())
    {
        Scheduler->BeginThreat(ThreatId, InParticipants);
    }
}

void UTNWKConversationDirector::EndThreat(FName ThreatId)
{
    if (Scheduler.IsValid())
    {
        Scheduler->EndThreat(ThreatId);
    }
}

bool UTNWKConversationDirector::SeekToLine(FTNWKConversationHandle Handle, FName LineId)
{
    return Scheduler.IsValid() && Scheduler->SeekToLine(Handle, LineId);
}

bool UTNWKConversationDirector::IsThreatActive(FName ThreatId) const
{
    return Scheduler.IsValid() && Scheduler->IsThreatActive(ThreatId);
}

UTNWKConversationDirector* UTNWKConversationDirector::Get(const UObject* WorldContextObject)
{
    UWorld* World = (WorldContextObject != nullptr && GEngine != nullptr)
        ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull)
        : nullptr;
    return World != nullptr ? World->GetSubsystem<UTNWKConversationDirector>() : nullptr;
}

void UTNWKConversationDirector::SetCastRoleAlias(FName Role, FName Participant)
{
    if (Role.IsNone())
    {
        return;
    }
    if (Participant.IsNone())
    {
        CastRoleAliases.Remove(Role);
    }
    else
    {
        CastRoleAliases.Add(Role, Participant);
    }
}

FName UTNWKConversationDirector::ResolveCastRole(FName Role) const
{
    const FName* Alias = CastRoleAliases.Find(Role);
    return Alias != nullptr ? *Alias : Role;
}

void UTNWKConversationDirector::RegisterCastMember(FName Role, AActor* Actor)
{
    RegisterParticipant(ResolveCastRole(Role), Actor);
}

void UTNWKConversationDirector::SetAuthoredGaze(FName Participant, FName LookAt)
{
    if (Scheduler.IsValid())
    {
        Scheduler->SetAuthoredGaze(Participant, LookAt);
    }
}

void UTNWKConversationDirector::ClearAuthoredGaze(FName Participant)
{
    if (Scheduler.IsValid())
    {
        Scheduler->ClearAuthoredGaze(Participant);
    }
}

void UTNWKConversationDirector::RegisterParticipant(FName Participant, AActor* Actor)
{
    if (!Participant.IsNone())
    {
        Participants.Add(Participant, Actor);
    }
}

void UTNWKConversationDirector::UnregisterParticipant(FName Participant)
{
    Participants.Remove(Participant);
}

void UTNWKConversationDirector::RegisterLineSet(const UTNWKLineSetAsset* LineSet)
{
    if (LineSet == nullptr)
    {
        return;
    }
    LineTable.Reserve(LineTable.Num() + LineSet->Lines.Num());
    for (const FTNWKLineRecord& Line : LineSet->Lines)
    {
        LineTable.Add(Line);
    }
}

void UTNWKConversationDirector::ApplyTuning(const UTNWKConversationTuningAsset* TuningAsset)
{
    if (TuningAsset != nullptr)
    {
        Tuning = TuningAsset->Tuning;
        if (Scheduler.IsValid())
        {
            Scheduler->SetTuning(Tuning);
        }
    }
}

void UTNWKConversationDirector::SetVoiceBackend(TSharedPtr<ITNWKVoiceBackend> InBackend)
{
    Backend = MoveTemp(InBackend);
    if (Scheduler.IsValid())
    {
        Scheduler->SetBackend(Backend);
    }
}

void UTNWKConversationDirector::SetLineSource(const ITNWKLineSource* InLineSource)
{
    if (Scheduler.IsValid())
    {
        Scheduler->SetLineSource(InLineSource != nullptr ? InLineSource : &LineTable);
    }
}

void UTNWKConversationDirector::SetLineDatabase(const UTNWKLineDatabase* Database, const ITNWKLineStoryView* Story)
{
    if (Database == nullptr)
    {
        SetLineSource(nullptr);
        DatabaseLines.Reset();
        return;
    }
    DatabaseLines = MakeUnique<FTNWKLineDatabaseLineSource>(Database, Story);
    SetLineSource(DatabaseLines.Get());
}

void UTNWKConversationDirector::SetConditionEvaluator(const ITNWKLineConditionEvaluator* InEvaluator)
{
    if (Scheduler.IsValid())
    {
        Scheduler->SetConditionEvaluator(InEvaluator);
    }
}

bool UTNWKConversationDirector::GetParticipantLocation(FName Participant, FVector& OutLocation) const
{
    const AActor* Actor = GetParticipantEmitter(Participant);
    if (Actor == nullptr)
    {
        return false;
    }
    OutLocation = Actor->GetActorLocation();
    return true;
}

AActor* UTNWKConversationDirector::GetParticipantEmitter(FName Participant) const
{
    const TWeakObjectPtr<AActor>* Actor = Participants.Find(Participant);
    return Actor != nullptr ? Actor->Get() : nullptr;
}

void UTNWKConversationDirector::BindSchedulerEvents()
{
    // Dynamic delegates go through ProcessEvent, so they are only broadcast when something is bound.
    Scheduler->OnLineStarted.AddWeakLambda(this, [this](const FTNWKLineEvent& Event)
    {
        if (OnLineStarted.IsBound()) { OnLineStarted.Broadcast(Event); }
    });
    Scheduler->OnLineEnded.AddWeakLambda(this, [this](const FTNWKLineEvent& Event)
    {
        if (OnLineEnded.IsBound()) { OnLineEnded.Broadcast(Event); }
    });
    Scheduler->OnSubtitle.AddWeakLambda(this, [this](const FTNWKSubtitleEvent& Event)
    {
        if (OnSubtitle.IsBound()) { OnSubtitle.Broadcast(Event); }
    });
    Scheduler->OnChoiceOffered.AddWeakLambda(this, [this](const FTNWKChoiceOfferedEvent& Event)
    {
        if (OnChoiceOffered.IsBound()) { OnChoiceOffered.Broadcast(Event); }
    });
    Scheduler->OnChoiceResolved.AddWeakLambda(this, [this](const FTNWKChoiceResolvedEvent& Event)
    {
        if (OnChoiceResolved.IsBound()) { OnChoiceResolved.Broadcast(Event); }
    });
    Scheduler->OnInterrupted.AddWeakLambda(this, [this](const FTNWKInterruptEvent& Event)
    {
        if (OnInterrupted.IsBound()) { OnInterrupted.Broadcast(Event); }
    });
    Scheduler->OnResumed.AddWeakLambda(this, [this](const FTNWKResumeEvent& Event)
    {
        if (OnResumed.IsBound()) { OnResumed.Broadcast(Event); }
    });
    Scheduler->OnEnded.AddWeakLambda(this, [this](const FTNWKConversationEndEvent& Event)
    {
        if (OnEnded.IsBound()) { OnEnded.Broadcast(Event); }
    });
    Scheduler->OnGazeRequested.AddWeakLambda(this, [this](const FTNWKGazeRequest& Event)
    {
        if (OnGazeRequested.IsBound()) { OnGazeRequested.Broadcast(Event); }
    });
}

void UTNWKConversationDirector::DrawDebug()
{
#if !UE_BUILD_SHIPPING
    if (GEngine == nullptr || !Scheduler.IsValid())
    {
        return;
    }
    // Debug only: formats strings, so it is never on in a profiling run.
    int32 Row = 0;
    const float Lifetime = 1.5f / FMath::Max(Tuning.ScheduleRateHz, 1.f);
    Scheduler->ForEachLive([&Row, Lifetime](const FTNWKConversationProgress& Progress)
    {
        const FString Text = FString::Printf(TEXT("%s [%s] %s beat %d line %d done %d sources 0x%X %s"),
            *Progress.ConversationId.ToString(), *UEnum::GetValueAsString(Progress.Priority),
            *UEnum::GetValueAsString(Progress.State), Progress.CurrentBeat, Progress.LineInBeat,
            Progress.LastCompletedBeat, Progress.ActiveSourceMask, *Progress.CurrentLineId.ToString());
        GEngine->AddOnScreenDebugMessage(TNWKConversationDirector::DebugKeyBase + Row++, Lifetime, FColor::White, Text);
    });
#endif
}
