#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "TNWKFocusTargetComponent.generated.h"

UENUM(BlueprintType)
enum class ETNWKFocusKind : uint8
{
    Interactable,
    Character,
    Mount,
};

UCLASS(ClassGroup = (TNWK), meta = (BlueprintSpawnableComponent))
class TNWKGAME_API UTNWKFocusTargetComponent : public USceneComponent
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Focus")
    ETNWKFocusKind Kind = ETNWKFocusKind::Interactable;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Focus", meta = (ClampMin = "0"))
    float Range = 250.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Focus", meta = (ClampMin = "0", ClampMax = "180"))
    float ConeHalfAngleDeg = 60.0f;
};
