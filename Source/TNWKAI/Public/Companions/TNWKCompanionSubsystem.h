// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-03 Companions: the world subsystem that plans everyone who walks with the player, and says when a companion
// has something to say. Part of the AI behaviour API (backlog contracts table).
//
// Wiring: add a UTNWKCompanionComponent to the person, set PersonId, call Follow(). Mark doorways with AddDoorway.
// Listen to OnRemark and start the conversation it names.

#pragma once

#include "CoreMinimal.h"
#include "Companions/TNWKCompanionPlanner.h"
#include "Subsystems/WorldSubsystem.h"
#include "TNWKCompanionSubsystem.generated.h"

class FTNWKCombatSpaces;
class UTNWKCompanionComponent;

DECLARE_MULTICAST_DELEGATE_TwoParams(FTNWKOnCompanionRemark, FName /*CompanionId*/, FName /*RemarkId*/);

UCLASS()
class TNWKAI_API UTNWKCompanionSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    static UTNWKCompanionSubsystem* Get(const UObject* WorldContext);

    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

    /** Called by the component. */
    bool AddCompanion(UTNWKCompanionComponent* Companion);
    void RemoveCompanion(UTNWKCompanionComponent* Companion);
    UTNWKCompanionComponent* FindCompanion(FName PersonId) const;

    /** An opening to pass one at a time and never stand in. Yaw is the way through it. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Companions")
    void AddDoorway(FVector Centre, float ThroughYaw, double Width);

    /** Where someone stands to use something: companions keep off it. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Companions")
    void AddKeepClear(FVector Centre, double Radius);

    /** On a change of place, under cover. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Companions")
    void ClearPlaces() { Planner.ClearPlaces(); }

    UFUNCTION(BlueprintCallable, Category = "TNWK|Companions")
    void AddRemark(const FTNWKRemarkRule& Rule) { Remarks.AddRule(Rule); }

    /** For rules of the Signal kind. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Companions")
    void Signal(FName Name) { Remarks.Signal(Name); }

    /** While anyone is talking, no remark begins. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Companions")
    void SetTalking(bool bInTalking) { bTalking = bInTalking; }

    FTNWKCompanionPlanner& GetPlanner() { return Planner; }
    const FTNWKCompanionPlanner& GetPlanner() const { return Planner; }

    FTNWKOnCompanionRemark OnRemark;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    bool ReadLeader(float DeltaTime);
    static void HoldBack(FTNWKCompanion& Plan, const FTNWKCombatSpaces& Spaces);

    FTNWKCompanionPlanner Planner;
    FTNWKRemarkScheduler Remarks;
    FTNWKCompanionLeader Leader;
    TArray<TWeakObjectPtr<UTNWKCompanionComponent>> Components;
    bool bTalking = false;
    bool bHasLast = false;
};
