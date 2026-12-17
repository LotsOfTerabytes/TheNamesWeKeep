// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01).

#include "Scene/TNWKSceneRules.h"

#include "GameFramework/Actor.h"
#include "Scene/TNWKSceneAsset.h"
#include "Scene/TNWKSceneInterfaces.h"
#include "Scene/TNWKSceneLimits.h"

// ---------------------------------------------------------------------------------------------------------------------
// FTNWKCastBindingResult

const FTNWKBoundCastMember* FTNWKCastBindingResult::FindRole(FName Role) const
{
    return Bound.FindByPredicate([Role](const FTNWKBoundCastMember& Member) { return Member.Role == Role; });
}

AActor* FTNWKCastBindingResult::FindActor(FName Role) const
{
    const FTNWKBoundCastMember* Member = FindRole(Role);
    return Member ? Member->Actor.Get() : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------
// FTNWKLineGateTracker

void FTNWKLineGateTracker::Reset(TConstArrayView<FTNWKSceneLineGate> InGates)
{
    Gates = TArray<FTNWKSceneLineGate>(InGates.GetData(), InGates.Num());
    Gates.StableSort([](const FTNWKSceneLineGate& A, const FTNWKSceneLineGate& B) { return A.AtSeconds < B.AtSeconds; });
    FinishedLines.Reset();
    NextGate = 0;
}

void FTNWKLineGateTracker::MarkLineFinished(FName ConversationId, FName LineId)
{
    FinishedLines.Add(TPair<FName, FName>(ConversationId, LineId));
}

void FTNWKLineGateTracker::PassGatesBefore(double Seconds)
{
    while (Gates.IsValidIndex(NextGate) && Gates[NextGate].AtSeconds < Seconds)
    {
        ++NextGate;
    }
}

const FTNWKSceneLineGate* FTNWKLineGateTracker::FindBlockingGate(double Seconds)
{
    while (Gates.IsValidIndex(NextGate) && Gates[NextGate].AtSeconds <= Seconds)
    {
        const FTNWKSceneLineGate& Gate = Gates[NextGate];
        if (!FinishedLines.Contains(TPair<FName, FName>(Gate.ConversationId, Gate.LineId)))
        {
            return &Gate;
        }
        ++NextGate;
    }
    return nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------
// FTNWKScenePlaybackRules

FTNWKSceneSnapshot FTNWKScenePlaybackRules::TakeSnapshot(const UTNWKSceneAsset& Scene, const ITNWKSceneStoryReader* Story)
{
    FTNWKSceneSnapshot Snapshot;
    if (!Story)
    {
        return Snapshot;
    }

    Snapshot.bFromStory = true;
    Snapshot.CurrentBeat = Story->GetCurrentBeat();
    Snapshot.StoryDate = Story->GetStoryDate();
    Snapshot.Outcomes.Reserve(Scene.ReadsOutcomeKeys.Num());
    for (const FName Key : Scene.ReadsOutcomeKeys)
    {
        TOptional<FString> Value = Story->GetOutcome(Key);
        if (Value.IsSet())
        {
            Snapshot.Outcomes.Add(Key, MoveTemp(Value.GetValue()));
        }
    }
    Snapshot.ObjectVariants.Reserve(Scene.ReadsObjectIds.Num());
    for (const FName ObjectId : Scene.ReadsObjectIds)
    {
        Snapshot.ObjectVariants.Add(ObjectId, Story->ResolveObject(ObjectId));
    }
    return Snapshot;
}

bool FTNWKScenePlaybackRules::EvaluateCondition(const FTNWKSceneCondition& Condition, const FTNWKSceneSnapshot& Snapshot)
{
    bool bIsSet = false;
    FString Value;
    switch (Condition.Source)
    {
    case ETNWKSceneConditionSource::Outcome:
        if (const FString* Found = Snapshot.FindOutcome(Condition.Key))
        {
            bIsSet = true;
            Value = *Found;
        }
        break;
    case ETNWKSceneConditionSource::ObjectVariant:
    {
        const FName Variant = Snapshot.FindObjectVariant(Condition.Key);
        bIsSet = !Variant.IsNone();
        Value = bIsSet ? Variant.ToString() : FString();
        break;
    }
    case ETNWKSceneConditionSource::Beat:
        bIsSet = !Snapshot.CurrentBeat.IsNone();
        Value = bIsSet ? Snapshot.CurrentBeat.ToString() : FString();
        break;
    default:
        break;
    }

    switch (Condition.Op)
    {
    case ETNWKSceneConditionOp::Equals:
        return bIsSet && Value.Equals(Condition.Value, ESearchCase::IgnoreCase);
    case ETNWKSceneConditionOp::NotEquals:
        return !bIsSet || !Value.Equals(Condition.Value, ESearchCase::IgnoreCase);
    case ETNWKSceneConditionOp::IsSet:
        return bIsSet;
    case ETNWKSceneConditionOp::IsUnset:
        return !bIsSet;
    default:
        return false;
    }
}

FName FTNWKScenePlaybackRules::SelectVariant(const UTNWKSceneAsset& Scene, const FTNWKSceneSnapshot& Snapshot)
{
    for (const FTNWKSceneVariantRule& Rule : Scene.VariantRules)
    {
        bool bAllHold = true;
        for (const FTNWKSceneCondition& Condition : Rule.AllOf)
        {
            if (!EvaluateCondition(Condition, Snapshot))
            {
                bAllHold = false;
                break;
            }
        }
        if (bAllHold && !Rule.VariantId.IsNone())
        {
            return Rule.VariantId;
        }
    }
    return Scene.DefaultVariant;
}

FTNWKCastBindingResult FTNWKScenePlaybackRules::BindCast(TConstArrayView<FTNWKSceneCastSlot> Slots, TFunctionRef<AActor*(FName Role)> Lookup)
{
    FTNWKCastBindingResult Result;
    Result.Bound.Reserve(FMath::Min(Slots.Num(), TNWKScene::MaxCast));
    TMap<const AActor*, FName> RoleOfActor;

    for (int32 Index = 0; Index < Slots.Num(); ++Index)
    {
        const FTNWKSceneCastSlot& Slot = Slots[Index];
        if (Index >= TNWKScene::MaxCast || Slot.Role.IsNone() || Slot.BindingTag.IsNone())
        {
            Result.InvalidSlots.Add(Slot.Role.IsNone() ? FName(*FString::Printf(TEXT("Slot%d"), Index)) : Slot.Role);
            continue;
        }

        AActor* Actor = Lookup(Slot.Role);
        if (!IsValid(Actor))
        {
            (Slot.bRequired ? Result.MissingRequired : Result.MissingOptional).Add(Slot.Role);
            continue;
        }
        if (RoleOfActor.Contains(Actor))
        {
            Result.DuplicateActorRoles.Add(Slot.Role);
            continue;
        }
        RoleOfActor.Add(Actor, Slot.Role);

        FTNWKBoundCastMember& Member = Result.Bound.AddDefaulted_GetRef();
        Member.Role = Slot.Role;
        Member.BindingTag = Slot.BindingTag;
        Member.Actor = Actor;
        Member.bSpeaker = Slot.bSpeaker;
    }
    return Result;
}

FTNWKSkipResult FTNWKScenePlaybackRules::EvaluateSkip(const UTNWKSceneAsset& Scene, bool bSeenBefore, double NowSeconds, double EndSeconds)
{
    FTNWKSkipResult Result;
    if (!Scene.bSkippableWhenSeen || Scene.bSeamless)
    {
        Result.Decision = ETNWKSkipDecision::NotSkippable;
        return Result;
    }
    if (!bSeenBefore)
    {
        Result.Decision = ETNWKSkipDecision::NotSeenBefore;
        return Result;
    }

    for (int32 Index = 0; Index < Scene.InteractiveSpans.Num(); ++Index)
    {
        const FTNWKSceneInteractiveSpan& Span = Scene.InteractiveSpans[Index];
        if (NowSeconds >= Span.StartSeconds && NowSeconds < Span.EndSeconds)
        {
            Result.Decision = ETNWKSkipDecision::InsideInteractiveSpan;
            return Result;
        }
        if (Span.StartSeconds > NowSeconds)
        {
            Result.Decision = ETNWKSkipDecision::Allowed;
            Result.TargetSeconds = Span.StartSeconds;
            Result.StopsAtSpan = Index;
            return Result;
        }
    }

    if (EndSeconds <= NowSeconds)
    {
        Result.Decision = ETNWKSkipDecision::NothingToSkip;
        return Result;
    }
    Result.Decision = ETNWKSkipDecision::Allowed;
    Result.TargetSeconds = EndSeconds;
    Result.StopsAtSpan = INDEX_NONE;
    return Result;
}

const FTNWKMusicSilenceWindow* FTNWKScenePlaybackRules::FindSilenceWindow(TConstArrayView<FTNWKMusicSilenceWindow> Windows, double Seconds)
{
    for (const FTNWKMusicSilenceWindow& Window : Windows)
    {
        if (Seconds >= Window.StartSeconds && Seconds < Window.EndSeconds)
        {
            return &Window;
        }
    }
    return nullptr;
}

double FTNWKScenePlaybackRules::ComputeHandoffBlendSeconds(double AngleDegrees, double DistanceCm)
{
    // Proposed curve: half a second for a camera already in place, up to 0.6 s more for a half turn and 0.4 s more
    // for 5 m of travel. Clamped to CIN-02's 0.5 to 1.5 s.
    const double Turn = FMath::Clamp(FMath::Abs(AngleDegrees) / 180.0, 0.0, 1.0);
    const double Travel = FMath::Clamp(FMath::Max(DistanceCm, 0.0) / 500.0, 0.0, 1.0);
    const double Seconds = TNWKScene::MinHandoffBlendSeconds + 0.6 * Turn + 0.4 * Travel;
    return FMath::Clamp(Seconds, TNWKScene::MinHandoffBlendSeconds, TNWKScene::MaxHandoffBlendSeconds);
}
