#pragma once

#include "Containers/ArrayView.h"
#include "Containers/StringView.h"

struct TNWKPLATFORM_API FTNWKDriverVersion
{
    uint16 Components[4]{};

    static bool TryParse(FStringView Text, FTNWKDriverVersion& OutVersion);
    uint64 ToPackedVersion() const;
    FString ToString() const;
};

enum class ETNWKIntelDriverStatus : uint8
{
    NotIntel,
    UnrecognizedVersion,
    BelowMinimum,
    KnownBad,
    Supported,
    MeasurementBaseline
};

/** Runtime advice only. The pinned engine owns its D3D12 startup requirements. */
struct TNWKPLATFORM_API FTNWKIntelDriverPolicy
{
    static constexpr uint32 IntelVendorId = 0x8086;
    static constexpr FTNWKDriverVersion MinimumVersion{{32, 0, 101, 5989}};
    static constexpr FTNWKDriverVersion MeasurementVersion{{32, 0, 101, 7077}};

    static ETNWKIntelDriverStatus Evaluate(
        uint32 VendorId, FStringView ReportedVersion, TConstArrayView<FTNWKDriverVersion> KnownBadVersions = {});
    static bool ShouldWarn(ETNWKIntelDriverStatus Status);
};
