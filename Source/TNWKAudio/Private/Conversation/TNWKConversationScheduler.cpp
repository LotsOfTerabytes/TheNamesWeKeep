// The Names We Keep: unofficial fan concept.
#include "Conversation/TNWKConversationScheduler.h"

#include "Conversation/TNWKDialogueLog.h"
#include "Templates/UnrealTemplate.h"
#include "UObject/Class.h"

DEFINE_LOG_CATEGORY(LogTNWKDialogue);

// US-AUD-03 budget: 0.25 ms of game thread, landing at 0.2 ms with four conversations and 16 participants.
DECLARE_CYCLE_STAT(TEXT("Conversation director"), STAT_TNWKConversationDirector, STATGROUP_TNWK);

namespace TNWKConversationScheduler
{
    constexpr float PositionEpsilon = 1.0e-4f;
    constexpr int32 EventQueueReserve = 128;
    constexpr int32 ThreatReserve = 8;

    bool SharesParticipant(const FTNWKConversationDefinition& A, const FTNWKConversationDefinition& B)
    {
        for (const FName Participant : A.Participants)
        {
            if (B.Participants.Contains(Participant))
            {
                return true;
            }
        }
        return false;
    }
}

FTNWKConversationScheduler::FTNWKConversationScheduler(const FTNWKConversationDirectorTuning& InTuning)
    : Tuning(InTuning)
{
    Slots.SetNum(FMath::Max(Tuning.MaxConversations, 1));
    PendingEvents.Reserve(TNWKConversationScheduler::EventQueueReserve);
    Threats.Reserve(TNWKConversationScheduler::ThreatReserve);
}

FTNWKConversationScheduler::~FTNWKConversationScheduler()
{
    if (Backend.IsValid())
    {
        Backend->SetEventSink(nullptr);
    }
}

void FTNWKConversationScheduler::SetBackend(TSharedPtr<ITNWKVoiceBackend> InBackend)
{
    if (Backend.IsValid())
    {
        Backend->SetEventSink(nullptr);
    }
    Backend = MoveTemp(InBackend);
    if (Backend.IsValid())
    {
        Backend->SetEventSink(this);
    }
}

void FTNWKConversationScheduler::SetTuning(const FTNWKConversationDirectorTuning& InTuning)
{
    Tuning = InTuning;
    if (Tuning.MaxConversations > Slots.Num())
    {
        Slots.SetNum(Tuning.MaxConversations);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Public API

FTNWKConversationHandle FTNWKConversationScheduler::Start(const TSharedRef<const FTNWKConversationDefinition>& Definition,
    const FTNWKConversationStartParams& Params)
{
    FString Error;
    if (!Definition->Validate(Tuning.MaxChoiceOptions, Error))
    {
        UE_LOG(LogTNWKDialogue, Error, TEXT("Refusing conversation %s: %s"), *Definition->ConversationId.ToString(), *Error);
        return FTNWKConversationHandle();
    }
    if (!IsConditionMet(Definition->StartCondition))
    {
        UE_LOG(LogTNWKDialogue, Verbose, TEXT("Conversation %s: start condition %s not met."),
            *Definition->ConversationId.ToString(), *Definition->StartCondition.ToString());
        return FTNWKConversationHandle();
    }

    // Barks are dropped, never queued, while any participant is claimed or speaking (US-AUD-04).
    if (Definition->Priority == ETNWKPriorityClass::Bark)
    {
        for (const FSlot& Other : Slots)
        {
            if (Other.bInUse && TNWKConversationScheduler::SharesParticipant(*Definition, *Other.Definition))
            {
                return FTNWKConversationHandle();
            }
        }
        for (const FName Participant : Definition->Participants)
        {
            if (IsSpeakerBusy(Participant, INDEX_NONE))
            {
                return FTNWKConversationHandle();
            }
        }
    }

    const int32 SlotIndex = Slots.IndexOfByPredicate([](const FSlot& Slot) { return !Slot.bInUse; });
    if (SlotIndex == INDEX_NONE)
    {
        UE_LOG(LogTNWKDialogue, Warning, TEXT("Conversation %s refused: all %d slots are live."),
            *Definition->ConversationId.ToString(), Slots.Num());
        return FTNWKConversationHandle();
    }

    FSlot& Slot = Slots[SlotIndex];
    const int32 Serial = Slot.Serial;
    Slot = FSlot();
    Slot.Serial = Serial;
    Slot.bInUse = true;
    Slot.Definition = Definition;
    Slot.Params = Params;
    Slot.State = ETNWKConversationState::Playing;
    Slot.NextActionTime = Now;
    Slot.StartOrder = NextStartOrder++;
    const int32 Seed = Params.RandomSeed != 0
        ? Params.RandomSeed
        : static_cast<int32>(HashCombine(GetTypeHash(Definition->ConversationId), GetTypeHash(Slot.StartOrder)));
    Slot.Random.Initialize(Seed);

    // Warm the bridge pools and the first beat so a resume can land well inside 1.5 s.
    if (Backend.IsValid())
    {
        for (const FTNWKBridgePool& Pool : Definition->BridgePools)
        {
            for (const FName LineId : Pool.Lines)
            {
                if (const FTNWKLineRecord* Line = FindLine(LineId))
                {
                    Backend->Prefetch(LineId, Line->Sound);
                }
            }
        }
    }
    GoToBeat(Slot, 0);

    const FTNWKConversationHandle Handle = MakeHandle(SlotIndex);
    UE_LOG(LogTNWKDialogue, Log, TEXT("Start %s (%s, mission %s)"), *Definition->ConversationId.ToString(),
        *UEnum::GetValueAsString(Definition->Priority), *Definition->MissionId.ToString());

    RecomputeBlocking();
    if (Slots[SlotIndex].bInUse && CanThreatInterrupt(Slots[SlotIndex]) && AnyThreatAffects(Slots[SlotIndex]))
    {
        InterruptSlot(SlotIndex, ETNWKInterruptSource::Threat);
    }
    FlushIfIdle();
    return Handle;
}

bool FTNWKConversationScheduler::Interrupt(FTNWKConversationHandle Handle, ETNWKInterruptSource Source)
{
    const int32 SlotIndex = ResolveSlot(Handle);
    const bool bResult = SlotIndex != INDEX_NONE && InterruptSlot(SlotIndex, Source);
    FlushIfIdle();
    return bResult;
}

bool FTNWKConversationScheduler::Resume(FTNWKConversationHandle Handle, ETNWKInterruptSource Source)
{
    const int32 SlotIndex = ResolveSlot(Handle);
    const bool bResult = SlotIndex != INDEX_NONE && ResumeSlot(SlotIndex, Source);
    FlushIfIdle();
    return bResult;
}

bool FTNWKConversationScheduler::Stop(FTNWKConversationHandle Handle)
{
    const int32 SlotIndex = ResolveSlot(Handle);
    if (SlotIndex == INDEX_NONE)
    {
        return false;
    }

    FSlot& Slot = Slots[SlotIndex];
    if (Slot.State == ETNWKConversationState::Ending)
    {
        return true;
    }
    if (Slot.Voice != TNWKInvalidVoiceId && Slot.bVoiceStarted && Backend.IsValid())
    {
        // Even a stop never cuts a word: run out to the next phrase mark or word boundary.
        if (Slot.State != ETNWKConversationState::Stopping)
        {
            const FTNWKLineRecord* Line = FindLine(Slot.VoiceLineId);
            const float Position = Backend->GetPlaybackPosition(Slot.Voice);
            if (Line != nullptr && Position >= 0.f)
            {
                const float StopAt = FindStopPosition(Line->PhraseMarks, Line->WordBoundaries, Line->DurationSeconds,
                    Position, Tuning.StopWindowSeconds);
                Backend->ScheduleStop(Slot.Voice, StopAt, Tuning.StopFadeSeconds);
            }
        }
        Slot.State = ETNWKConversationState::Ending;
    }
    else
    {
        EndConversation(SlotIndex, ETNWKConversationEndReason::Stopped);
    }
    FlushIfIdle();
    return true;
}

bool FTNWKConversationScheduler::SelectChoice(FTNWKConversationHandle Handle, int32 OptionIndex)
{
    const int32 SlotIndex = ResolveSlot(Handle);
    const bool bResult = SlotIndex != INDEX_NONE && ResolveChoice(SlotIndex, OptionIndex, false);
    FlushIfIdle();
    return bResult;
}

bool FTNWKConversationScheduler::GetProgress(FTNWKConversationHandle Handle, FTNWKConversationProgress& OutProgress) const
{
    const int32 SlotIndex = ResolveSlot(Handle);
    if (SlotIndex == INDEX_NONE)
    {
        OutProgress = FTNWKConversationProgress();
        return false;
    }
    FillProgress(SlotIndex, OutProgress);
    return true;
}

bool FTNWKConversationScheduler::IsLive(FTNWKConversationHandle Handle) const
{
    return ResolveSlot(Handle) != INDEX_NONE;
}

bool FTNWKConversationScheduler::SeekToLine(FTNWKConversationHandle Handle, FName LineId)
{
    const int32 SlotIndex = ResolveSlot(Handle);
    if (SlotIndex == INDEX_NONE || LineId.IsNone())
    {
        return false;
    }
    FSlot& Slot = Slots[SlotIndex];
    const FTNWKConversationDefinition& Definition = *Slot.Definition;
    if (Slot.State == ETNWKConversationState::Ending || Slot.State == ETNWKConversationState::AwaitingChoice || Slot.bChoicePending)
    {
        return false;
    }

    // Walk the beat path forward from the current beat; a choice on the way refuses the seek.
    int32 TargetBeat = INDEX_NONE;
    int32 TargetLine = INDEX_NONE;
    int32 LastPassedBeat = INDEX_NONE;
    int32 Beat = Slot.CurrentBeat;
    for (int32 Steps = 0; Steps <= Definition.Beats.Num() && Definition.Beats.IsValidIndex(Beat); ++Steps)
    {
        const FTNWKConversationBeat& Candidate = Definition.Beats[Beat];
        // A current beat whose lines have all played is complete in all but name and is never replayed.
        const bool bCurrentFinished = Beat == Slot.CurrentBeat && Steps == 0 && Slot.LineInBeat >= Candidate.Lines.Num();
        const int32 LineIndex = bCurrentFinished ? INDEX_NONE : Candidate.Lines.IndexOfByKey(LineId);
        if (LineIndex != INDEX_NONE)
        {
            TargetBeat = Beat;
            TargetLine = LineIndex;
            break;
        }
        if (Candidate.Choice.Options.Num() > 0 || Candidate.bEndsConversation)
        {
            return false;
        }
        LastPassedBeat = Beat;
        Beat = Candidate.NextBeat != INDEX_NONE ? Candidate.NextBeat : Beat + 1;
    }
    if (TargetBeat == INDEX_NONE)
    {
        UE_LOG(LogTNWKDialogue, Warning, TEXT("%s: cannot seek to %s (not ahead on the beat path, or past a choice)."),
            *Definition.ConversationId.ToString(), *LineId.ToString());
        return false;
    }

    CutVoice(SlotIndex);
    if (LastPassedBeat != INDEX_NONE)
    {
        Slot.LastCompletedBeat = LastPassedBeat;
    }
    Slot.PendingOptionLine = NAME_None;
    GoToBeat(Slot, TargetBeat);
    Slot.LineInBeat = TargetLine;
    Slot.BeatEntryLine = TargetLine;
    // The listener skipped what came before, so no bridge is owed for it.
    Slot.bAnyLineStarted = false;
    Slot.BridgeSpeaker = NAME_None;
    if (Slot.ActiveSources != 0)
    {
        Slot.State = ETNWKConversationState::Interrupted;
    }
    else
    {
        Slot.State = ETNWKConversationState::Playing;
        Slot.NextActionTime = Now;
    }

    UE_LOG(LogTNWKDialogue, Log, TEXT("Seek %s to %s (beat %d, line %d)"), *Definition.ConversationId.ToString(),
        *LineId.ToString(), TargetBeat, TargetLine);
    FlushIfIdle();
    return true;
}

void FTNWKConversationScheduler::BeginThreat(FName ThreatId, TConstArrayView<FName> Participants)
{
    FActiveThreat* Threat = Threats.FindByPredicate([ThreatId](const FActiveThreat& Item) { return Item.ThreatId == ThreatId; });
    if (Threat == nullptr)
    {
        Threat = &Threats.AddDefaulted_GetRef();
        Threat->ThreatId = ThreatId;
    }
    Threat->Participants = TArray<FName>(Participants.GetData(), Participants.Num());

    // Calling again with a new participant list updates the threat: newly covered conversations pause, and any
    // no longer covered by any threat start their clear hold.
    const int32 ThreatBit = TNWKInterruptBit(ETNWKInterruptSource::Threat);
    for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
    {
        const FSlot& Slot = Slots[SlotIndex];
        if (!Slot.bInUse)
        {
            continue;
        }
        const bool bAffected = AnyThreatAffects(Slot);
        if (bAffected && CanThreatInterrupt(Slot))
        {
            InterruptSlot(SlotIndex, ETNWKInterruptSource::Threat);
        }
        else if (!bAffected && (Slot.ActiveSources & ThreatBit) != 0)
        {
            ResumeSlot(SlotIndex, ETNWKInterruptSource::Threat);
        }
    }
    FlushIfIdle();
}

bool FTNWKConversationScheduler::IsThreatActive(FName ThreatId) const
{
    return Threats.ContainsByPredicate([ThreatId](const FActiveThreat& Item) { return Item.ThreatId == ThreatId; });
}

void FTNWKConversationScheduler::EndThreat(FName ThreatId)
{
    Threats.RemoveAll([ThreatId](const FActiveThreat& Item) { return Item.ThreatId == ThreatId; });
    const int32 ThreatBit = TNWKInterruptBit(ETNWKInterruptSource::Threat);
    for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
    {
        const FSlot& Slot = Slots[SlotIndex];
        if (Slot.bInUse && (Slot.ActiveSources & ThreatBit) != 0 && !AnyThreatAffects(Slot))
        {
            ResumeSlot(SlotIndex, ETNWKInterruptSource::Threat);
        }
    }
    FlushIfIdle();
}

void FTNWKConversationScheduler::SetAuthoredGaze(FName Participant, FName LookAt)
{
    AuthoredGaze.Add(Participant, LookAt);
    FTNWKGazeRequest Request;
    Request.Participant = Participant;
    Request.LookAt = LookAt;
    Request.bAuthored = true;
    QueueEvent(EEventKind::Gaze, Request);
    FlushIfIdle();
}

void FTNWKConversationScheduler::ClearAuthoredGaze(FName Participant)
{
    AuthoredGaze.Remove(Participant);
}

void FTNWKConversationScheduler::Tick(float DeltaSeconds)
{
    SCOPE_CYCLE_COUNTER(STAT_TNWKConversationDirector);
    {
        TGuardValue<bool> TickGuard(bInTick, true);
        DeltaSeconds = FMath::Max(DeltaSeconds, 0.f);
        Now += DeltaSeconds;

        // Voice timing first: callbacks only mark state; nothing new plays from inside the backend's tick.
        if (Backend.IsValid())
        {
            Backend->Tick(DeltaSeconds);
        }

        const float Interval = 1.f / FMath::Max(Tuning.ScheduleRateHz, 1.f);
        ScheduleAccumulator += DeltaSeconds;
        if (ScheduleAccumulator >= Interval)
        {
            ScheduleAccumulator = FMath::Fmod(ScheduleAccumulator, Interval);
            UpdateRanges();
        }

        for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
        {
            if (Slots[SlotIndex].bInUse)
            {
                AdvanceSlot(SlotIndex);
            }
        }
    }
    FlushEvents();
}

int32 FTNWKConversationScheduler::GetLiveCount() const
{
    int32 Count = 0;
    for (const FSlot& Slot : Slots)
    {
        Count += Slot.bInUse ? 1 : 0;
    }
    return Count;
}

void FTNWKConversationScheduler::ForEachLive(TFunctionRef<void(const FTNWKConversationProgress&)> Visitor) const
{
    for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
    {
        if (Slots[SlotIndex].bInUse)
        {
            FTNWKConversationProgress Progress;
            FillProgress(SlotIndex, Progress);
            Visitor(Progress);
        }
    }
}

float FTNWKConversationScheduler::FindStopPosition(TConstArrayView<float> PhraseMarks, TConstArrayView<float> WordBoundaries,
    float DurationSeconds, float Position, float Window)
{
    using TNWKConversationScheduler::PositionEpsilon;
    const float Limit = Position + Window;
    for (const float Mark : PhraseMarks)
    {
        if (Mark >= Position - PositionEpsilon)
        {
            if (Mark <= Limit + PositionEpsilon && Mark <= DurationSeconds)
            {
                return FMath::Max(Mark, Position);
            }
            break;
        }
    }
    for (const float Boundary : WordBoundaries)
    {
        if (Boundary >= Position - PositionEpsilon)
        {
            return Boundary <= DurationSeconds ? FMath::Max(Boundary, Position) : DurationSeconds;
        }
    }
    // No alignment data after this point (unaligned TEMP_ voice): finish the line rather than cut a word.
    return DurationSeconds;
}

// ---------------------------------------------------------------------------------------------------------------
// Backend callbacks

void FTNWKConversationScheduler::OnVoiceStarted(FTNWKVoiceId Voice)
{
    const int32 SlotIndex = Slots.IndexOfByPredicate([Voice](const FSlot& Slot) { return Slot.bInUse && Slot.Voice == Voice; });
    if (SlotIndex == INDEX_NONE)
    {
        return;
    }
    FSlot& Slot = Slots[SlotIndex];
    Slot.bVoiceStarted = true;
    Slot.bAnyLineStarted = true; // From here a resume owes the listener a bridge line.
    Slot.VoiceStartTime = Now;
    if (const FTNWKLineRecord* Line = FindLine(Slot.VoiceLineId))
    {
        EmitLineStarted(SlotIndex, *Line);
    }
}

void FTNWKConversationScheduler::OnVoiceFinished(FTNWKVoiceId Voice, ETNWKVoiceEndReason Reason, float EndPositionSeconds)
{
    const int32 SlotIndex = Slots.IndexOfByPredicate([Voice](const FSlot& Slot) { return Slot.bInUse && Slot.Voice == Voice; });
    if (SlotIndex == INDEX_NONE)
    {
        return;
    }

    FSlot& Slot = Slots[SlotIndex];
    const bool bDelivered = Reason != ETNWKVoiceEndReason::Stopped;
    if (Reason == ETNWKVoiceEndReason::Failed)
    {
        UE_LOG(LogTNWKDialogue, Warning, TEXT("Voice for %s failed; treated as delivered."), *Slot.VoiceLineId.ToString());
    }

    if (Slot.bVoiceStarted)
    {
        FTNWKLineEvent Event;
        Event.Handle = MakeHandle(SlotIndex);
        Event.ConversationId = Slot.Definition->ConversationId;
        Event.LineId = Slot.VoiceLineId;
        Event.Speaker = Slot.VoiceSpeaker;
        Event.Kind = Slot.VoiceKind;
        Event.BeatIndex = Slot.CurrentBeat;
        Event.EndPositionSeconds = EndPositionSeconds;
        Event.EndReason = bDelivered ? ETNWKLineEndReason::Completed
            : (Slot.State == ETNWKConversationState::Ending ? ETNWKLineEndReason::Stopped : ETNWKLineEndReason::Interrupted);
        if (const FTNWKLineRecord* Line = FindLine(Slot.VoiceLineId))
        {
            Event.Addressee = Line->Addressee;
            Event.Delivery = Line->Delivery;
            Event.DurationSeconds = Line->DurationSeconds;
        }
        QueueEvent(EEventKind::LineEnded, Event);
    }

    const ETNWKLineKind Kind = Slot.VoiceKind;
    Slot.Voice = TNWKInvalidVoiceId;
    Slot.VoiceLineId = NAME_None;
    Slot.VoiceSpeaker = NAME_None;
    Slot.bVoiceStarted = false;
    ApplyLineOutcome(Slot, Kind, bDelivered);

    switch (Slot.State)
    {
    case ETNWKConversationState::Ending:
        EndConversation(SlotIndex, ETNWKConversationEndReason::Stopped);
        break;
    case ETNWKConversationState::Stopping:
        EnterInterrupted(Slot);
        break;
    case ETNWKConversationState::Playing:
        Slot.NextActionTime = Now + Slot.Definition->LineGapSeconds;
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Scheduling

void FTNWKConversationScheduler::AdvanceSlot(int32 SlotIndex)
{
    FSlot& Slot = Slots[SlotIndex];
    switch (Slot.State)
    {
    case ETNWKConversationState::Playing:
        if (Slot.Voice == TNWKInvalidVoiceId && Now >= Slot.NextActionTime)
        {
            PlayNext(SlotIndex);
        }
        break;
    case ETNWKConversationState::Interrupted:
        if (Slot.ActiveSources == 0 && Now >= Slot.ResumeNotBefore)
        {
            BeginResume(SlotIndex);
        }
        break;
    case ETNWKConversationState::AwaitingChoice:
        if (Slot.Definition->Beats.IsValidIndex(Slot.ChoiceBeat))
        {
            const FTNWKConversationChoice& Choice = Slot.Definition->Beats[Slot.ChoiceBeat].Choice;
            const float Timeout = EffectiveChoiceTimeout(Slot, Choice);
            if (Timeout > 0.f && Now - Slot.ChoiceOfferedAt >= Timeout)
            {
                ResolveChoice(SlotIndex, Choice.DefaultOption, true);
            }
        }
        break;
    default:
        break;
    }
}

void FTNWKConversationScheduler::PlayNext(int32 SlotIndex)
{
    FSlot& Slot = Slots[SlotIndex];
    const FTNWKConversationDefinition& Definition = *Slot.Definition;

    if (Slot.bChoicePending)
    {
        OfferChoice(SlotIndex);
        return;
    }

    if (!Slot.PendingOptionLine.IsNone())
    {
        if (const FTNWKLineRecord* Option = FindLine(Slot.PendingOptionLine))
        {
            if (!IsSpeakerBusy(Option->Speaker, SlotIndex))
            {
                StartVoice(SlotIndex, *Option, ETNWKLineKind::ChoiceOption);
            }
            return;
        }
        UE_LOG(LogTNWKDialogue, Warning, TEXT("%s: choice line %s is missing."), *Definition.ConversationId.ToString(),
            *Slot.PendingOptionLine.ToString());
        Slot.PendingOptionLine = NAME_None;
    }

    // Bounded walk over skipped lines and completed beats.
    int32 Budget = 4 * (Definition.Beats.Num() + 1);
    for (const FTNWKConversationBeat& Beat : Definition.Beats)
    {
        Budget += Beat.Lines.Num();
    }
    while (Budget-- > 0)
    {
        if (!Definition.Beats.IsValidIndex(Slot.CurrentBeat))
        {
            EndConversation(SlotIndex, ETNWKConversationEndReason::Completed);
            return;
        }
        const FTNWKConversationBeat& Beat = Definition.Beats[Slot.CurrentBeat];
        if (Slot.LineInBeat >= Beat.Lines.Num())
        {
            if (CompleteBeat(SlotIndex, true))
            {
                return;
            }
            continue;
        }

        const FName LineId = Beat.Lines[Slot.LineInBeat];
        const FTNWKLineRecord* Line = FindLine(LineId);
        if (Line == nullptr)
        {
            UE_LOG(LogTNWKDialogue, Warning, TEXT("%s: line %s is missing; skipped."), *Definition.ConversationId.ToString(),
                *LineId.ToString());
            ++Slot.LineInBeat;
            continue;
        }
        if (!IsConditionMet(Line->Condition))
        {
            ++Slot.LineInBeat;
            continue;
        }
        if (IsSpeakerBusy(Line->Speaker, SlotIndex))
        {
            return;
        }
        StartVoice(SlotIndex, *Line, ETNWKLineKind::Beat);
        return;
    }
    UE_LOG(LogTNWKDialogue, Error, TEXT("%s: beat graph loops without lines; ending."), *Definition.ConversationId.ToString());
    EndConversation(SlotIndex, ETNWKConversationEndReason::Completed);
}

bool FTNWKConversationScheduler::CompleteBeat(int32 SlotIndex, bool bOfferChoiceNow)
{
    FSlot& Slot = Slots[SlotIndex];
    const FTNWKConversationDefinition& Definition = *Slot.Definition;
    const FTNWKConversationBeat& Beat = Definition.Beats[Slot.CurrentBeat];
    Slot.LastCompletedBeat = Slot.CurrentBeat;

    if (Beat.Choice.Options.Num() > 0)
    {
        Slot.ChoiceBeat = Slot.CurrentBeat;
        Slot.bChoicePending = true;
        if (bOfferChoiceNow)
        {
            OfferChoice(SlotIndex);
        }
        return true;
    }

    const int32 Next = Beat.bEndsConversation ? Definition.Beats.Num()
        : (Beat.NextBeat != INDEX_NONE ? Beat.NextBeat : Slot.CurrentBeat + 1);
    GoToBeat(Slot, Next);
    return false;
}

void FTNWKConversationScheduler::GoToBeat(FSlot& Slot, int32 BeatIndex)
{
    const FTNWKConversationDefinition& Definition = *Slot.Definition;
    Slot.CurrentBeat = Definition.Beats.IsValidIndex(BeatIndex) ? BeatIndex : Definition.Beats.Num();
    Slot.LineInBeat = 0;
    Slot.BeatEntryLine = 0;

    if (Backend.IsValid() && Definition.Beats.IsValidIndex(Slot.CurrentBeat))
    {
        for (const FName LineId : Definition.Beats[Slot.CurrentBeat].Lines)
        {
            if (const FTNWKLineRecord* Line = FindLine(LineId))
            {
                Backend->Prefetch(LineId, Line->Sound);
            }
        }
    }
}

void FTNWKConversationScheduler::OfferChoice(int32 SlotIndex)
{
    FSlot& Slot = Slots[SlotIndex];
    const FTNWKConversationDefinition& Definition = *Slot.Definition;
    if (!Definition.Beats.IsValidIndex(Slot.ChoiceBeat))
    {
        Slot.bChoicePending = false;
        return;
    }
    const FTNWKConversationChoice& Choice = Definition.Beats[Slot.ChoiceBeat].Choice;

    Slot.State = ETNWKConversationState::AwaitingChoice;
    Slot.ChoiceOfferedAt = Now;

    FTNWKChoiceOfferedEvent Event;
    Event.Handle = MakeHandle(SlotIndex);
    Event.ConversationId = Definition.ConversationId;
    Event.MissionId = Definition.MissionId;
    Event.ChoiceId = Choice.ChoiceId;
    Event.TimeoutSeconds = EffectiveChoiceTimeout(Slot, Choice);
    const int32 OptionCount = FMath::Min(Choice.Options.Num(), Tuning.MaxChoiceOptions);
    Event.Options.Reserve(OptionCount);
    for (int32 OptionIndex = 0; OptionIndex < OptionCount; ++OptionIndex)
    {
        FTNWKChoiceOptionView& View = Event.Options.AddDefaulted_GetRef();
        View.LineId = Choice.Options[OptionIndex].LineId;
        if (const FTNWKLineRecord* Line = FindLine(View.LineId))
        {
            View.TextKey = Line->TextKey;
            View.Text = Line->Text;
        }
    }
    QueueEvent(EEventKind::ChoiceOffered, Event);
}

bool FTNWKConversationScheduler::ResolveChoice(int32 SlotIndex, int32 OptionIndex, bool bTimedOut)
{
    FSlot& Slot = Slots[SlotIndex];
    if (Slot.State != ETNWKConversationState::AwaitingChoice)
    {
        return false;
    }
    const FTNWKConversationDefinition& Definition = *Slot.Definition;
    if (!Definition.Beats.IsValidIndex(Slot.ChoiceBeat))
    {
        return false;
    }
    const FTNWKConversationBeat& Beat = Definition.Beats[Slot.ChoiceBeat];
    if (!Beat.Choice.Options.IsValidIndex(OptionIndex) || OptionIndex >= Tuning.MaxChoiceOptions)
    {
        return false;
    }
    const FTNWKChoiceOption& Option = Beat.Choice.Options[OptionIndex];

    FTNWKChoiceResolvedEvent Event;
    Event.Handle = MakeHandle(SlotIndex);
    Event.ConversationId = Definition.ConversationId;
    Event.MissionId = Definition.MissionId;
    Event.ChoiceId = Beat.Choice.ChoiceId;
    Event.OptionIndex = OptionIndex;
    Event.OptionLineId = Option.LineId;
    Event.bTimedOut = bTimedOut;
    QueueEvent(EEventKind::ChoiceResolved, Event);

    const int32 Next = Option.ContinueAtBeat != INDEX_NONE ? Option.ContinueAtBeat
        : (Beat.bEndsConversation ? Definition.Beats.Num()
            : (Beat.NextBeat != INDEX_NONE ? Beat.NextBeat : Slot.ChoiceBeat + 1));
    Slot.bChoicePending = false;
    Slot.ChoiceBeat = INDEX_NONE;
    Slot.PendingOptionLine = Option.LineId;
    GoToBeat(Slot, Next);
    Slot.State = ETNWKConversationState::Playing;
    Slot.NextActionTime = Now;
    return true;
}

bool FTNWKConversationScheduler::StartVoice(int32 SlotIndex, const FTNWKLineRecord& Line, ETNWKLineKind Kind)
{
    FSlot& Slot = Slots[SlotIndex];
    FTNWKVoicePlayRequest Request;
    Request.LineId = Line.LineId;
    Request.Speaker = Line.Speaker;
    Request.Delivery = Line.Delivery;
    Request.DurationSeconds = Line.DurationSeconds;
    Request.Sound = Line.Sound;
    if (Locator != nullptr)
    {
        Request.Emitter = Locator->GetParticipantEmitter(Line.Speaker);
    }

    const FTNWKVoiceId Voice = Backend.IsValid() ? Backend->Play(Request) : TNWKInvalidVoiceId;
    if (Voice == TNWKInvalidVoiceId)
    {
        Slot.bAnyLineStarted = true;
        // No stall on a missing backend or voice: the line counts as delivered and the next follows.
        UE_LOG(LogTNWKDialogue, Warning, TEXT("%s: no voice for %s."), *Slot.Definition->ConversationId.ToString(),
            *Line.LineId.ToString());
        ApplyLineOutcome(Slot, Kind, true);
        Slot.NextActionTime = Now + Slot.Definition->LineGapSeconds;
        return false;
    }

    Slot.Voice = Voice;
    Slot.VoiceLineId = Line.LineId;
    Slot.VoiceSpeaker = Line.Speaker;
    Slot.VoiceKind = Kind;
    Slot.bVoiceStarted = false;
    return true;
}

void FTNWKConversationScheduler::ApplyLineOutcome(FSlot& Slot, ETNWKLineKind Kind, bool bDelivered)
{
    if (!bDelivered)
    {
        return;
    }
    switch (Kind)
    {
    case ETNWKLineKind::Beat:
        ++Slot.LinesPlayed;
        ++Slot.LineInBeat;
        break;
    case ETNWKLineKind::ChoiceOption:
        ++Slot.LinesPlayed;
        Slot.PendingOptionLine = NAME_None;
        break;
    case ETNWKLineKind::Bridge:
    default:
        break;
    }
}

bool FTNWKConversationScheduler::InterruptSlot(int32 SlotIndex, ETNWKInterruptSource Source)
{
    FSlot& Slot = Slots[SlotIndex];
    if (!Slot.bInUse || Slot.State == ETNWKConversationState::Ending || Source == ETNWKInterruptSource::Count)
    {
        return false;
    }
    const FTNWKConversationDefinition& Definition = *Slot.Definition;
    if (Definition.InterruptPolicy == ETNWKInterruptPolicy::Uninterruptible)
    {
        return false;
    }

    const bool bAlreadyHeld = Slot.ActiveSources != 0
        || Slot.State == ETNWKConversationState::Interrupted
        || Slot.State == ETNWKConversationState::Stopping;
    Slot.ActiveSources |= TNWKInterruptBit(Source);
    if (bAlreadyHeld)
    {
        return true;
    }

    Slot.LastSource = Source;
    FTNWKInterruptEvent Event;
    Event.Handle = MakeHandle(SlotIndex);
    Event.ConversationId = Definition.ConversationId;
    Event.Source = Source;

    switch (Slot.State)
    {
    case ETNWKConversationState::Playing:
        if (Slot.Voice != TNWKInvalidVoiceId)
        {
            Event.LineId = Slot.VoiceLineId;
            if (!Slot.bVoiceStarted)
            {
                // Not audible yet: cancel outright; nothing was heard, so the speaker owes no bridge for it.
                if (Backend.IsValid())
                {
                    Backend->StopNow(Slot.Voice, 0.f);
                }
                Event.StopPositionSeconds = 0.f;
                Event.RequestPositionSeconds = 0.f;
            }
            else
            {
                const FTNWKLineRecord* Line = FindLine(Slot.VoiceLineId);
                float Position = Backend.IsValid() ? Backend->GetPlaybackPosition(Slot.Voice) : -1.f;
                if (Position < 0.f)
                {
                    Position = static_cast<float>(Now - Slot.VoiceStartTime);
                }
                const float Duration = Line != nullptr ? Line->DurationSeconds : Position;
                float StopAt = Duration;
                if (Line != nullptr && Definition.InterruptPolicy == ETNWKInterruptPolicy::FinishPhrase)
                {
                    StopAt = FindStopPosition(Line->PhraseMarks, Line->WordBoundaries, Duration, Position, Tuning.StopWindowSeconds);
                }
                if (StopAt < Duration - TNWKConversationScheduler::PositionEpsilon && Backend.IsValid())
                {
                    Backend->ScheduleStop(Slot.Voice, StopAt, Tuning.StopFadeSeconds);
                }
                Slot.BridgeSpeaker = Slot.VoiceSpeaker;
                Event.StopPositionSeconds = StopAt;
                Event.RequestPositionSeconds = Position;
            }
            Slot.State = ETNWKConversationState::Stopping;
        }
        else
        {
            EnterInterrupted(Slot);
        }
        break;
    case ETNWKConversationState::AwaitingChoice:
        // The choice stays pending; `ui-ux` hides it on `OnInterrupted` and it is offered again after the bridge.
        Slot.State = ETNWKConversationState::Interrupted;
        break;
    default:
        break;
    }

    QueueEvent(EEventKind::Interrupted, Event);
    return true;
}

bool FTNWKConversationScheduler::ResumeSlot(int32 SlotIndex, ETNWKInterruptSource Source)
{
    FSlot& Slot = Slots[SlotIndex];
    const int32 Bit = TNWKInterruptBit(Source);
    if (!Slot.bInUse || (Slot.ActiveSources & Bit) == 0)
    {
        return false;
    }
    Slot.ActiveSources &= ~Bit;
    const float Delay = Tuning.ResumeDelaySeconds
        + (Source == ETNWKInterruptSource::Threat ? Tuning.ThreatClearHoldSeconds : 0.f);
    Slot.ResumeNotBefore = FMath::Max(Slot.ResumeNotBefore, Now + Delay);
    return true;
}

void FTNWKConversationScheduler::EnterInterrupted(FSlot& Slot)
{
    Slot.State = ETNWKConversationState::Interrupted;
    // An unfinished beat replays from its first line after the bridge; a finished one is never replayed.
    const FTNWKConversationDefinition& Definition = *Slot.Definition;
    // After a seek, "first line" means the seek line: the lines before it were never heard.
    if (Definition.Beats.IsValidIndex(Slot.CurrentBeat) && Slot.LineInBeat < Definition.Beats[Slot.CurrentBeat].Lines.Num())
    {
        Slot.LineInBeat = FMath::Min(Slot.BeatEntryLine, Slot.LineInBeat);
    }
}

void FTNWKConversationScheduler::BeginResume(int32 SlotIndex)
{
    FSlot& Slot = Slots[SlotIndex];
    const FTNWKConversationDefinition& Definition = *Slot.Definition;
    if (Definition.ResumeRule == ETNWKResumeRule::Abandon && Slot.bAnyLineStarted)
    {
        EndConversation(SlotIndex, ETNWKConversationEndReason::Abandoned);
        return;
    }

    const FTNWKLineRecord* Bridge = nullptr;
    if (Slot.bAnyLineStarted)
    {
        const FName Speaker = Slot.BridgeSpeaker.IsNone() ? NextSpeaker(Slot) : Slot.BridgeSpeaker;
        Bridge = SelectBridge(Slot, Speaker);
        if (Bridge == nullptr)
        {
            UE_LOG(LogTNWKDialogue, Warning, TEXT("%s: no unused bridge line for %s; resuming without one."),
                *Definition.ConversationId.ToString(), *Speaker.ToString());
        }
        else if (IsSpeakerBusy(Bridge->Speaker, SlotIndex))
        {
            return; // Try again next frame; one live line per speaker.
        }
    }

    FTNWKResumeEvent Event;
    Event.Handle = MakeHandle(SlotIndex);
    Event.ConversationId = Definition.ConversationId;
    Event.ResumeBeat = Slot.CurrentBeat;
    Slot.State = ETNWKConversationState::Playing;
    Slot.NextActionTime = Now;
    Slot.BridgeSpeaker = NAME_None;
    if (Bridge != nullptr)
    {
        Event.BridgeLineId = Bridge->LineId;
        Slot.UsedBridges.Add(Bridge->LineId);
        ++Slot.BridgesUsed;
    }
    QueueEvent(EEventKind::Resumed, Event);

    if (Bridge != nullptr)
    {
        StartVoice(SlotIndex, *Bridge, ETNWKLineKind::Bridge);
    }
}

FName FTNWKConversationScheduler::NextSpeaker(const FSlot& Slot) const
{
    const FTNWKConversationDefinition& Definition = *Slot.Definition;
    if (!Slot.PendingOptionLine.IsNone())
    {
        if (const FTNWKLineRecord* Line = FindLine(Slot.PendingOptionLine))
        {
            return Line->Speaker;
        }
    }
    if (Definition.Beats.IsValidIndex(Slot.CurrentBeat))
    {
        const TArray<FName>& Lines = Definition.Beats[Slot.CurrentBeat].Lines;
        if (Lines.Num() > 0)
        {
            if (const FTNWKLineRecord* Line = FindLine(Lines[FMath::Clamp(Slot.LineInBeat, 0, Lines.Num() - 1)]))
            {
                return Line->Speaker;
            }
        }
    }
    return NAME_None;
}

const FTNWKLineRecord* FTNWKConversationScheduler::SelectBridge(FSlot& Slot, FName Speaker) const
{
    if (Speaker.IsNone())
    {
        return nullptr;
    }
    const FTNWKConversationDefinition& Definition = *Slot.Definition;
    const int32 SourceBit = TNWKInterruptBit(Slot.LastSource);

    // Most specific pool tier first: type and source (3), type (2), source (1), any (0).
    auto PoolTier = [&Definition, Speaker, SourceBit](const FTNWKBridgePool& Pool) -> int32
    {
        if (Pool.Speaker != Speaker)
        {
            return INDEX_NONE;
        }
        const bool bTypeMatches = !Pool.ConversationType.IsNone() && Pool.ConversationType == Definition.ConversationType;
        if (!Pool.ConversationType.IsNone() && !bTypeMatches)
        {
            return INDEX_NONE;
        }
        if (Pool.SourceMask != 0 && (Pool.SourceMask & SourceBit) == 0)
        {
            return INDEX_NONE;
        }
        return (bTypeMatches ? 2 : 0) + (Pool.SourceMask != 0 ? 1 : 0);
    };

    auto IsCandidate = [this, &Slot, Speaker](FName LineId) -> const FTNWKLineRecord*
    {
        if (Slot.UsedBridges.Contains(LineId))
        {
            return nullptr;
        }
        const FTNWKLineRecord* Line = FindLine(LineId);
        // A bridge belongs to exactly one speaker; never borrow another character's.
        return (Line != nullptr && Line->Speaker == Speaker && IsConditionMet(Line->Condition)) ? Line : nullptr;
    };

    for (int32 Tier = 3; Tier >= 0; --Tier)
    {
        int32 Count = 0;
        for (const FTNWKBridgePool& Pool : Definition.BridgePools)
        {
            if (PoolTier(Pool) == Tier)
            {
                for (const FName LineId : Pool.Lines)
                {
                    Count += IsCandidate(LineId) != nullptr ? 1 : 0;
                }
            }
        }
        if (Count == 0)
        {
            continue;
        }

        int32 Pick = Slot.Random.RandRange(0, Count - 1);
        for (const FTNWKBridgePool& Pool : Definition.BridgePools)
        {
            if (PoolTier(Pool) != Tier)
            {
                continue;
            }
            for (const FName LineId : Pool.Lines)
            {
                if (const FTNWKLineRecord* Line = IsCandidate(LineId))
                {
                    if (Pick-- == 0)
                    {
                        return Line;
                    }
                }
            }
        }
    }
    return nullptr;
}

void FTNWKConversationScheduler::EndConversation(int32 SlotIndex, ETNWKConversationEndReason Reason)
{
    FSlot& Slot = Slots[SlotIndex];
    if (!Slot.bInUse)
    {
        return;
    }

    const FTNWKConversationHandle Handle = MakeHandle(SlotIndex);
    if (Slot.Voice != TNWKInvalidVoiceId)
    {
        if (Backend.IsValid())
        {
            Backend->StopNow(Slot.Voice, Tuning.StopFadeSeconds);
        }
        if (Slot.bVoiceStarted)
        {
            FTNWKLineEvent LineEvent;
            LineEvent.Handle = Handle;
            LineEvent.ConversationId = Slot.Definition->ConversationId;
            LineEvent.LineId = Slot.VoiceLineId;
            LineEvent.Speaker = Slot.VoiceSpeaker;
            LineEvent.Kind = Slot.VoiceKind;
            LineEvent.BeatIndex = Slot.CurrentBeat;
            LineEvent.EndReason = ETNWKLineEndReason::Stopped;
            LineEvent.EndPositionSeconds = static_cast<float>(Now - Slot.VoiceStartTime);
            QueueEvent(EEventKind::LineEnded, LineEvent);
        }
    }

    FTNWKConversationEndEvent Event;
    Event.Handle = Handle;
    Event.ConversationId = Slot.Definition->ConversationId;
    Event.Reason = Reason;
    Event.LinesPlayed = Slot.LinesPlayed;
    Event.BridgesUsed = Slot.BridgesUsed;
    QueueEvent(EEventKind::Ended, Event);

    UE_LOG(LogTNWKDialogue, Log, TEXT("End %s (%s, %d lines, %d bridges)"), *Event.ConversationId.ToString(),
        *UEnum::GetValueAsString(Reason), Event.LinesPlayed, Event.BridgesUsed);

    const int32 NextSerial = Slot.Serial + 1;
    Slot = FSlot();
    Slot.Serial = NextSerial;

    RecomputeBlocking();
}

void FTNWKConversationScheduler::RecomputeBlocking()
{
    using TNWKConversationScheduler::SharesParticipant;
    const int32 Bit = TNWKInterruptBit(ETNWKInterruptSource::HigherPriorityConversation);
    for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
    {
        const FSlot& Slot = Slots[SlotIndex];
        if (!Slot.bInUse)
        {
            continue;
        }
        bool bBlocked = false;
        for (int32 OtherIndex = 0; OtherIndex < Slots.Num() && !bBlocked; ++OtherIndex)
        {
            const FSlot& Other = Slots[OtherIndex];
            if (OtherIndex == SlotIndex || !Other.bInUse || !SharesParticipant(*Slot.Definition, *Other.Definition))
            {
                continue;
            }
            const ETNWKPriorityClass Mine = Slot.Definition->Priority;
            const ETNWKPriorityClass Theirs = Other.Definition->Priority;
            bBlocked = Theirs > Mine || (Theirs == Mine && Other.StartOrder < Slot.StartOrder);
        }

        const bool bHeld = (Slot.ActiveSources & Bit) != 0;
        if (bBlocked && !bHeld)
        {
            InterruptSlot(SlotIndex, ETNWKInterruptSource::HigherPriorityConversation);
        }
        else if (!bBlocked && bHeld)
        {
            ResumeSlot(SlotIndex, ETNWKInterruptSource::HigherPriorityConversation);
        }
    }
}

void FTNWKConversationScheduler::UpdateRanges()
{
    if (Locator == nullptr)
    {
        return;
    }
    const int32 Bit = TNWKInterruptBit(ETNWKInterruptSource::OutOfRange);
    for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
    {
        const FSlot& Slot = Slots[SlotIndex];
        if (!Slot.bInUse || Slot.Params.Listener.IsNone() || Slot.Definition->RangeCm <= 0.f)
        {
            continue;
        }
        FVector ListenerLocation;
        if (!Locator->GetParticipantLocation(Slot.Params.Listener, ListenerLocation))
        {
            continue;
        }

        double NearestSquared = TNumericLimits<double>::Max();
        for (const FName Participant : Slot.Definition->Participants)
        {
            FVector Location;
            if (Participant != Slot.Params.Listener && Locator->GetParticipantLocation(Participant, Location))
            {
                NearestSquared = FMath::Min(NearestSquared, FVector::DistSquared(ListenerLocation, Location));
            }
        }
        if (NearestSquared == TNumericLimits<double>::Max())
        {
            continue;
        }

        const double Range = Slot.Definition->RangeCm;
        const double OuterRange = Range + Slot.Definition->RangeHysteresisCm;
        const bool bOut = (Slot.ActiveSources & Bit) != 0;
        if (!bOut && NearestSquared > OuterRange * OuterRange)
        {
            InterruptSlot(SlotIndex, ETNWKInterruptSource::OutOfRange);
        }
        else if (bOut && NearestSquared <= Range * Range)
        {
            ResumeSlot(SlotIndex, ETNWKInterruptSource::OutOfRange);
        }
    }
}

void FTNWKConversationScheduler::EmitLineStarted(int32 SlotIndex, const FTNWKLineRecord& Line)
{
    FSlot& Slot = Slots[SlotIndex];
    const FTNWKConversationDefinition& Definition = *Slot.Definition;
    const FTNWKConversationHandle Handle = MakeHandle(SlotIndex);

    FTNWKLineEvent LineEvent;
    LineEvent.Handle = Handle;
    LineEvent.ConversationId = Definition.ConversationId;
    LineEvent.LineId = Line.LineId;
    LineEvent.Speaker = Line.Speaker;
    LineEvent.Addressee = Line.Addressee;
    LineEvent.GestureHint = Line.GestureHint;
    LineEvent.Delivery = Line.Delivery;
    LineEvent.Kind = Slot.VoiceKind;
    LineEvent.BeatIndex = Slot.CurrentBeat;
    LineEvent.DurationSeconds = Line.DurationSeconds;
    QueueEvent(EEventKind::LineStarted, LineEvent);

    FTNWKSubtitleEvent Subtitle;
    Subtitle.Handle = Handle;
    Subtitle.LineId = Line.LineId;
    Subtitle.Speaker = Line.Speaker;
    Subtitle.TextKey = Line.TextKey;
    Subtitle.Text = Line.Text;
    Subtitle.Delivery = Line.Delivery;
    Subtitle.Channel = ETNWKSubtitleChannel::Focus;
    Subtitle.DurationSeconds = Line.DurationSeconds;
    QueueEvent(EEventKind::Subtitle, Subtitle);

    // Every line the director plays is logged (US-AUD-03 criterion 5).
    UE_LOG(LogTNWKDialogue, Log, TEXT("Line %s %s (%s)"), *Definition.ConversationId.ToString(), *Line.LineId.ToString(),
        *UEnum::GetValueAsString(Slot.VoiceKind));

    // Gaze: the speaker looks at the addressee at once; listeners turn after 200 to 400 ms. Authored looks win.
    FName Addressee = Line.Addressee;
    if (Addressee.IsNone())
    {
        if (!Slot.Params.Listener.IsNone() && Slot.Params.Listener != Line.Speaker)
        {
            Addressee = Slot.Params.Listener;
        }
        else
        {
            for (const FName Participant : Definition.Participants)
            {
                if (Participant != Line.Speaker)
                {
                    Addressee = Participant;
                    break;
                }
            }
        }
    }
    if (!Addressee.IsNone() && !AuthoredGaze.Contains(Line.Speaker))
    {
        FTNWKGazeRequest Gaze;
        Gaze.Handle = Handle;
        Gaze.Participant = Line.Speaker;
        Gaze.LookAt = Addressee;
        QueueEvent(EEventKind::Gaze, Gaze);
    }
    for (const FName Participant : Definition.Participants)
    {
        if (Participant == Line.Speaker || AuthoredGaze.Contains(Participant))
        {
            continue;
        }
        FTNWKGazeRequest Gaze;
        Gaze.Handle = Handle;
        Gaze.Participant = Participant;
        Gaze.LookAt = Line.Speaker;
        Gaze.DelaySeconds = Slot.Random.FRandRange(Tuning.ListenerGazeDelayMinSeconds, Tuning.ListenerGazeDelayMaxSeconds);
        QueueEvent(EEventKind::Gaze, Gaze);
    }
}

void FTNWKConversationScheduler::CutVoice(int32 SlotIndex)
{
    FSlot& Slot = Slots[SlotIndex];
    if (Slot.Voice == TNWKInvalidVoiceId)
    {
        return;
    }
    if (Backend.IsValid())
    {
        Backend->StopNow(Slot.Voice, Tuning.StopFadeSeconds);
    }
    if (Slot.bVoiceStarted)
    {
        FTNWKLineEvent Event;
        Event.Handle = MakeHandle(SlotIndex);
        Event.ConversationId = Slot.Definition->ConversationId;
        Event.LineId = Slot.VoiceLineId;
        Event.Speaker = Slot.VoiceSpeaker;
        Event.Kind = Slot.VoiceKind;
        Event.BeatIndex = Slot.CurrentBeat;
        Event.EndReason = ETNWKLineEndReason::Stopped;
        Event.EndPositionSeconds = static_cast<float>(Now - Slot.VoiceStartTime);
        QueueEvent(EEventKind::LineEnded, Event);
    }
    // Detach: the backend's later finish callback finds no slot for this voice and is ignored.
    Slot.Voice = TNWKInvalidVoiceId;
    Slot.VoiceLineId = NAME_None;
    Slot.VoiceSpeaker = NAME_None;
    Slot.bVoiceStarted = false;
}

void FTNWKConversationScheduler::FillProgress(int32 SlotIndex, FTNWKConversationProgress& OutProgress) const
{
    const FSlot& Slot = Slots[SlotIndex];
    OutProgress = FTNWKConversationProgress();
    OutProgress.Handle = MakeHandle(SlotIndex);
    OutProgress.ConversationId = Slot.Definition->ConversationId;
    OutProgress.Priority = Slot.Definition->Priority;
    OutProgress.State = Slot.State;
    OutProgress.CurrentBeat = Slot.CurrentBeat;
    OutProgress.LineInBeat = Slot.LineInBeat;
    OutProgress.LastCompletedBeat = Slot.LastCompletedBeat;
    OutProgress.LinesPlayed = Slot.LinesPlayed;
    OutProgress.BridgesUsed = Slot.BridgesUsed;
    OutProgress.ActiveSourceMask = Slot.ActiveSources;
    OutProgress.CurrentLineId = Slot.VoiceLineId;
}

// ---------------------------------------------------------------------------------------------------------------
// Helpers

int32 FTNWKConversationScheduler::ResolveSlot(FTNWKConversationHandle Handle) const
{
    if (!Slots.IsValidIndex(Handle.Index))
    {
        return INDEX_NONE;
    }
    const FSlot& Slot = Slots[Handle.Index];
    return (Slot.bInUse && Slot.Serial == Handle.Serial) ? Handle.Index : INDEX_NONE;
}

FTNWKConversationHandle FTNWKConversationScheduler::MakeHandle(int32 SlotIndex) const
{
    FTNWKConversationHandle Handle;
    Handle.Index = SlotIndex;
    Handle.Serial = Slots[SlotIndex].Serial;
    return Handle;
}

const FTNWKLineRecord* FTNWKConversationScheduler::FindLine(FName LineId) const
{
    return (LineSource != nullptr && !LineId.IsNone()) ? LineSource->FindLine(LineId) : nullptr;
}

bool FTNWKConversationScheduler::IsConditionMet(FName ConditionId) const
{
    return ConditionId.IsNone() || ConditionEvaluator == nullptr || ConditionEvaluator->IsConditionMet(ConditionId);
}

bool FTNWKConversationScheduler::IsSpeakerBusy(FName Speaker, int32 ExceptSlot) const
{
    for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
    {
        const FSlot& Slot = Slots[SlotIndex];
        if (SlotIndex != ExceptSlot && Slot.bInUse && Slot.Voice != TNWKInvalidVoiceId && Slot.VoiceSpeaker == Speaker)
        {
            return true;
        }
    }
    return false;
}

bool FTNWKConversationScheduler::AnyThreatAffects(const FSlot& Slot) const
{
    for (const FActiveThreat& Threat : Threats)
    {
        if (Threat.Participants.Num() == 0)
        {
            return true;
        }
        for (const FName Participant : Threat.Participants)
        {
            if (Slot.Definition->Participants.Contains(Participant))
            {
                return true;
            }
        }
    }
    return false;
}

bool FTNWKConversationScheduler::CanThreatInterrupt(const FSlot& Slot) const
{
    return (Tuning.ThreatInterruptsClassMask & TNWKPriorityBit(Slot.Definition->Priority)) != 0;
}

float FTNWKConversationScheduler::EffectiveChoiceTimeout(const FSlot& Slot, const FTNWKConversationChoice& Choice) const
{
    if (Choice.TimeoutSeconds <= 0.f || Tuning.UntimedChoiceMissions.Contains(Slot.Definition->MissionId))
    {
        return 0.f;
    }
    return Choice.TimeoutSeconds;
}

template <typename EventType>
void FTNWKConversationScheduler::QueueEvent(EEventKind Kind, const EventType& Event)
{
    FQueuedEvent& Queued = PendingEvents.AddDefaulted_GetRef();
    Queued.Kind = Kind;
    Queued.Payload.template Set<EventType>(Event);
}

void FTNWKConversationScheduler::FlushIfIdle()
{
    if (!bInTick)
    {
        FlushEvents();
    }
}

void FTNWKConversationScheduler::FlushEvents()
{
    if (bFlushing)
    {
        return;
    }
    TGuardValue<bool> FlushGuard(bFlushing, true);

    // Index loop: a listener may call back into the director and append more events, which this loop then sends.
    for (int32 Index = 0; Index < PendingEvents.Num(); ++Index)
    {
        const FQueuedEvent Event = MoveTemp(PendingEvents[Index]);
        switch (Event.Kind)
        {
        case EEventKind::LineStarted:
            OnLineStarted.Broadcast(Event.Payload.Get<FTNWKLineEvent>());
            break;
        case EEventKind::LineEnded:
            OnLineEnded.Broadcast(Event.Payload.Get<FTNWKLineEvent>());
            break;
        case EEventKind::Subtitle:
            OnSubtitle.Broadcast(Event.Payload.Get<FTNWKSubtitleEvent>());
            break;
        case EEventKind::ChoiceOffered:
            OnChoiceOffered.Broadcast(Event.Payload.Get<FTNWKChoiceOfferedEvent>());
            break;
        case EEventKind::ChoiceResolved:
            OnChoiceResolved.Broadcast(Event.Payload.Get<FTNWKChoiceResolvedEvent>());
            break;
        case EEventKind::Interrupted:
            OnInterrupted.Broadcast(Event.Payload.Get<FTNWKInterruptEvent>());
            break;
        case EEventKind::Resumed:
            OnResumed.Broadcast(Event.Payload.Get<FTNWKResumeEvent>());
            break;
        case EEventKind::Ended:
            OnEnded.Broadcast(Event.Payload.Get<FTNWKConversationEndEvent>());
            break;
        case EEventKind::Gaze:
            OnGazeRequested.Broadcast(Event.Payload.Get<FTNWKGazeRequest>());
            break;
        default:
            break;
        }
    }
    PendingEvents.Reset();
}
