#pragma once

#include "GameFramework/PlayerController.h"
#include "TNWKStreamingProbeController.generated.h"

class UTNWKStreamingSourceComponent;

// Used by the World Partition proxy fixture. Keeps the unscaled UE default source
// from masking the streaming component's range. The shipping controller is owned by gameplay.
UCLASS()
class TNWKWORLD_API ATNWKStreamingProbeController final : public APlayerController
{
    GENERATED_BODY()

public:
    ATNWKStreamingProbeController();
    virtual bool IsStreamingSourceEnabled() const override { return false; }

private:
    UPROPERTY(VisibleDefaultsOnly, Category = "Streaming")
    TObjectPtr<UTNWKStreamingSourceComponent> StreamingSource;
};
