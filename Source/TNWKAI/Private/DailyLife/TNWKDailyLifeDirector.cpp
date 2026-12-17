// The Names We Keep: an unofficial fan concept. Original work.

#include "DailyLife/TNWKDailyLifeDirector.h"

#include "DailyLife/TNWKDailyLifeLog.h"
#include "DailyLife/TNWKStoryReactionTable.h"
#include "Templates/TypeHash.h"

using namespace TNWK::DailyLife;

FTNWKDailyLifeDirector::FTNWKDailyLifeDirector()
{
    Agents.Reserve(ReservedAgents);
    SortedResidents.Reserve(ReservedAgents);
    Yields.Reserve(ReservedYields);
    Acknowledgements.Reserve(ReservedAcknowledgements);
    Rules.Reserve(32);
    Log.SetNum(RoutineLogCapacity);
}

void FTNWKDailyLifeDirector::SetStoryView(TSharedPtr<ITNWKDailyLifeStoryView> InStory)
{
    Story = MoveTemp(InStory);
    bHasSeenRevision = false;
}

void FTNWKDailyLifeDirector::SetReactionRules(TConstArrayView<FTNWKStoryReactionRule> InRules)
{
    Rules.Reset();
    for (const FTNWKStoryReactionRule& Rule : InRules)
    {
        FRuleCache& Cache = Rules.AddDefaulted_GetRef();
        Cache.Rule = &Rule;
        Cache.Hash = StableNameHash(Rule.RuleId.IsNone() ? Rule.AcknowledgementId : Rule.RuleId);
    }
    for (FAgentRecord& Record : Agents)
    {
        Record.bStoryDirty = true;
    }
}

// ---- Residents -----------------------------------------------------------------------------------

bool FTNWKDailyLifeDirector::RegisterAgent(ITNWKDailyLifeAgent* Agent)
{
    if (Agent == nullptr || Agent->GetScheduleData() == nullptr)
    {
        return false;
    }
    const FName ResidentId = Agent->GetResidentId();
    if (ResidentId.IsNone())
    {
        UE_LOG(LogTNWKDailyLife, Warning, TEXT("A resident without an ID cannot join daily life."));
        return false;
    }
    if (FindAgentIndex(ResidentId) != INDEX_NONE)
    {
        UE_LOG(LogTNWKDailyLife, Warning, TEXT("Resident %s is already registered; a person exists once."), *ResidentId.ToString());
        return false;
    }

    FAgentRecord& Record = Agents.AddDefaulted_GetRef();
    Record.Agent = Agent;
    Record.Data = Agent->GetScheduleData();
    Record.ResidentId = ResidentId;
    Record.Seed = StableNameHash(ResidentId);
    Record.GateWords.SetNumZeroed(GateWordCount(*Record.Data));

    RebuildSortedResidents();
    RecountYields(Record, true);
    return true;
}

void FTNWKDailyLifeDirector::UnregisterAgent(ITNWKDailyLifeAgent* Agent)
{
    for (int32 Index = 0; Index < Agents.Num(); ++Index)
    {
        if (Agents[Index].Agent == Agent)
        {
            Agents.RemoveAtSwap(Index, 1, EAllowShrinking::No);
            RebuildSortedResidents();
            return;
        }
    }
}

int32 FTNWKDailyLifeDirector::FindAgentIndex(FName ResidentId) const
{
    for (int32 Index = 0; Index < Agents.Num(); ++Index)
    {
        if (Agents[Index].ResidentId == ResidentId)
        {
            return Index;
        }
    }
    return INDEX_NONE;
}

void FTNWKDailyLifeDirector::RebuildSortedResidents()
{
    // Registration order differs between loads; seeded picks walk residents in name order instead.
    SortedResidents.Reset();
    for (const FAgentRecord& Record : Agents)
    {
        SortedResidents.Add(Record.ResidentId);
    }
    SortedResidents.Sort([](const FName A, const FName B) { return A.Compare(B) < 0; });
}

// ---- Yields --------------------------------------------------------------------------------------

int32 FTNWKDailyLifeDirector::PushYield(FName ResidentId, ETNWKYieldReason Reason)
{
    if (ResidentId.IsNone() || Reason == ETNWKYieldReason::Count)
    {
        return 0;
    }
    FYield& Yield = Yields.AddDefaulted_GetRef();
    Yield.Token = NextToken++;
    Yield.ResidentId = ResidentId;
    Yield.Reason = Reason;
    const int32 Token = Yield.Token;

    const int32 Index = FindAgentIndex(ResidentId);
    if (Index != INDEX_NONE)
    {
        RecountYields(Agents[Index], true);
    }
    return Token;
}

bool FTNWKDailyLifeDirector::PopYield(int32 Token)
{
    for (int32 Index = 0; Index < Yields.Num(); ++Index)
    {
        if (Yields[Index].Token == Token)
        {
            const FName ResidentId = Yields[Index].ResidentId;
            Yields.RemoveAtSwap(Index, 1, EAllowShrinking::No);
            const int32 AgentIndex = FindAgentIndex(ResidentId);
            if (AgentIndex != INDEX_NONE)
            {
                RecountYields(Agents[AgentIndex], true);
            }
            return true;
        }
    }
    return false;
}

bool FTNWKDailyLifeDirector::IsYielded(FName ResidentId) const
{
    for (const FYield& Yield : Yields)
    {
        if (Yield.ResidentId == ResidentId)
        {
            return true;
        }
    }
    return false;
}

bool FTNWKDailyLifeDirector::AnyYield(const FAgentRecord& Record)
{
    for (const uint8 Count : Record.YieldCounts)
    {
        if (Count > 0)
        {
            return true;
        }
    }
    return false;
}

ETNWKYieldReason FTNWKDailyLifeDirector::StrongestYield(const FAgentRecord& Record)
{
    if (Record.YieldCounts[static_cast<int32>(ETNWKYieldReason::Scene)] > 0)
    {
        return ETNWKYieldReason::Scene;
    }
    if (Record.YieldCounts[static_cast<int32>(ETNWKYieldReason::Mission)] > 0)
    {
        return ETNWKYieldReason::Mission;
    }
    return ETNWKYieldReason::Conversation;
}

void FTNWKDailyLifeDirector::RecountYields(FAgentRecord& Record, bool bNotify)
{
    const bool bWasYielded = AnyYield(Record);
    const ETNWKYieldReason WasReason = StrongestYield(Record);

    FMemory::Memzero(Record.YieldCounts);
    for (const FYield& Yield : Yields)
    {
        if (Yield.ResidentId == Record.ResidentId)
        {
            uint8& Count = Record.YieldCounts[static_cast<int32>(Yield.Reason)];
            Count = static_cast<uint8>(FMath::Min<int32>(Count + 1, MAX_uint8));
        }
    }

    const bool bIsYielded = AnyYield(Record);
    const ETNWKYieldReason IsReason = StrongestYield(Record);
    if (!bNotify || (bWasYielded == bIsYielded && (!bIsYielded || WasReason == IsReason)))
    {
        return;
    }

    if (bIsYielded)
    {
        // A conversation pauses the person where they stand; a mission or scene takes them and frees their slot.
        const bool bKeepSlot = IsReason == ETNWKYieldReason::Conversation;
        Record.bKeepSlotWhileYielded = bKeepSlot;
        if (!bKeepSlot)
        {
            ClearOrder(Record);
        }
        Record.Agent->SetYielded(true, IsReason, bKeepSlot);
    }
    else
    {
        // Resume from the schedule as it stands now, which may be a different block from the one interrupted.
        Record.bKeepSlotWhileYielded = false;
        ClearOrder(Record);
        Record.Agent->SetYielded(false, WasReason, false);
        Record.bForceStep = true;
    }
}

// ---- Update --------------------------------------------------------------------------------------

FTNWKDailyLifeDirector::FNow FTNWKDailyLifeDirector::ReadNow() const
{
    FNow Now;
    if (!Clock.IsValid())
    {
        return Now;
    }
    const FTNWKStoryDate Date = Clock->GetStoryDate();
    Now.Query.DayNumber = DayNumberFor(Date);
    Now.Query.Season = SeasonForMonth(Date.Month);
    Now.Query.Minute = FMath::Clamp(FMath::FloorToInt(Clock->GetMinuteOfDay()), 0, TNWKMinutesPerDay - 1);
    Now.AbsMinute = Now.Query.DayNumber * TNWKMinutesPerDay + Now.Query.Minute;
    Now.bValid = true;
    return Now;
}

void FTNWKDailyLifeDirector::RefreshRevision(bool bForce)
{
    if (!Story.IsValid())
    {
        return;
    }
    const uint32 Revision = Story->GetRevision();
    if (!bForce && bHasSeenRevision && Revision == SeenRevision)
    {
        return;
    }
    SeenRevision = Revision;
    bHasSeenRevision = true;
    Acknowledgements.Reset();
    Story->GetPlayedAcknowledgements(Acknowledgements);
    for (FAgentRecord& Record : Agents)
    {
        Record.bStoryDirty = true;
    }
}

float FTNWKDailyLifeDirector::IntervalFor(ETNWKSignificanceTier Tier) const
{
    switch (Tier)
    {
    case ETNWKSignificanceTier::Full:
        return 0.0f;
    case ETNWKSignificanceTier::ReducedOnScreen:
        return Settings.OnScreenInterval;
    case ETNWKSignificanceTier::ReducedOffScreen:
        return Settings.OffScreenInterval;
    default:
        return MAX_flt;
    }
}

void FTNWKDailyLifeDirector::UpdateSignificance(FAgentRecord& Record) const
{
    if (!Viewer.bValid)
    {
        Record.bOnScreen = false;
        Record.Tier = ETNWKSignificanceTier::ReducedOffScreen;
        return;
    }

    const FVector Location = Record.Agent->GetAgentLocation();
    const FVector ToAgent = Location - Viewer.ViewLocation;
    const double ViewDistanceSq = ToAgent.SizeSquared();
    const bool bNearCamera = ViewDistanceSq <= FMath::Square(static_cast<double>(Settings.AlwaysVisibleRadius));
    Record.bOnScreen = bNearCamera || FVector::DotProduct(ToAgent.GetSafeNormal(), Viewer.ViewForward) >= Viewer.ViewConeCos;

    const double PlayerDistanceSq = FVector::DistSquared(Location, Viewer.PlayerLocation);
    if (PlayerDistanceSq <= FMath::Square(static_cast<double>(Settings.FullRadius)))
    {
        Record.Tier = ETNWKSignificanceTier::Full;
    }
    else if (Record.bOnScreen)
    {
        Record.Tier = ETNWKSignificanceTier::ReducedOnScreen;
    }
    else if (PlayerDistanceSq > FMath::Square(static_cast<double>(Settings.FrozenRadius)))
    {
        Record.Tier = ETNWKSignificanceTier::Frozen;
    }
    else
    {
        Record.Tier = ETNWKSignificanceTier::ReducedOffScreen;
    }
}

void FTNWKDailyLifeDirector::Tick(float DeltaSeconds)
{
    RefreshRevision(false);
    const FNow Now = ReadNow();
    if (!Now.bValid)
    {
        return;
    }

    for (FAgentRecord& Record : Agents)
    {
        const ETNWKSignificanceTier Previous = Record.Tier;
        UpdateSignificance(Record);
        if (Record.Tier == ETNWKSignificanceTier::Frozen)
        {
            // Off screen beyond 120 m: no update at all. A pending story change waits for the thaw.
            Record.Accumulated = 0.0f;
            continue;
        }

        const bool bThawed = Previous == ETNWKSignificanceTier::Frozen && Record.bEverPlaced;
        Record.Accumulated += DeltaSeconds;
        const bool bDue = Record.Tier == ETNWKSignificanceTier::Full || Record.Accumulated >= IntervalFor(Record.Tier);
        if (!bDue && !bThawed && !Record.bForceStep)
        {
            continue;
        }

        const float Elapsed = FMath::Max(Record.Accumulated, 0.0f);
        const bool bFirst = !Record.bEverPlaced;
        Record.Accumulated = 0.0f;
        Record.bForceStep = false;
        StepAgent(Record, Elapsed, bThawed, Now);

        if (bFirst && Record.Tier != ETNWKSignificanceTier::Full)
        {
            // Stagger reduced-rate residents so they do not all update on the same frame. A head start, never a
            // delay, so the gap to the next update stays within one interval (criterion 2's 2 s fallback holds).
            const float Phase = static_cast<float>(Record.Seed & 0xFFFFu) / 65536.0f;
            Record.Accumulated = Phase * IntervalFor(Record.Tier);
        }
    }
}

void FTNWKDailyLifeDirector::FlushStoryChanges()
{
    RefreshRevision(true);
    for (FAgentRecord& Record : Agents)
    {
        ApplyStory(Record);
    }
}

void FTNWKDailyLifeDirector::StepAgent(FAgentRecord& Record, float DeltaSeconds, bool bThawed, const FNow& Now)
{
    ++Record.UpdateCount;

    // Story changes show only out of view, under cover or at spawn (D-WS-04).
    const bool bUnseen = !Record.bOnScreen || bCover;
    if (Record.bStoryDirty && (bUnseen || !Record.bEverPlaced))
    {
        ApplyStory(Record);
    }
    if (!Record.bPresent || AnyYield(Record))
    {
        return;
    }

    FTNWKActivityOrder Desired;
    BuildOrder(Record, Now, Desired);

    // A resident nobody can see stands where the schedule puts it; a seen one walks there.
    const bool bPlace = bCover || (!Record.bOnScreen && (bThawed || !Record.bEverPlaced));
    if (!Record.bHasOrder || Desired.Key != Record.Current.Key)
    {
        IssueOrder(Record, Desired, bPlace, Now);
    }
    else if (bPlace && bThawed)
    {
        Record.Agent->ReceiveOrder(Record.Current, true);
    }
    Record.bEverPlaced = true;

    Record.Agent->UpdateRoutine(DeltaSeconds, Record.Tier);
}

void FTNWKDailyLifeDirector::ApplyStory(FAgentRecord& Record)
{
    Record.bStoryDirty = false;
    Record.bForceStep = true;
    if (!Story.IsValid())
    {
        return;
    }
    const ITNWKDailyLifeStoryView& View = *Story;
    const FTNWKResidentScheduleData& Data = *Record.Data;

    ComputeGateWords(Data, View, MakeArrayView(Record.GateWords));

    const bool bOnRoster = Data.Presence.IsUnconditional() || EvaluateGate(Data.Presence, View);
    if (bOnRoster != Record.bPresent)
    {
        Record.bPresent = bOnRoster;
        if (!bOnRoster)
        {
            ClearOrder(Record);
        }
        Record.Agent->SetPresent(bOnRoster);
    }

    Record.NumOverrides = 0;
    Record.bPauseTalk = false;
    Record.PauseTalkRadius = 0.0f;
    Record.PauseFromAbsMinute = MIN_int32;
    Record.PauseToAbsMinute = MAX_int32;

    for (int32 RuleIndex = 0; RuleIndex < Rules.Num(); ++RuleIndex)
    {
        const FRuleCache& Cache = Rules[RuleIndex];
        const FTNWKStoryReactionRule& Rule = *Cache.Rule;
        if (!Rule.Gate.IsUnconditional() && !EvaluateGate(Rule.Gate, View))
        {
            continue;
        }

        if (Rule.AcknowledgementId.IsNone())
        {
            if (IsEligibleForRule(Rule, Record.ResidentId))
            {
                AddEffect(Record, Rule, RuleIndex, MIN_int32, MAX_int32);
            }
            continue;
        }

        for (const FTNWKAcknowledgementRecord& Ack : Acknowledgements)
        {
            if (Ack.ReactionId != Rule.AcknowledgementId)
            {
                continue;
            }
            bool bApplies = false;
            if (Rule.bPickOne)
            {
                FName Picked;
                bApplies = PickResident(Cache, Ack, Picked) && Picked == Record.ResidentId;
            }
            else
            {
                bApplies = IsEligibleForRule(Rule, Record.ResidentId);
            }
            if (bApplies)
            {
                const int32 From = Ack.DayNumber * TNWKMinutesPerDay + Ack.Minute;
                AddEffect(Record, Rule, RuleIndex, From, From + FMath::Max(1, Rule.LastsMinutes));
            }
        }
    }
}

void FTNWKDailyLifeDirector::AddEffect(FAgentRecord& Record, const FTNWKStoryReactionRule& Rule, int32 RuleIndex, int32 FromAbs, int32 ToAbs) const
{
    if (Rule.Effect == ETNWKReactionEffect::PauseAmbientTalk)
    {
        Record.bPauseTalk = true;
        Record.PauseTalkRadius = FMath::Max(Record.PauseTalkRadius, Rule.AmbientTalkRadius);
        Record.PauseFromAbsMinute = FromAbs;
        Record.PauseToAbsMinute = ToAbs;
        return;
    }
    if (Record.NumOverrides >= MaxOverridesPerAgent || Rule.WhenActivity.IsNone() || Rule.ReplacementActivity.IsNone())
    {
        return;
    }
    FOverride& Override = Record.Overrides[Record.NumOverrides++];
    Override.WhenActivity = Rule.WhenActivity;
    Override.Rule = &Rule;
    Override.FromAbsMinute = FromAbs;
    Override.ToAbsMinute = ToAbs;
    Override.RuleIndex = RuleIndex;
}

bool FTNWKDailyLifeDirector::IsEligibleForRule(const FTNWKStoryReactionRule& Rule, FName ResidentId) const
{
    return Rule.Residents.Num() == 0 || Rule.Residents.Contains(ResidentId);
}

bool FTNWKDailyLifeDirector::PickResident(const FRuleCache& Cache, const FTNWKAcknowledgementRecord& Ack, FName& OutResident) const
{
    // Exactly one resident, on the roster now, chosen by the acknowledgement's journal position: loading the
    // same save twice gives the same person. Candidates not registered here (not spawned) cannot be picked.
    const TArray<FName>& Candidates = Cache.Rule->Residents.Num() > 0 ? Cache.Rule->Residents : SortedResidents;

    auto IsEligible = [this](FName Candidate)
    {
        const int32 Index = FindAgentIndex(Candidate);
        if (Index == INDEX_NONE)
        {
            return false;
        }
        const FTNWKStoryGate& Presence = Agents[Index].Data->Presence;
        return Presence.IsUnconditional() || EvaluateGate(Presence, *Story);
    };

    int32 Eligible = 0;
    for (const FName Candidate : Candidates)
    {
        Eligible += IsEligible(Candidate) ? 1 : 0;
    }
    if (Eligible == 0)
    {
        return false;
    }

    int32 Pick = static_cast<int32>(Mix(Cache.Hash ^ Mix(static_cast<uint32>(Ack.Ordinal))) % static_cast<uint32>(Eligible));
    for (const FName Candidate : Candidates)
    {
        if (IsEligible(Candidate))
        {
            if (Pick == 0)
            {
                OutResident = Candidate;
                return true;
            }
            --Pick;
        }
    }
    return false;
}

void FTNWKDailyLifeDirector::BuildOrder(const FAgentRecord& Record, const FNow& Now, FTNWKActivityOrder& OutOrder) const
{
    const FTNWKResidentScheduleData& Data = *Record.Data;
    FTNWKScheduleQuery Query = Now.Query;
    Query.ResidentSeed = Record.Seed;

    FTNWKResolvedBlock Resolved;
    const bool bBlock = ResolveBlock(Data, Query, Record.GateWords, Resolved);

    OutOrder.ResidentId = Record.ResidentId;
    OutOrder.BlockIndex = Resolved.BlockIndex;
    OutOrder.InstanceDay = Resolved.InstanceDay;
    OutOrder.StartMinute = Resolved.StartMinute;
    OutOrder.EndMinute = Resolved.EndMinute;

    TConstArrayView<FName> Interactables;
    TConstArrayView<FName> FallbackInteractables;
    FName FallbackActivity;
    FName FallbackPlace;
    int32 OverrideRule = INDEX_NONE;

    if (bBlock)
    {
        const FTNWKScheduleBlock& Block = Data.Blocks[Resolved.BlockIndex];
        OutOrder.Activity = Block.Activity;
        OutOrder.Place = Block.Place.IsNone() ? Data.HomePlace : Block.Place;
        OutOrder.Verb = Block.Verb;
        OutOrder.Source = ETNWKOrderSource::Schedule;
        Interactables = Block.Interactables;
        FallbackInteractables = Block.FallbackInteractables;
        FallbackActivity = Block.FallbackActivity;
        FallbackPlace = Block.FallbackPlace;

        for (int32 Index = 0; Index < Record.NumOverrides; ++Index)
        {
            const FOverride& Override = Record.Overrides[Index];
            if (Override.WhenActivity != Block.Activity || Now.AbsMinute < Override.FromAbsMinute || Now.AbsMinute >= Override.ToAbsMinute)
            {
                continue;
            }
            const FTNWKStoryReactionRule& Rule = *Override.Rule;
            OutOrder.Activity = Rule.ReplacementActivity;
            OutOrder.Place = Rule.ReplacementPlace.IsNone() ? OutOrder.Place : Rule.ReplacementPlace;
            OutOrder.Verb = Rule.ReplacementVerb;
            OutOrder.Source = ETNWKOrderSource::Reaction;
            Interactables = Rule.ReplacementInteractables;
            FallbackInteractables = TConstArrayView<FName>();
            FallbackActivity = Rule.ReplacementActivity;
            FallbackPlace = NAME_None;
            OverrideRule = Override.RuleIndex;
            break;
        }
    }
    else
    {
        OutOrder.Activity = Data.DefaultActivity;
        OutOrder.Place = Data.HomePlace;
        OutOrder.Source = ETNWKOrderSource::Default;
    }

    FTNWKRoutineSlot Slot;
    bool bSlot = false;
    if (Interactables.Num() > 0)
    {
        bSlot = ChooseSlot(Record, Interactables, Slot);
        if (!bSlot)
        {
            // Every preferred slot is taken or in use by the player: take the fallback (criterion 2).
            OutOrder.Source = OutOrder.Source == ETNWKOrderSource::Reaction ? ETNWKOrderSource::Reaction : ETNWKOrderSource::Fallback;
            if (!FallbackActivity.IsNone())
            {
                OutOrder.Activity = FallbackActivity;
            }
            if (!FallbackPlace.IsNone())
            {
                OutOrder.Place = FallbackPlace;
            }
            OutOrder.Verb = NAME_None;
            bSlot = FallbackInteractables.Num() > 0 && ChooseSlot(Record, FallbackInteractables, Slot);
        }
    }

    if (bSlot)
    {
        OutOrder.Slot = Slot.Handle;
        OutOrder.Target = Slot.Approach;
        OutOrder.bHasTarget = true;
    }
    else
    {
        OutOrder.Slot = FTNWKRoutineSlotHandle();
        FTransform PlaceTransform;
        OutOrder.bHasTarget = Objects.IsValid() && !OutOrder.Place.IsNone() && Objects->GetPlaceTransform(OutOrder.Place, PlaceTransform);
        OutOrder.Target = OutOrder.bHasTarget ? PlaceTransform : FTransform::Identity;
    }

    uint32 Key = GetTypeHash(OutOrder.BlockIndex);
    Key = HashCombine(Key, GetTypeHash(OutOrder.InstanceDay));
    Key = HashCombine(Key, GetTypeHash(static_cast<uint8>(OutOrder.Source)));
    Key = HashCombine(Key, GetTypeHash(OverrideRule));
    Key = HashCombine(Key, GetTypeHash(OutOrder.Activity));
    Key = HashCombine(Key, GetTypeHash(OutOrder.Place));
    Key = HashCombine(Key, GetTypeHash(OutOrder.Slot.InteractableId));
    Key = HashCombine(Key, GetTypeHash(OutOrder.Slot.SlotIndex));
    OutOrder.Key = Key;
}

bool FTNWKDailyLifeDirector::ChooseSlot(const FAgentRecord& Record, TConstArrayView<FName> Interactables, FTNWKRoutineSlot& OutSlot) const
{
    if (!Objects.IsValid())
    {
        return false;
    }

    // Keep the slot already held while it stays usable, so residents do not swap seats every update.
    if (Record.bHasOrder && Record.Current.Slot.IsValid() && Interactables.Contains(Record.Current.Slot.InteractableId) &&
        !Objects->IsSlotUsedExternally(Record.Current.Slot) &&
        Objects->GetSlot(Record.Current.Slot.InteractableId, Record.Current.Slot.SlotIndex, OutSlot))
    {
        OutSlot.Handle = Record.Current.Slot;
        return true;
    }

    for (const FName InteractableId : Interactables)
    {
        const int32 Count = Objects->GetSlotCount(InteractableId);
        for (int32 SlotIndex = 0; SlotIndex < Count; ++SlotIndex)
        {
            FTNWKRoutineSlotHandle Handle;
            Handle.InteractableId = InteractableId;
            Handle.SlotIndex = SlotIndex;
            if (Objects->IsSlotUsedExternally(Handle) || IsSlotClaimedByOther(Record, Handle))
            {
                continue;
            }
            if (Objects->GetSlot(InteractableId, SlotIndex, OutSlot))
            {
                OutSlot.Handle = Handle;
                return true;
            }
        }
    }
    return false;
}

bool FTNWKDailyLifeDirector::IsSlotClaimedByOther(const FAgentRecord& Record, const FTNWKRoutineSlotHandle& Handle) const
{
    for (const FAgentRecord& Other : Agents)
    {
        if (&Other != &Record && Other.bHasOrder && Other.Current.Slot == Handle)
        {
            return true;
        }
    }
    return false;
}

void FTNWKDailyLifeDirector::IssueOrder(FAgentRecord& Record, const FTNWKActivityOrder& Order, bool bPlaceImmediately, const FNow& Now)
{
    Record.Current = Order;
    Record.bHasOrder = true;
    Record.Agent->ReceiveOrder(Order, bPlaceImmediately);
    WriteLog(Record, Order, Now);
}

void FTNWKDailyLifeDirector::ClearOrder(FAgentRecord& Record)
{
    Record.bHasOrder = false;
    Record.Current = FTNWKActivityOrder();
}

void FTNWKDailyLifeDirector::WriteLog(const FAgentRecord& Record, const FTNWKActivityOrder& Order, const FNow& Now)
{
    FTNWKRoutineLogEntry& Entry = Log[LogHead];
    Entry.ResidentId = Record.ResidentId;
    Entry.Activity = Order.Activity;
    Entry.Place = Order.Place;
    Entry.Slot = Order.Slot;
    Entry.Source = Order.Source;
    Entry.DayNumber = Now.Query.DayNumber;
    Entry.Minute = Now.Query.Minute;
    LogHead = (LogHead + 1) % RoutineLogCapacity;
    LogCount = FMath::Min(LogCount + 1, RoutineLogCapacity);
}

// ---- Queries -------------------------------------------------------------------------------------

const FTNWKActivityOrder* FTNWKDailyLifeDirector::FindCurrentOrder(FName ResidentId) const
{
    const int32 Index = FindAgentIndex(ResidentId);
    return Index != INDEX_NONE && Agents[Index].bHasOrder ? &Agents[Index].Current : nullptr;
}

bool FTNWKDailyLifeDirector::IsOnRoster(FName ResidentId) const
{
    const int32 Index = FindAgentIndex(ResidentId);
    return Index != INDEX_NONE && Agents[Index].bPresent;
}

ETNWKSignificanceTier FTNWKDailyLifeDirector::GetTier(FName ResidentId) const
{
    const int32 Index = FindAgentIndex(ResidentId);
    return Index != INDEX_NONE ? Agents[Index].Tier : ETNWKSignificanceTier::Frozen;
}

bool FTNWKDailyLifeDirector::IsOnScreen(FName ResidentId) const
{
    const int32 Index = FindAgentIndex(ResidentId);
    return Index != INDEX_NONE && Agents[Index].bOnScreen;
}

int32 FTNWKDailyLifeDirector::GetUpdateCount(FName ResidentId) const
{
    const int32 Index = FindAgentIndex(ResidentId);
    return Index != INDEX_NONE ? Agents[Index].UpdateCount : 0;
}

bool FTNWKDailyLifeDirector::ShouldPauseAmbientTalk(FName ResidentId) const
{
    const int32 Index = FindAgentIndex(ResidentId);
    if (Index == INDEX_NONE || !Viewer.bValid)
    {
        return false;
    }
    const FAgentRecord& Record = Agents[Index];
    if (!Record.bPauseTalk || !Record.bPresent)
    {
        return false;
    }
    const FNow Now = ReadNow();
    if (Now.bValid && (Now.AbsMinute < Record.PauseFromAbsMinute || Now.AbsMinute >= Record.PauseToAbsMinute))
    {
        return false;
    }
    return FVector::DistSquared(Record.Agent->GetAgentLocation(), Viewer.PlayerLocation) <= FMath::Square(static_cast<double>(Record.PauseTalkRadius));
}

void FTNWKDailyLifeDirector::CopyRoutineLog(TArray<FTNWKRoutineLogEntry>& OutEntries) const
{
    OutEntries.Reset(LogCount);
    const int32 Start = (LogHead - LogCount + RoutineLogCapacity) % RoutineLogCapacity;
    for (int32 Offset = 0; Offset < LogCount; ++Offset)
    {
        OutEntries.Add(Log[(Start + Offset) % RoutineLogCapacity]);
    }
}

SIZE_T FTNWKDailyLifeDirector::GetAllocatedBytes() const
{
    SIZE_T Bytes = Agents.GetAllocatedSize() + SortedResidents.GetAllocatedSize() + Yields.GetAllocatedSize() +
        Acknowledgements.GetAllocatedSize() + Rules.GetAllocatedSize() + Log.GetAllocatedSize();
    for (const FAgentRecord& Record : Agents)
    {
        Bytes += Record.GateWords.GetAllocatedSize();
    }
    return Bytes;
}
