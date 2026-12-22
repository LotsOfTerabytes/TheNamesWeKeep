// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-03 Companions: following without getting in the way, as plain code with no actor.
//
// Each frame: give it the player and where each companion is; it answers with a point to walk to, a speed and a
// way to face. It keeps them beside the player at 1.5 to 2.5 m, matches the player's pace, sends them through
// doorways one at a time, keeps doorways and approach points clear, steps out of the player's path, and brings
// anyone left far behind back out of sight.

#pragma once

#include "CoreMinimal.h"
#include "Companions/TNWKCompanionTypes.h"

class TNWKAI_API FTNWKCompanionPlanner
{
public:
    static constexpr int32 MaxCompanions = 8;
    static constexpr double PredictSeconds = 0.6;
    static constexpr float WalkSpeed = 165.0f;
    static constexpr float JogSpeed = 380.0f;
    static constexpr float RunSpeed = 640.0f;
    static constexpr float RideSpeed = 1500.0f;
    static constexpr double CatchUpDistance = 3500.0;

    FTNWKCompanionPlanner();

    /** False when eight are already with the player or the ID is taken. */
    bool Add(FName Id);
    void Remove(FName Id);
    FTNWKCompanion* Find(FName Id);
    const FTNWKCompanion* Find(FName Id) const;
    const TArray<FTNWKCompanion>& GetAll() const { return Companions; }
    TArray<FTNWKCompanion>& GetAll() { return Companions; }

    void AddDoorway(const FTNWKCompanionDoorway& Doorway) { Doorways.Add(Doorway); }
    void AddKeepClear(const FTNWKKeepClear& Place) { KeepClear.Add(Place); }
    void ClearPlaces();
    const TArray<FTNWKCompanionDoorway>& GetDoorways() const { return Doorways; }

    void Follow(FName Id);
    void Wait(FName Id, const FVector& At, float FaceYaw);
    void Withdraw(FName Id, const FVector& To, float Speed);
    void Yield(FName Id, bool bYield);

    /** IsStandable may move the point onto the ground; false refuses it. Asked only when someone must be placed. */
    void Update(float DeltaSeconds, const FTNWKCompanionLeader& Leader, TFunctionRef<bool(FVector&)> IsStandable);

    static ETNWKCompanionGait GaitFor(float Speed);

private:
    FVector SlotLocation(const FTNWKCompanionLeader& Leader, int32 Slot, double Spacing) const;
    void AssignSlots(const FTNWKCompanionLeader& Leader, double Spacing);
    FVector KeepOutOfTheWay(const FTNWKCompanionLeader& Leader, const FTNWKCompanion& Companion, FVector Target) const;
    /** Redirects through a doorway on the way to Target. Speed may drop to 0 while someone else is in it. */
    FVector ThroughDoorways(const FTNWKCompanionLeader& Leader, FTNWKCompanion& Companion, const FVector& Target, float& InOutSpeed);
    void CatchUp(FTNWKCompanion& Companion, const FTNWKCompanionLeader& Leader, float DeltaSeconds, double Spacing, TFunctionRef<bool(FVector&)> IsStandable);

    TArray<FTNWKCompanion> Companions;
    TArray<FTNWKCompanionDoorway> Doorways;
    TArray<FTNWKKeepClear> KeepClear;
    /** Who has each doorway, by companion index; rebuilt every frame. */
    TArray<int32> DoorTakenBy;
    /** The way the player is going, not the way the camera or the body happens to turn. */
    float Heading = 0.0f;
    bool bHasHeading = false;
};

/** Decides which remark is due. Never over a fight, and never two on top of each other. */
class TNWKAI_API FTNWKRemarkScheduler
{
public:
    static constexpr float Gap = 25.0f;

    void SetRules(TConstArrayView<FTNWKRemarkRule> InRules);
    void AddRule(const FTNWKRemarkRule& Rule);
    void Signal(FName Name);

    /** The index of the rule due now, or INDEX_NONE. bTalking holds everything back. */
    int32 Update(float DeltaSeconds, const FTNWKCompanionLeader& Leader, const FTNWKCompanionPlanner& Planner, bool bTalking);
    const TArray<FTNWKRemarkRule>& GetRules() const { return Rules; }

private:
    bool IsDue(const FTNWKRemarkRule& Rule, const FTNWKCompanionLeader& Leader, const FTNWKCompanion& Speaker) const;

    TArray<FTNWKRemarkRule> Rules;
    /** Seconds until each may be said again; negative once said for good. */
    TArray<float> Rest;
    TArray<bool> Said;
    TArray<FName, TInlineAllocator<4>> Signals;
    float Quiet = Gap;
    float IdleFor = 0.0f;
    float HurryFor = 0.0f;
    float RideFor = 0.0f;
    float SinceFight = -1.0f;
    bool bWasFighting = false;
};
