#include "Streaming/TNWKFastSpeedRuleCommandlet.h"

#include "Misc/DefaultValueHelper.h"
#include "Misc/Parse.h"
#include "Streaming/TNWKStreamingSettings.h"
#include "TNWKPlatformTypes.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKFastSpeedRule, Log, All);

namespace
{
    constexpr double RequiredMarginMeters = 64.0;
    constexpr double TrainSpeedMetersPerSecond = 20.0;

    bool ParseMeasurement(const TCHAR* Params, const TCHAR* Name, double& Value)
    {
        FString Text;
        return FParse::Value(Params, Name, Text) && FDefaultValueHelper::ParseDouble(Text, Value) &&
            FMath::IsFinite(Value) && Value > 0.0;
    }
}

UTNWKFastSpeedRuleCommandlet::UTNWKFastSpeedRuleCommandlet()
{
    IsEditor = true;
    IsClient = false;
    IsServer = false;
    LogToConsole = true;
}

int32 UTNWKFastSpeedRuleCommandlet::Main(const FString& Params)
{
    const UEnum* Presets = StaticEnum<ETNWKPreset>();
    FString PresetName;
    FParse::Value(*Params, TEXT("Preset="), PresetName);
    const int64 PresetIndex = Presets->GetValueByNameString(PresetName);
    double P99Seconds = 0.0;
    double DetailRangeMeters = 0.0;
    if (PresetIndex == INDEX_NONE || !ParseMeasurement(*Params, TEXT("P99Seconds="), P99Seconds) ||
        !ParseMeasurement(*Params, TEXT("DetailRangeMeters="), DetailRangeMeters))
    {
        UE_LOG(LogTNWKFastSpeedRule, Error, TEXT("Use -run=TNWKFastSpeedRule -Preset=Lowest|Laptop|High "
            "-P99Seconds=<measured seconds> -DetailRangeMeters=<authored meters> "
            "[-MaximumSpeedMps=<meters per second>] [-Settings=<streaming settings object path>]."));
        return 2;
    }

    double MaximumSpeedMps = TrainSpeedMetersPerSecond;
    FString SpeedArgument;
    if (FParse::Value(*Params, TEXT("MaximumSpeedMps="), SpeedArgument) &&
        (!FDefaultValueHelper::ParseDouble(SpeedArgument, MaximumSpeedMps) ||
            !FMath::IsFinite(MaximumSpeedMps) || MaximumSpeedMps < TrainSpeedMetersPerSecond))
    {
        UE_LOG(LogTNWKFastSpeedRule, Error, TEXT("-MaximumSpeedMps must be finite and at least 20 m/s."));
        return 2;
    }

    const auto Preset = static_cast<ETNWKPreset>(PresetIndex);
    const UTNWKStreamingSettings* Settings = GetDefault<UTNWKStreamingSettings>();
    FString SettingsPath;
    if (FParse::Value(*Params, TEXT("Settings="), SettingsPath))
    {
        Settings = LoadObject<UTNWKStreamingSettings>(nullptr, *SettingsPath);
        if (!Settings)
        {
            UE_LOG(LogTNWKFastSpeedRule, Error, TEXT("Could not load streaming settings '%s'."), *SettingsPath);
            return 2;
        }
    }

    const double LoadingRangeMeters = UTNWKStreamingSettings::MainGridRangeMeters * Settings->GetRangeScale(Preset);
    const double RequiredRangeMeters = DetailRangeMeters + MaximumSpeedMps * P99Seconds + RequiredMarginMeters;
    const double HeadroomMeters = LoadingRangeMeters - RequiredRangeMeters;
    if (HeadroomMeters < 0.0)
    {
        UE_LOG(LogTNWKFastSpeedRule, Error, TEXT("%s loading range %.3f m is below the required %.3f m "
            "for %.3f m of detail at %.3f m/s with a %.3f s p99 and %.0f m margin."),
            *PresetName, LoadingRangeMeters, RequiredRangeMeters, DetailRangeMeters, MaximumSpeedMps, P99Seconds, RequiredMarginMeters);
        return 1;
    }

    UE_LOG(LogTNWKFastSpeedRule, Display, TEXT("%s loading range %.3f m, required %.3f m, remaining %.3f m "
        "(detail %.3f m, speed %.3f m/s, p99 %.3f s)."),
        *PresetName, LoadingRangeMeters, RequiredRangeMeters, HeadroomMeters, DetailRangeMeters, MaximumSpeedMps, P99Seconds);
    return 0;
}
