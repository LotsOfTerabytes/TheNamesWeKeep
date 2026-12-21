#include "TNWKIntelDriverPolicy.h"

#include "Containers/UnrealString.h"

bool FTNWKDriverVersion::TryParse(FStringView Text, FTNWKDriverVersion& OutVersion)
{
    FTNWKDriverVersion Parsed;
    int32 Position = 0;
    for (int32 Component = 0; Component < 4; ++Component)
    {
        const int32 FirstDigit = Position;
        uint32 Value = 0;
        while (Position < Text.Len() && Text[Position] >= TEXT('0') && Text[Position] <= TEXT('9'))
        {
            Value = Value * 10 + (Text[Position] - TEXT('0'));
            if (Value > MAX_uint16)
            {
                return false;
            }
            ++Position;
        }
        if (Position == FirstDigit)
        {
            return false;
        }

        Parsed.Components[Component] = static_cast<uint16>(Value);
        if (Component < 3)
        {
            if (Position >= Text.Len() || Text[Position] != TEXT('.'))
            {
                return false;
            }
            ++Position;
        }
    }
    if (Position != Text.Len())
    {
        return false;
    }
    OutVersion = Parsed;
    return true;
}

uint64 FTNWKDriverVersion::ToPackedVersion() const
{
    return (uint64(Components[0]) << 48) | (uint64(Components[1]) << 32) |
        (uint64(Components[2]) << 16) | Components[3];
}

FString FTNWKDriverVersion::ToString() const
{
    return FString::Printf(TEXT("%u.%u.%u.%u"), uint32(Components[0]), uint32(Components[1]),
        uint32(Components[2]), uint32(Components[3]));
}

ETNWKIntelDriverStatus FTNWKIntelDriverPolicy::Evaluate(
    uint32 VendorId, FStringView ReportedVersion, TConstArrayView<FTNWKDriverVersion> KnownBadVersions)
{
    if (VendorId != IntelVendorId)
    {
        return ETNWKIntelDriverStatus::NotIntel;
    }

    FTNWKDriverVersion Parsed;
    if (!FTNWKDriverVersion::TryParse(ReportedVersion, Parsed))
    {
        return ETNWKIntelDriverStatus::UnrecognizedVersion;
    }

    const uint64 Version = Parsed.ToPackedVersion();
    if (Version < MinimumVersion.ToPackedVersion())
    {
        return ETNWKIntelDriverStatus::BelowMinimum;
    }

    for (const FTNWKDriverVersion& KnownBad : KnownBadVersions)
    {
        if (Version == KnownBad.ToPackedVersion())
        {
            return ETNWKIntelDriverStatus::KnownBad;
        }
    }

    return Version == MeasurementVersion.ToPackedVersion() ?
        ETNWKIntelDriverStatus::MeasurementBaseline : ETNWKIntelDriverStatus::Supported;
}

bool FTNWKIntelDriverPolicy::ShouldWarn(ETNWKIntelDriverStatus Status)
{
    return Status == ETNWKIntelDriverStatus::BelowMinimum || Status == ETNWKIntelDriverStatus::KnownBad ||
        Status == ETNWKIntelDriverStatus::UnrecognizedVersion;
}
