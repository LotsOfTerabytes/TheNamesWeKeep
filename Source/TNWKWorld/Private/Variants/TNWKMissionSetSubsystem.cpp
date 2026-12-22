#include "Variants/TNWKMissionSetSubsystem.h"

#include "ChangePolicy/TNWKNeverInViewMonitor.h"
#include "ChangePolicy/TNWKWorldChangeSubsystem.h"
#include "ChangePolicy/TNWKWorldDataLayers.h"
#include "Engine/World.h"
#include "WorldState/TNWKWorldStateLog.h"

namespace TNWKMissionSets
{
    /** The outgoing mission's and the incoming one's (US-WLD-04, budgets). */
    constexpr int32 MaxResident = 2;
}

const TCHAR* LexToString(ETNWKMissionSetState State)
{
    switch (State)
    {
    case ETNWKMissionSetState::Unloaded: return TEXT("Unloaded");
    case ETNWKMissionSetState::Prefetched: return TEXT("Prefetched");
    case ETNWKMissionSetState::Activating: return TEXT("Activating");
    case ETNWKMissionSetState::Active: return TEXT("Active");
    case ETNWKMissionSetState::Releasing: return TEXT("Releasing");
    default: return TEXT("Unknown");
    }
}

UTNWKMissionSetSubsystem* UTNWKMissionSetSubsystem::Get(const UWorld* World)
{
    return World ? World->GetSubsystem<UTNWKMissionSetSubsystem>() : nullptr;
}

bool UTNWKMissionSetSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

FName UTNWKMissionSetSubsystem::GetMissionOf(FName SetName)
{
    TArray<FString> Parts;
    SetName.ToString().ParseIntoArray(Parts, TEXT("_"), false);
    if (Parts.Num() < 3 || !Parts[0].Equals(TEXT("M"), ESearchCase::IgnoreCase))
    {
        return NAME_None;
    }
    // A companion's mission has three parts, `A_ROSA_1`.
    if (Parts[1].Equals(TEXT("A"), ESearchCase::IgnoreCase))
    {
        return Parts.Num() >= 5 && Parts[3].IsNumeric() ? FName(*(Parts[1] + TEXT("_") + Parts[2] + TEXT("_") + Parts[3])) : NAME_None;
    }
    // `C4_04` has a part of digits after it; `P01` and `E03` don't.
    if (Parts[2].IsNumeric())
    {
        return Parts.Num() >= 4 ? FName(*(Parts[1] + TEXT("_") + Parts[2])) : NAME_None;
    }
    return FName(*Parts[1]);
}

bool UTNWKMissionSetSubsystem::RegisterSet(FName SetName, FTNWKMissionSetHooks&& Hooks)
{
    if (GetMissionOf(SetName).IsNone())
    {
        UE_LOG(LogTNWKWorldState, Error, TEXT("'%s' isn't a mission set's name: M_<MissionId>_<Name>."), *SetName.ToString());
        return false;
    }
    Sets.FindOrAdd(SetName).Hooks = MoveTemp(Hooks);
    return true;
}

bool UTNWKMissionSetSubsystem::Prefetch(FName SetName)
{
    if (GetMissionOf(SetName).IsNone())
    {
        return false;
    }
    FSet& Set = Sets.FindOrAdd(SetName);
    if (Set.State == ETNWKMissionSetState::Unloaded && TNWKWorldDataLayers::SetState(*GetWorld(), SetName, EDataLayerRuntimeState::Loaded))
    {
        Set.State = ETNWKMissionSetState::Prefetched;
    }
    return Set.State != ETNWKMissionSetState::Unloaded;
}

bool UTNWKMissionSetSubsystem::Activate(FName SetName)
{
    const FName Mission = GetMissionOf(SetName);
    if (Mission.IsNone())
    {
        UE_LOG(LogTNWKWorldState, Error, TEXT("'%s' isn't a mission set's name: M_<MissionId>_<Name>."), *SetName.ToString());
        return false;
    }
    UTNWKWorldChangeSubsystem* Changes = UTNWKWorldChangeSubsystem::Get(GetWorld());
    const FName Running = Changes ? Changes->GetRunningMission() : NAME_None;
    if (Mission != Running)
    {
        UE_LOG(LogTNWKWorldState, Error, TEXT("Mission set %s belongs to %s, but %s is running; it stays out."), *SetName.ToString(),
            *Mission.ToString(), Running.IsNone() ? TEXT("no mission") : *Running.ToString());
        return false;
    }

    FSet& Set = Sets.FindOrAdd(SetName);
    if (Set.State == ETNWKMissionSetState::Active || Set.State == ETNWKMissionSetState::Activating)
    {
        return true;
    }
    if (Set.State == ETNWKMissionSetState::Releasing)
    {
        // Still standing: a restart takes it back as it is.
        Changes->Cancel(SetName);
        Set.State = ETNWKMissionSetState::Active;
        return true;
    }
    Set.State = ETNWKMissionSetState::Activating;
    if (GetResidentCount() > TNWKMissionSets::MaxResident)
    {
        UE_LOG(LogTNWKWorldState, Warning, TEXT("%d mission sets are in memory; the budget is %d."), GetResidentCount(), TNWKMissionSets::MaxResident);
    }
    SubmitChange(SetName, true);
    return true;
}

void UTNWKMissionSetSubsystem::Release(FName SetName)
{
    FSet* Set = Sets.Find(SetName);
    UTNWKWorldChangeSubsystem* Changes = UTNWKWorldChangeSubsystem::Get(GetWorld());
    if (!Set || !Changes)
    {
        return;
    }
    switch (Set->State)
    {
    case ETNWKMissionSetState::Activating:
        // Never shown, so it can simply go.
        Changes->Cancel(SetName);
        [[fallthrough]];
    case ETNWKMissionSetState::Prefetched:
        TNWKWorldDataLayers::SetState(*GetWorld(), SetName, EDataLayerRuntimeState::Unloaded);
        Set->State = ETNWKMissionSetState::Unloaded;
        break;
    case ETNWKMissionSetState::Active:
        Set->State = ETNWKMissionSetState::Releasing;
        SubmitChange(SetName, false);
        break;
    default:
        break;
    }
}

void UTNWKMissionSetSubsystem::ReleaseFinishedMissions()
{
    const UTNWKWorldChangeSubsystem* Changes = UTNWKWorldChangeSubsystem::Get(GetWorld());
    const FName Running = Changes ? Changes->GetRunningMission() : NAME_None;
    TArray<FName, TInlineAllocator<8>> Finished;
    for (const TPair<FName, FSet>& Pair : Sets)
    {
        const bool bShown = Pair.Value.State == ETNWKMissionSetState::Active || Pair.Value.State == ETNWKMissionSetState::Activating;
        // A prefetched set waits for its mission.
        if (bShown && GetMissionOf(Pair.Key) != Running)
        {
            Finished.Add(Pair.Key);
        }
    }
    for (const FName& SetName : Finished)
    {
        Release(SetName);
    }
}

void UTNWKMissionSetSubsystem::SubmitChange(FName SetName, bool bActivate)
{
    UTNWKWorldChangeSubsystem* Changes = UTNWKWorldChangeSubsystem::Get(GetWorld());
    if (!Changes)
    {
        return;
    }
    const FBox Bounds = Sets.FindChecked(SetName).Hooks.Bounds;
    FTNWKWorldChange Change;
    Change.Id = SetName;
    Change.Trigger = Bounds.IsValid ? ETNWKChangeTrigger::OutOfSight : ETNWKChangeTrigger::NextCover;
    Change.Bounds = Bounds;
    Change.Apply = [WeakThis = TWeakObjectPtr<UTNWKMissionSetSubsystem>(this), SetName, bActivate]()
    {
        if (UTNWKMissionSetSubsystem* Self = WeakThis.Get())
        {
            if (bActivate)
            {
                Self->ApplyActive(SetName);
            }
            else
            {
                Self->ApplyReleased(SetName);
            }
        }
    };
    Changes->Submit(MoveTemp(Change));
    if (Changes->IsPending(SetName))
    {
        UE_LOG(LogTNWKWorldState, Log, TEXT("Mission set %s waits to %s where nobody sees it."), *SetName.ToString(), bActivate ? TEXT("come in") : TEXT("go"));
    }
}

void UTNWKMissionSetSubsystem::ApplyActive(FName SetName)
{
    FSet& Set = Sets.FindChecked(SetName);
    if (UTNWKNeverInViewMonitor* Monitor = UTNWKNeverInViewMonitor::Get(GetWorld()))
    {
        Monitor->ReportChange(SetName, Set.Hooks.Bounds, TEXT("MissionSet"));
    }
    const bool bLayer = TNWKWorldDataLayers::SetState(*GetWorld(), SetName, EDataLayerRuntimeState::Activated);
    if (!bLayer && !Set.Hooks.OnActivate)
    {
        UE_LOG(LogTNWKWorldState, Log, TEXT("Mission set %s isn't built yet: this map has no layer of that name."), *SetName.ToString());
    }
    Set.State = ETNWKMissionSetState::Active;
    // A copy: the hook may register sets of its own.
    const TFunction<void()> Hook = Set.Hooks.OnActivate;
    if (Hook)
    {
        Hook();
    }
}

void UTNWKMissionSetSubsystem::ApplyReleased(FName SetName)
{
    FSet& Set = Sets.FindChecked(SetName);
    if (UTNWKNeverInViewMonitor* Monitor = UTNWKNeverInViewMonitor::Get(GetWorld()))
    {
        Monitor->ReportChange(SetName, Set.Hooks.Bounds, TEXT("MissionSet"));
    }
    TNWKWorldDataLayers::SetState(*GetWorld(), SetName, EDataLayerRuntimeState::Unloaded);
    Set.State = ETNWKMissionSetState::Unloaded;
    const TFunction<void()> Hook = Set.Hooks.OnRelease;
    if (Hook)
    {
        Hook();
    }
}

ETNWKMissionSetState UTNWKMissionSetSubsystem::GetState(FName SetName) const
{
    const FSet* Set = Sets.Find(SetName);
    return Set ? Set->State : ETNWKMissionSetState::Unloaded;
}

int32 UTNWKMissionSetSubsystem::GetResidentCount() const
{
    int32 Count = 0;
    for (const TPair<FName, FSet>& Pair : Sets)
    {
        Count += Pair.Value.State != ETNWKMissionSetState::Unloaded ? 1 : 0;
    }
    return Count;
}
