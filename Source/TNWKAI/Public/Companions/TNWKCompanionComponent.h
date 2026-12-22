// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-03 Companions: put this on anyone who may walk with the player, then call Follow.
//
// It carries out what UTNWKCompanionSubsystem plans. A character moves through its movement component; any other
// actor (the grey-box people) is moved along the ground, sliding round walls. It does nothing while its owner is
// attached to something: a wagon bench, a saddle.

#pragma once

#include "CoreMinimal.h"
#include "Companions/TNWKCompanionTypes.h"
#include "Components/ActorComponent.h"
#include "Misc/Optional.h"
#include "TNWKCompanionComponent.generated.h"

UCLASS(ClassGroup = (TNWK), meta = (BlueprintSpawnableComponent, DisplayName = "TNWK Companion"))
class TNWKAI_API UTNWKCompanionComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UTNWKCompanionComponent();

    /** Person ID (world.json). Set before Follow. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Companion")
    FName PersonId;

    /** Joins the player. Takes the person out of their daily routine until Leave. False when eight already follow. */
    UFUNCTION(BlueprintCallable, Category = "Companion")
    bool Follow();

    /** Stays where they are, facing the way they face. */
    UFUNCTION(BlueprintCallable, Category = "Companion")
    bool WaitHere();

    UFUNCTION(BlueprintCallable, Category = "Companion")
    bool WaitAt(FVector Location, float FaceYaw);

    /** Out of a fight, at this speed. They stay there until told otherwise. */
    UFUNCTION(BlueprintCallable, Category = "Companion")
    bool WithdrawTo(FVector Location, float WithdrawSpeed);

    /** The fight is over: back to following, waiting or their own day, whichever it was. */
    UFUNCTION(BlueprintCallable, Category = "Companion")
    void EndWithdraw();

    /** A scene, a conversation in place or a two-person interaction (INT-11) takes over, or gives them back to follow. */
    UFUNCTION(BlueprintCallable, Category = "Companion")
    void SetYielded(bool bYielded);

    /** No longer with the player; daily life takes them back. */
    UFUNCTION(BlueprintCallable, Category = "Companion")
    void Leave();

    UFUNCTION(BlueprintPure, Category = "Companion")
    ETNWKCompanionGait GetGait() const { return Gait; }

    // ---- for UTNWKCompanionSubsystem ----
    void ApplyPlan(const FTNWKCompanion& Plan, float DeltaSeconds);
    float GetStuckFor() const { return StuckFor; }
    /** Where the feet are. */
    FVector GetFeet() const;

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    bool Join();
    float FeetBelowOrigin() const;
    void MoveAlongGround(AActor& Owner, const FVector& Way, double Distance, float DeltaSeconds);

    ETNWKCompanionGait Gait = ETNWKCompanionGait::Stand;
    float Speed = 0.0f;
    float StuckFor = 0.0f;
    int32 RoutineToken = INDEX_NONE;
    /** The plan WithdrawTo interrupted; unset when they were not with the player. */
    TOptional<FTNWKCompanion> BeforeWithdraw;
    bool bJoined = false;
};
