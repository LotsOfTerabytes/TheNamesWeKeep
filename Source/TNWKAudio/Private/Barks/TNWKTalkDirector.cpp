// The Names We Keep: unofficial fan concept.
#include "Barks/TNWKTalkDirector.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Conversation/TNWKConversationDirector.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Lines/TNWKLineDatabase.h"
#include "Lines/TNWKLineHash.h"
#include "Lines/TNWKLineStoryView.h"
#include "Sound/SoundBase.h"
#include "Stats/Stats.h"
#include "TNWKLog.h"

DECLARE_CYCLE_STAT(TEXT("Talk director"), STAT_TNWKTalkDirector, STATGROUP_TNWK);

namespace TNWKTalkDirector
{
    constexpr float StepSeconds = 0.1f;
    constexpr float MixSeconds = 0.25f;
}

UTNWKTalkDirector* UTNWKTalkDirector::Get(const UObject* WorldContextObject)
{
    const UWorld* World = (WorldContextObject != nullptr && GEngine != nullptr)
        ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull)
        : nullptr;
    return World != nullptr ? World->GetSubsystem<UTNWKTalkDirector>() : nullptr;
}

bool UTNWKTalkDirector::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTNWKTalkDirector::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Barks.SetLines(FTNWKBarkScheduler::BuiltInLines());
    RideTalks = FTNWKRidingTalk::BuiltInTalks();
    UTNWKConversationDirector* Director = Cast<UTNWKConversationDirector>(Collection.InitializeDependency(UTNWKConversationDirector::StaticClass()));
    Conversations = Director;
    if (Director != nullptr)
    {
        FTNWKConversationScheduler& Scheduler = Director->GetScheduler();
        Scheduler.OnLineStarted.AddUObject(this, &UTNWKTalkDirector::HandleLineStarted);
        Scheduler.OnLineEnded.AddUObject(this, &UTNWKTalkDirector::HandleLineEnded);
        Scheduler.OnEnded.AddUObject(this, &UTNWKTalkDirector::HandleConversationEnded);
    }
}

void UTNWKTalkDirector::Deinitialize()
{
    Conversations.Reset();
    Lines.Reset();
    StoryView = nullptr;
    OnGesture.Clear();
    OnFocusChanged.Clear();
    Super::Deinitialize();
}

void UTNWKTalkDirector::SetLines(const UTNWKLineDatabase* Database, const ITNWKLineStoryView* Story)
{
    Lines = Database;
    StoryView = Story;
}

void UTNWKTalkDirector::RemoveResident(FName Participant)
{
    Residents.Remove(Participant);
    Barks.Forget(Participant);
}

void UTNWKTalkDirector::React(FName Speaker, FName Event)
{
    if (!bQuiet) { Barks.Request(Speaker, Event); }
}

void UTNWKTalkDirector::SetRide(const FTNWKRideState& InRide)
{
    Ride = InRide;
    bRiding = true;
}

void UTNWKTalkDirector::ClearRide()
{
    if (!bRiding) { return; }
    bRiding = false;
    Riding.Reset();
    UTNWKConversationDirector* Director = Conversations.Get();
    if (Director != nullptr && RideTalk.IsValid())
    {
        // A mission's own talk is not ours to end, only to let go.
        FTNWKConversationProgress Progress;
        const bool bOurs = Director->GetProgress(RideTalk, Progress)
            && RideTalks.ContainsByPredicate([&Progress](const FTNWKRideTalk& Each) { return Each.TalkId == Progress.ConversationId; });
        if (bOurs) { Director->Stop(RideTalk); }
        else { Director->Resume(RideTalk, ETNWKInterruptSource::InteractionNeedsAttention); }
    }
    RideTalk = FTNWKConversationHandle();
}

void UTNWKTalkDirector::SetHandsBusy(FName Speaker, bool bLeft, bool bRight)
{
    FHands* Found = Hands.FindByPredicate([Speaker](const FHands& Each) { return Each.Speaker == Speaker; });
    if (Found == nullptr)
    {
        Found = &Hands.AddDefaulted_GetRef();
        Found->Speaker = Speaker;
    }
    Found->bLeft = bLeft;
    Found->bRight = bRight;
}

bool UTNWKTalkDirector::CanGesture(FName Hint, bool bLeftBusy, bool bRightBusy)
{
    if (Hint.IsNone()) { return false; }
    if (!bLeftBusy && !bRightBusy) { return true; }
    const FString Name = Hint.ToString();
    if (Name.EndsWith(TEXT("_left"))) { return !bLeftBusy; }
    if (Name.EndsWith(TEXT("_right"))) { return !bRightBusy; }
    return !Name.EndsWith(TEXT("_both"));
}

void UTNWKTalkDirector::ApplyBarkSet(const UTNWKBarkSet* Set)
{
    Barks.SetLines(Set != nullptr ? Set->Barks : FTNWKBarkScheduler::BuiltInLines());
    RideTalks = Set != nullptr ? Set->RideTalks : FTNWKRidingTalk::BuiltInTalks();
}

FTNWKTalkMemory UTNWKTalkDirector::GetMemory() const
{
    FTNWKTalkMemory Out;
    Barks.WriteMemory(Out);
    Out.RideTalksHeard = RideTalksHeard;
    return Out;
}

void UTNWKTalkDirector::SetMemory(const FTNWKTalkMemory& Memory)
{
    Barks.ReadMemory(Memory);
    RideTalksHeard = Memory.RideTalksHeard;
}

// ---------------------------------------------------------------------------------------------------------------
// Each tenth of a second

void UTNWKTalkDirector::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    SinceStep += DeltaTime;
    if (SinceStep < TNWKTalkDirector::StepSeconds || !Conversations.IsValid()) { return; }
    SCOPE_CYCLE_COUNTER(STAT_TNWKTalkDirector);
    const float Step = FMath::Min(SinceStep, 1.f);
    SinceStep = 0.f;
    UpdateRide(Step);
    UpdateResidents(Step);
    UpdateBarks(Step);
    UpdateFocus(Step);
}

void UTNWKTalkDirector::UpdateResidents(float DeltaSeconds)
{
    const UTNWKConversationDirector* Director = Conversations.Get();
    FVector Here;
    if (bQuiet || bRiding || Director == nullptr || Residents.Num() == 0 || !Director->GetParticipantLocation(Player, Here)) { return; }
    for (const FName Resident : Residents)
    {
        const AActor* Actor = Resident == Player ? nullptr : Director->GetParticipantEmitter(Resident);
        // Somebody who isn't in this scene is as good as far away.
        const float Away = Actor != nullptr && !Actor->IsHidden() ? static_cast<float>(FVector::Dist(Here, Actor->GetActorLocation())) : 1.0e6f;
        Barks.SetDistance(Resident, Away, DeltaSeconds);
    }
}

void UTNWKTalkDirector::UpdateBarks(float DeltaSeconds)
{
    const bool bMaySpeak = Barks.GetPendingCount() > 0 && !bQuiet && Lines.IsValid() && !IsConversationLive();
    Barks.Tick(DeltaSeconds,
        [this](const FTNWKBarkLine& Line) { return IsAllowed(Line); },
        [this, bMaySpeak](const FTNWKBarkLine& Line) { return bMaySpeak && SayBark(Line); });
}

bool UTNWKTalkDirector::HasLine(FName LineId) const
{
    const UTNWKLineDatabase* Database = Lines.Get();
    return Database != nullptr && Database->ResolveAvailableLine(TNWKLineHash::Hash(LineId), StoryView) != nullptr;
}

bool UTNWKTalkDirector::IsComplete(FName Mission) const
{
    return StoryView != nullptr && StoryView->IsMissionComplete(Mission);
}

bool UTNWKTalkDirector::IsAllowed(const FTNWKBarkLine& Line) const
{
    return (Line.After.IsNone() || IsComplete(Line.After)) && (Line.Until.IsNone() || !IsComplete(Line.Until)) && HasLine(Line.LineId);
}

bool UTNWKTalkDirector::IsConversationLive() const
{
    UTNWKConversationDirector* Director = Conversations.Get();
    if (Director == nullptr) { return true; }
    bool bLive = false;
    Director->GetScheduler().ForEachLive([&bLive](const FTNWKConversationProgress& Progress)
    {
        bLive |= Progress.Priority > ETNWKPriorityClass::Ambient;
    });
    return bLive;
}

bool UTNWKTalkDirector::SayBark(const FTNWKBarkLine& Line)
{
    UTNWKConversationDirector* Director = Conversations.Get();
    if (Director == nullptr) { return false; }
    const TSharedRef<FTNWKConversationDefinition> Definition = MakeShared<FTNWKConversationDefinition>();
    Definition->ConversationId = Line.LineId;
    Definition->ConversationType = FName(TEXT("Bark"));
    Definition->Priority = ETNWKPriorityClass::Bark;
    Definition->InterruptPolicy = ETNWKInterruptPolicy::FinishLine;
    Definition->ResumeRule = ETNWKResumeRule::Abandon;
    Definition->Participants.Add(Line.Speaker);
    Definition->Beats.AddDefaulted_GetRef().Lines.Add(Line.LineId);
    return Director->StartConversationFromDefinition(Definition, FTNWKConversationStartParams()).IsValid();
}

void UTNWKTalkDirector::UpdateRide(float DeltaSeconds)
{
    UTNWKConversationDirector* Director = Conversations.Get();
    if (!bRiding || Director == nullptr) { return; }
    FTNWKConversationProgress Progress;
    const bool bTalking = RideTalk.IsValid() && Director->GetProgress(RideTalk, Progress) && Progress.State != ETNWKConversationState::Inactive;
    if (!bTalking) { RideTalk = FTNWKConversationHandle(); }

    switch (Riding.Tick(DeltaSeconds, Ride, bTalking))
    {
    case FTNWKRidingTalk::EAsk::Hold:
        Director->Interrupt(RideTalk, ETNWKInterruptSource::InteractionNeedsAttention);
        break;
    case FTNWKRidingTalk::EAsk::GoOn:
        Director->Resume(RideTalk, ETNWKInterruptSource::InteractionNeedsAttention);
        break;
    case FTNWKRidingTalk::EAsk::Begin:
    {
        if (bQuiet || IsConversationLive()) { break; }
        const auto Has = [this](FName Line) { return HasLine(Line); };
        const FTNWKRideTalk* Talk = FTNWKRidingTalk::Choose(RideTalks, Ride, RunningMission, RideTalksHeard,
            [this](FName Mission) { return IsComplete(Mission); }, Has);
        if (Talk == nullptr)
        {
            Riding.NothingToSay();
            break;
        }
        FTNWKConversationStartParams Params;
        Params.Listener = Ride.RiderA;
        RideTalk = Director->StartConversationFromDefinition(FTNWKRidingTalk::MakeDefinition(*Talk, Has), Params);
        if (RideTalk.IsValid()) { RideTalksHeard.AddUnique(Talk->TalkId); }
        else { Riding.NothingToSay(); }
        break;
    }
    case FTNWKRidingTalk::EAsk::Nothing:
    default:
        break;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Focus

void UTNWKTalkDirector::HandleLineStarted(const FTNWKLineEvent& Event)
{
    FSpeaking* Voice = Speaking.FindByPredicate([&Event](const FSpeaking& Each) { return Each.Handle == Event.Handle; });
    if (Voice == nullptr)
    {
        Voice = &Speaking.AddDefaulted_GetRef();
        Voice->Handle = Event.Handle;
    }
    Voice->Speaker = Event.Speaker;
    Voice->LineId = Event.LineId;
    Voice->bSounding = true;
    Voice->bBehind = false; // A new voice starts at full level.

    const UTNWKConversationDirector* Director = Conversations.Get();
    FVector At;
    if (Director != nullptr && Director->GetParticipantLocation(Event.Speaker, At))
    {
        Voice->Location = At;
        Voice->bHasLocation = true;
    }
    if (Focus.GetFocus().IsValid() && Focus.GetChannel(Event.Handle) == ETNWKSubtitleChannel::Background) { Mix(*Voice, true); }

    if (!Event.GestureHint.IsNone())
    {
        const FHands* Held = Hands.FindByPredicate([&Event](const FHands& Each) { return Each.Speaker == Event.Speaker; });
        if (CanGesture(Event.GestureHint, Held != nullptr && Held->bLeft, Held != nullptr && Held->bRight)) { OnGesture.Broadcast(Event.Speaker, Event.GestureHint); }
    }
}

void UTNWKTalkDirector::HandleLineEnded(const FTNWKLineEvent& Event)
{
    if (FSpeaking* Voice = Speaking.FindByPredicate([&Event](const FSpeaking& Each) { return Each.Handle == Event.Handle; })) { Voice->bSounding = false; }
}

void UTNWKTalkDirector::HandleConversationEnded(const FTNWKConversationEndEvent& Event)
{
    Speaking.RemoveAllSwap([&Event](const FSpeaking& Each) { return Each.Handle == Event.Handle; }, EAllowShrinking::No);
    if (Event.Handle == RideTalk) { RideTalk = FTNWKConversationHandle(); }
}

void UTNWKTalkDirector::UpdateFocus(float DeltaSeconds)
{
    const APlayerController* Controller = GetWorld() != nullptr ? GetWorld()->GetFirstPlayerController() : nullptr;
    if (Speaking.Num() == 0 || Controller == nullptr || Controller->PlayerCameraManager == nullptr) { return; }
    TArray<FTNWKConversationFocus::FTalk, TInlineAllocator<8>> Talks;
    const UTNWKConversationDirector* Director = Conversations.Get();
    for (FSpeaking& Each : Speaking)
    {
        FVector At;
        if (Director != nullptr && Director->GetParticipantLocation(Each.Speaker, At))
        {
            Each.Location = At;
            Each.bHasLocation = true;
        }
        if (Each.bHasLocation) { Talks.Add({ Each.Handle, Each.Location }); }
    }
    const APawn* Pawn = Controller->GetPawn();
    const FVector Moving = Pawn != nullptr ? Pawn->GetVelocity() : FVector::ZeroVector;
    if (Focus.Update(DeltaSeconds, Controller->PlayerCameraManager->GetCameraLocation(), Controller->PlayerCameraManager->GetCameraRotation().Vector(), Moving, Talks))
    {
        OnFocusChanged.Broadcast(Focus.GetFocus());
    }
    for (FSpeaking& Each : Speaking)
    {
        const bool bBehind = Focus.GetChannel(Each.Handle) == ETNWKSubtitleChannel::Background;
        if (Each.bSounding && bBehind != Each.bBehind) { Mix(Each, bBehind); }
    }
}

void UTNWKTalkDirector::Mix(FSpeaking& Voice, bool bBehind) const
{
    Voice.bBehind = bBehind;
    const UTNWKConversationDirector* Director = Conversations.Get();
    const AActor* Emitter = Director != nullptr ? Director->GetParticipantEmitter(Voice.Speaker) : nullptr;
    if (Emitter == nullptr) { return; }
    // The prototype voice backend keeps its components to itself, so find this line's by its sound's name. The
    // middleware backend will take a level for each conversation instead.
    const FString LineName = Voice.LineId.ToString();
    TInlineComponentArray<UAudioComponent*> Components(Emitter);
    for (UAudioComponent* Component : Components)
    {
        if (Component->Sound == nullptr || !Component->Sound->GetName().EndsWith(LineName)) { continue; }
        Component->AdjustVolume(TNWKTalkDirector::MixSeconds, bBehind ? FMath::Pow(10.f, FTNWKConversationFocus::BackgroundDb / 20.f) : 1.f);
        Component->SetLowPassFilterEnabled(bBehind);
        Component->SetLowPassFilterFrequency(FTNWKConversationFocus::BackgroundLowPassHz);
    }
}

TStatId UTNWKTalkDirector::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UTNWKTalkDirector, STATGROUP_Tickables);
}
