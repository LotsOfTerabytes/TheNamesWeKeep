// The Names We Keep: unofficial fan concept. Physical allocation (US-GPL-03): a surface in the world. The component's own X and Y
// are the table top, Z is up; the spec's positions are centimetres on it.
//
//   UTNWKAllocationSurfaceComponent* Table = NewObject<UTNWKAllocationSurfaceComponent>(StrongboxActor);
//   Table->SetupAttachment(StrongboxActor->GetRootComponent());
//   Table->RegisterComponent();
//   Table->Open(TNWKAllocationKit::WagePackets());
//   Table->BindItem(TEXT("envelope_dorsey"), DorseyMesh);   // and so on; unbound things still work, unseen
//   Table->OnHappened.AddLambda(...);                       // sounds, the scene going on after Committed
//
// The player looks at a thing, holds the primary button to pick it up, looks at a place and lets go. No cursor, no menu.
// Adjust reads what is under the hand; Back takes the last thing back.

#pragma once

#include "CoreMinimal.h"
#include "Allocation/TNWKAllocation.h"
#include "Components/SceneComponent.h"
#include "TNWKAllocationSurfaceComponent.generated.h"

class UTNWKPlayHudSubsystem;

DECLARE_MULTICAST_DELEGATE_TwoParams(FTNWKOnAllocationHappened, FTNWKAllocationHand::EHappened /*What*/, FName /*Sound cue*/);

UCLASS(ClassGroup = (TNWK), meta = (BlueprintSpawnableComponent))
class TNWKGAME_API UTNWKAllocationSurfaceComponent : public USceneComponent
{
    GENERATED_BODY()

public:
    UTNWKAllocationSurfaceComponent();

    /** False, with the reasons in the log, for a spec with problems. */
    bool Open(const FTNWKAllocationSpec& Spec);
    void Close();
    bool IsOpen() const { return bOpen; }

    void BindItem(FName Item, USceneComponent* Thing);

    /** People first (C5_02), a checkpoint restart, and what has been put where. */
    FTNWKAllocation& GetAllocation() { return Allocation; }
    void Restart();

    /** How far from the middle of the surface the hand reaches, and how far off the player may stand (cm). */
    UPROPERTY(EditAnywhere, Category = "Allocation")
    float HandReach = 75.0f;

    UPROPERTY(EditAnywhere, Category = "Allocation")
    float StandWithin = 260.0f;

    /** How high a carried thing is held. */
    UPROPERTY(EditAnywhere, Category = "Allocation")
    float LiftCm = 9.0f;

    /** Otherwise FTNWKAllocation::MakeGameWriter. */
    FTNWKAllocationWriter Writer;
    FTNWKOnAllocationHappened OnHappened;

    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    void MoveThings(float DeltaSeconds, const TOptional<FVector2D>& HandAt);
    void ShowPrompt(UTNWKPlayHudSubsystem& Hud);
    void ShowPage(UTNWKPlayHudSubsystem& Hud);
    void ForgetPrompt(UTNWKPlayHudSubsystem* Hud);

    FTNWKAllocation Allocation;
    FTNWKAllocationHand Hand;
    TMap<FName, TWeakObjectPtr<USceneComponent>> Things;
    /** Once one has been read, the prompt says what else can be done with it. */
    TSet<FName> AlreadyRead;
    bool bOpen = false;
    FText MyVerb;
    bool bMyPrompt = false;
};
