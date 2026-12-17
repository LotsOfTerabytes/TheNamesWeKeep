// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-01 Mercy daily life: the component that runs a resident's current activity.
//
// It does not tick on its own: UTNWKDailyLifeSubsystem updates it at the resident's significance rate.
// It walks to the order's slot or place (through the pawn's AI controller when there is one), then
// performs; animation and the interactable verb play from OnActivityStarted (INT-11, US-ANI-02/08).
// It yields to conversations, missions and scenes, setting down what it holds (INT-10).
// It stores nothing about the player's acts.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DailyLife/TNWKDailyLifeInterfaces.h"
#include "DailyLife/TNWKDailyLifeTypes.h"
#include "TNWKResidentComponent.generated.h"

class UTNWKResidentSchedule;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTNWKResidentOrderEvent, const FTNWKActivityOrder&, Order);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTNWKResidentYieldEvent, ETNWKYieldReason, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTNWKResidentPresenceEvent, bool, bPresent);

UCLASS(ClassGroup = (TNWK), meta = (BlueprintSpawnableComponent, DisplayName = "TNWK Resident"))
class TNWKAI_API UTNWKResidentComponent : public UActorComponent, public ITNWKDailyLifeAgent
{
    GENERATED_BODY()

public:
    UTNWKResidentComponent();

    /** The resident's schedule. Its ResidentId names the person (world.json). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life")
    TObjectPtr<UTNWKResidentSchedule> Schedule;

    /** Arrival distance for a walk, in centimetres. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life", meta = (ClampMin = "5"))
    float AcceptanceRadius = 30.0f;

    /** Seconds a walk may take before the resident gives up and performs where it stands (a blocked path). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life", meta = (ClampMin = "1"))
    float TravelTimeoutSeconds = 90.0f;

    /** Arrived: play the activity and the interactable verb. */
    UPROPERTY(BlueprintAssignable, Category = "Daily Life")
    FTNWKResidentOrderEvent OnActivityStarted;

    /** The previous activity is over (a new order replaced it). */
    UPROPERTY(BlueprintAssignable, Category = "Daily Life")
    FTNWKResidentOrderEvent OnActivityEnded;

    /** Yielded: set down whatever is held, safely, and stop (INT-10). */
    UPROPERTY(BlueprintAssignable, Category = "Daily Life")
    FTNWKResidentYieldEvent OnRoutineInterrupted;

    /** The yield is over; the next order follows from the schedule. */
    UPROPERTY(BlueprintAssignable, Category = "Daily Life")
    FTNWKResidentYieldEvent OnRoutineResumed;

    /** Joined or left the roster; applied only while unseen. */
    UPROPERTY(BlueprintAssignable, Category = "Daily Life")
    FTNWKResidentPresenceEvent OnPresenceChanged;

    UFUNCTION(BlueprintPure, Category = "Daily Life")
    ETNWKRoutinePhase GetPhase() const { return Phase; }

    UFUNCTION(BlueprintPure, Category = "Daily Life")
    FTNWKActivityOrder GetCurrentOrder() const { return CurrentOrder; }

    UFUNCTION(BlueprintPure, Category = "Daily Life")
    FName GetResidentIdForBlueprint() const { return GetResidentId(); }

    // ITNWKDailyLifeAgent
    virtual FName GetResidentId() const override;
    virtual const FTNWKResidentScheduleData* GetScheduleData() const override;
    virtual FVector GetAgentLocation() const override;
    virtual void ReceiveOrder(const FTNWKActivityOrder& Order, bool bPlaceImmediately) override;
    virtual void UpdateRoutine(float DeltaSeconds, ETNWKSignificanceTier Tier) override;
    virtual void SetPresent(bool bPresent) override;
    virtual void SetYielded(bool bYielded, ETNWKYieldReason Reason, bool bKeepSlot) override;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void BeginTravel();
    void Arrive();
    void StopMoving();
    bool IsNearTarget() const;

    UPROPERTY(Transient)
    FTNWKActivityOrder CurrentOrder;

    ETNWKRoutinePhase Phase = ETNWKRoutinePhase::Idle;
    float TravelSeconds = 0.0f;
    bool bRegistered = false;
};
