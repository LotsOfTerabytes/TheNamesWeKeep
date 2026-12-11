#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Volume.h"
#include "Player/TNWKPlayerTypes.h"
#include "TNWKCameraVolume.generated.h"

class UTNWKCameraProfile;

/**
 * A camera volume for interiors such as Mercy's reading room (US-GPL-07). When the player's capsule enters, the
 * gameplay camera requests Mode (Interior by default) and blends over BlendTime (0.4 s). Overlap driven, so
 * 128 loaded volumes cost nothing per frame.
 */
UCLASS()
class TNWKGAME_API ATNWKCameraVolume : public AVolume
{
    GENERATED_BODY()

public:
    ATNWKCameraVolume(const FObjectInitializer& ObjectInitializer);

    virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;
    virtual void NotifyActorEndOverlap(AActor* OtherActor) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
    ETNWKCameraMode Mode = ETNWKCameraMode::Interior;

    /** Optional profile for this room; otherwise the character's profile for Mode. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
    TObjectPtr<UTNWKCameraProfile> ProfileOverride;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera", meta = (ClampMin = "0", ClampMax = "2"))
    float BlendTime = 0.4f;

    /** Higher wins where volumes overlap (a doorway inside a yard volume). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
    int32 Priority = 0;

private:
    TArray<TWeakObjectPtr<AActor>, TInlineAllocator<2>> Occupants;
};
