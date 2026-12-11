#pragma once

#include "CoreMinimal.h"
#include "TNWKPlatformTypes.generated.h"

UENUM(BlueprintType)
enum class ETNWKPreset : uint8
{
    Lowest,
    Laptop,
    High
};

UENUM(BlueprintType)
enum class ETNWKPresetChangeReason : uint8
{
    Benchmark,
    Player,
    Battery,
    Restore
};

UENUM(BlueprintType)
enum class ETNWKPowerSource : uint8
{
    Unknown,
    Mains,
    Battery
};

UENUM(BlueprintType)
enum class ETNWKThermalState : uint8
{
    Unknown,
    Nominal,
    Warm,
    Throttled
};

UENUM(BlueprintType)
enum class ETNWKInputDevice : uint8
{
    Unknown,
    KeyboardMouse,
    DualShock4
};
