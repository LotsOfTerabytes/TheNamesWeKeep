#pragma once

#include "TNWKGameInstanceSubsystem.h"
#include "TNWKPlatformTypes.h"
#include "TNWKPresetSubsystem.generated.h"

DECLARE_MULTICAST_DELEGATE_ThreeParams(FTNWKOnPresetChanged, ETNWKPreset, ETNWKPreset, ETNWKPresetChangeReason);

/** Game-instance default consumed by other departments before device benchmarking is available. */
UCLASS()
class TNWKPLATFORM_API UTNWKPresetSubsystem final : public UTNWKGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintPure, Category = "TNWK|Platform")
    ETNWKPreset GetCurrentPreset() const { return CurrentPreset; }

    FTNWKOnPresetChanged OnPresetChanged;

private:
    ETNWKPreset CurrentPreset = ETNWKPreset::Laptop;
};
