// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-01 Mercy daily life: the director that assigns activities from the clock and story state.
//
// Plain C++ so it runs in tests without a world; UTNWKDailyLifeSubsystem owns one per game world.
// Steady-state Tick does not allocate: every container is sized at registration or when the story changes.
// Nothing here is saved: orders, claims and reactions are re-derived from the clock and story state.

#pragma once

#include "CoreMinimal.h"
#include "Containers/ArrayView.h"
#include "DailyLife/TNWKDailyLifeInterfaces.h"
#include "DailyLife/TNWKDailyLifeTypes.h"
#include "DailyLife/TNWKScheduleResolver.h"

struct FTNWKStoryReactionRule;

class TNWKAI_API FTNWKDailyLifeDirector
{
public:
    /** Capacity headroom (US-AI-01): 40 scheduled agents per settlement, reserved twice over. */
    static constexpr int32 ReservedAgents = 80;
    static constexpr int32 ReservedYields = 128;
    static constexpr int32 ReservedAcknowledgements = 64;
    static constexpr int32 RoutineLogCapacity = 1024;
    static constexpr int32 MaxOverridesPerAgent = 4;

    FTNWKDailyLifeDirector();

    // ---- Sources ---------------------------------------------------------------------------------

    void SetClock(TSharedPtr<ITNWKDailyLifeClock> InClock) { Clock = MoveTemp(InClock); }
    void SetStoryView(TSharedPtr<ITNWKDailyLifeStoryView> InStory);
    void SetObjectProvider(TSharedPtr<ITNWKRoutineObjectProvider> InObjects) { Objects = MoveTemp(InObjects); }

    /** Rules are read in place; the owner keeps them alive. Marks every resident for a story refresh. */
    void SetReactionRules(TConstArrayView<FTNWKStoryReactionRule> InRules);

    void SetSignificanceSettings(const FTNWKSignificanceSettings& InSettings) { Settings = InSettings; }
    const FTNWKSignificanceSettings& GetSignificanceSettings() const { return Settings; }

    /** The camera and player this frame. Without a valid viewer every resident counts as off screen. */
    void SetViewer(const FTNWKDailyLifeViewer& InViewer) { Viewer = InViewer; }

    /** While cover is up (chapter card, fade, sleep) story changes apply to everyone, seen or not (D-WS-04). */
    void SetCoverActive(bool bActive) { bCover = bActive; }

    // ---- Residents -------------------------------------------------------------------------------

    /** Registers an agent; it must stay valid until unregistered. Allocates (registration only). */
    bool RegisterAgent(ITNWKDailyLifeAgent* Agent);
    void UnregisterAgent(ITNWKDailyLifeAgent* Agent);
    int32 GetAgentCount() const { return Agents.Num(); }

    // ---- Yields (missions, scenes, conversations) -------------------------------------------------

    /** The resident stops its routine until the token is popped. Works before the resident is registered. Returns 0 on failure. */
    int32 PushYield(FName ResidentId, ETNWKYieldReason Reason);
    bool PopYield(int32 Token);
    bool IsYielded(FName ResidentId) const;

    // ---- Update ----------------------------------------------------------------------------------

    /** Significance pass, story refresh out of sight, schedule resolution and agent updates. Does not allocate in steady state. */
    void Tick(float DeltaSeconds);

    /** Applies pending story changes to every resident now; call under cover or after a load. */
    void FlushStoryChanges();

    // ---- Queries ---------------------------------------------------------------------------------

    const FTNWKActivityOrder* FindCurrentOrder(FName ResidentId) const;
    bool IsOnRoster(FName ResidentId) const;
    ETNWKSignificanceTier GetTier(FName ResidentId) const;
    bool IsOnScreen(FName ResidentId) const;
    /** True while an ack.mercy.talk-style rule holds for the resident and the player is within its radius. */
    bool ShouldPauseAmbientTalk(FName ResidentId) const;
    /** Number of updates the agent has had since registration (significance tests). */
    int32 GetUpdateCount(FName ResidentId) const;

    /** Oldest first. Allocates; for tests and debug views only. */
    void CopyRoutineLog(TArray<FTNWKRoutineLogEntry>& OutEntries) const;
    int32 GetRoutineLogCount() const { return LogCount; }

    /** Sum of heap bytes owned by the director; unchanged across steady-state ticks (no-allocation test). */
    SIZE_T GetAllocatedBytes() const;

private:
    struct FOverride
    {
        FName WhenActivity;
        const FTNWKStoryReactionRule* Rule = nullptr;
        int32 FromAbsMinute = MIN_int32;
        int32 ToAbsMinute = MAX_int32;
        int32 RuleIndex = INDEX_NONE;
    };

    struct FAgentRecord
    {
        ITNWKDailyLifeAgent* Agent = nullptr;
        const FTNWKResidentScheduleData* Data = nullptr;
        FName ResidentId;
        uint32 Seed = 0;
        TArray<uint64, TInlineAllocator<4>> GateWords;

        bool bPresent = true;
        bool bStoryDirty = true;
        bool bEverPlaced = false;
        bool bOnScreen = false;
        bool bHasOrder = false;
        bool bForceStep = true;
        bool bKeepSlotWhileYielded = false;
        bool bPauseTalk = false;
        float PauseTalkRadius = 0.0f;
        int32 PauseFromAbsMinute = MIN_int32;
        int32 PauseToAbsMinute = MAX_int32;
        uint8 YieldCounts[static_cast<int32>(ETNWKYieldReason::Count)] = {};
        ETNWKSignificanceTier Tier = ETNWKSignificanceTier::ReducedOffScreen;
        float Accumulated = 0.0f;
        int32 UpdateCount = 0;

        FTNWKActivityOrder Current;
        FOverride Overrides[MaxOverridesPerAgent];
        int32 NumOverrides = 0;
    };

    struct FYield
    {
        int32 Token = 0;
        FName ResidentId;
        ETNWKYieldReason Reason = ETNWKYieldReason::Mission;
    };

    struct FRuleCache
    {
        const FTNWKStoryReactionRule* Rule = nullptr;
        uint32 Hash = 0;
    };

    struct FNow
    {
        FTNWKScheduleQuery Query;
        int32 AbsMinute = 0;
        bool bValid = false;
    };

    int32 FindAgentIndex(FName ResidentId) const;
    void RebuildSortedResidents();
    FNow ReadNow() const;
    void UpdateSignificance(FAgentRecord& Record) const;
    float IntervalFor(ETNWKSignificanceTier Tier) const;
    void StepAgent(FAgentRecord& Record, float DeltaSeconds, bool bThawed, const FNow& Now);
    void RefreshRevision(bool bForce);
    void ApplyStory(FAgentRecord& Record);
    void AddEffect(FAgentRecord& Record, const FTNWKStoryReactionRule& Rule, int32 RuleIndex, int32 FromAbs, int32 ToAbs) const;
    bool PickResident(const FRuleCache& Rule, const FTNWKAcknowledgementRecord& Ack, FName& OutResident) const;
    bool IsEligibleForRule(const FTNWKStoryReactionRule& Rule, FName ResidentId) const;
    void BuildOrder(const FAgentRecord& Record, const FNow& Now, FTNWKActivityOrder& OutOrder) const;
    bool ChooseSlot(const FAgentRecord& Record, TConstArrayView<FName> Interactables, FTNWKRoutineSlot& OutSlot) const;
    bool IsSlotClaimedByOther(const FAgentRecord& Record, const FTNWKRoutineSlotHandle& Handle) const;
    void IssueOrder(FAgentRecord& Record, const FTNWKActivityOrder& Order, bool bPlaceImmediately, const FNow& Now);
    void ClearOrder(FAgentRecord& Record);
    void RecountYields(FAgentRecord& Record, bool bNotify);
    static bool AnyYield(const FAgentRecord& Record);
    static ETNWKYieldReason StrongestYield(const FAgentRecord& Record);
    void WriteLog(const FAgentRecord& Record, const FTNWKActivityOrder& Order, const FNow& Now);

    TSharedPtr<ITNWKDailyLifeClock> Clock;
    TSharedPtr<ITNWKDailyLifeStoryView> Story;
    TSharedPtr<ITNWKRoutineObjectProvider> Objects;

    TArray<FAgentRecord> Agents;
    TArray<FName> SortedResidents;
    TArray<FYield> Yields;
    TArray<FTNWKAcknowledgementRecord> Acknowledgements;
    TArray<FRuleCache> Rules;
    TArray<FTNWKRoutineLogEntry> Log;
    int32 LogHead = 0;
    int32 LogCount = 0;

    FTNWKSignificanceSettings Settings;
    FTNWKDailyLifeViewer Viewer;
    uint32 SeenRevision = 0;
    bool bHasSeenRevision = false;
    bool bCover = false;
    int32 NextToken = 1;
};
