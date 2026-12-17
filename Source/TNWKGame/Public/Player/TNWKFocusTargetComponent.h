#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Subsystems/WorldSubsystem.h"
#include "Player/TNWKPlayerTypes.h"
#include "TNWKFocusTargetComponent.generated.h"

struct FTNWKFocusCandidate;

UENUM(BlueprintType)
enum class ETNWKFocusKind : uint8
{
    Interactable,
    Mount,
    Person
};

/**
 * Something the player can focus: an interactable's approach, a mount, a person to talk to.
 * The component's forward (X) is the approach direction: the player must stand inside the cone around it.
 * Until US-ANI-02's UTNWKHandleComponent exists, designers place this directly; afterwards an adapter in
 * TNWKGame fills it from the interactable definition (approach cones, verbs, CloseView).
 */
UCLASS(ClassGroup = (TNWK), meta = (BlueprintSpawnableComponent))
class TNWKGAME_API UTNWKFocusTargetComponent : public USceneComponent
{
    GENERATED_BODY()

public:
    UTNWKFocusTargetComponent();

    virtual void OnRegister() override;
    virtual void OnUnregister() override;

    /** Interactable id from the definition (for example prop_table_reading_room). Prompts and verbs key on it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Focus")
    FName InteractableId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Focus")
    ETNWKFocusKind Kind = ETNWKFocusKind::Interactable;

    /** Focus range (cm). US-GPL-07 sets 2.5 m. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Focus", meta = (ClampMin = "10", ClampMax = "1000"))
    float Range = 250.0f;

    /** Half-angle of the approach cone around the component's forward (degrees). 180 accepts any side. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Focus", meta = (ClampMin = "5", ClampMax = "180"))
    float ConeHalfAngleDeg = 60.0f;

    /** Tie-break between overlapping targets. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Focus", meta = (ClampMin = "-1", ClampMax = "1"))
    float Priority = 0.0f;

    /** Close framing for small hand work (the interactable's CloseView block). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Focus")
    FTNWKCameraCloseFraming CloseView;

    UFUNCTION(BlueprintCallable, Category = "TNWK|Focus")
    void SetFocusEnabled(bool bEnabled) { bFocusEnabled = bEnabled; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Focus")
    bool IsFocusEnabled() const { return bFocusEnabled; }

    uint32 GetFocusHandle() const { return FocusHandle; }

    void FillCandidate(FTNWKFocusCandidate& Out) const;

private:
    friend class UTNWKFocusRegistry;

    UPROPERTY(EditAnywhere, Category = "Focus")
    bool bFocusEnabled = true;

    uint32 FocusHandle = 0;
};

/**
 * Every focus target in a world, so the player's focus query is a flat scan with no overlap queries.
 * Sized for 128 loaded targets (US-GPL-07 capacity headroom); grows if more register.
 */
UCLASS()
class TNWKGAME_API UTNWKFocusRegistry : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    void Register(UTNWKFocusTargetComponent* Target);
    void Unregister(UTNWKFocusTargetComponent* Target);

    const TArray<TObjectPtr<UTNWKFocusTargetComponent>>& GetTargets() const { return Targets; }

    UTNWKFocusTargetComponent* FindByHandle(uint32 Handle) const;

private:
    UPROPERTY(Transient)
    TArray<TObjectPtr<UTNWKFocusTargetComponent>> Targets;

    uint32 NextHandle = 1;
};
