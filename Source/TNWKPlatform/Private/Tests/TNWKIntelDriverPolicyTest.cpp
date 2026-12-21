#include "TNWKIntelDriverPolicy.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKIntelDriverPolicyTest,
    "TNWK.Platform.DriverPolicy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKIntelDriverPolicyTest::RunTest(const FString& Parameters)
{
    const FTNWKDriverVersion KnownBad[] = {{{32, 0, 101, 7000}}};
    const auto Verify = [this, &KnownBad](
        const TCHAR* Version, ETNWKIntelDriverStatus Expected, bool bWarn, uint32 Vendor = FTNWKIntelDriverPolicy::IntelVendorId)
    {
        const ETNWKIntelDriverStatus Result = FTNWKIntelDriverPolicy::Evaluate(Vendor, Version, KnownBad);
        TestTrue(FString::Printf(TEXT("%s returns the expected driver status"), Version), Result == Expected);
        TestEqual(FString::Printf(TEXT("%s uses the expected warning policy"), Version),
            FTNWKIntelDriverPolicy::ShouldWarn(Result), bWarn);
    };

    Verify(TEXT("32.0.101.5988"), ETNWKIntelDriverStatus::BelowMinimum, true);
    Verify(TEXT("32.0.100.9999"), ETNWKIntelDriverStatus::BelowMinimum, true);
    Verify(TEXT("32.0.101.5989"), ETNWKIntelDriverStatus::Supported, false);
    Verify(TEXT("32.0.101.5990"), ETNWKIntelDriverStatus::Supported, false);
    Verify(TEXT("32.0.101.7000"), ETNWKIntelDriverStatus::KnownBad, true);
    Verify(TEXT("32.0.101.7077"), ETNWKIntelDriverStatus::MeasurementBaseline, false);
    Verify(TEXT("32.0.101.8509"), ETNWKIntelDriverStatus::Supported, false);
    Verify(TEXT("31.0.15.5000"), ETNWKIntelDriverStatus::NotIntel, false, 0x10de);

    for (const TCHAR* Bad : {TEXT(""), TEXT("Unknown"), TEXT("32.0.101"), TEXT("32.0.101.5989.1"),
        TEXT(" 32.0.101.5989"), TEXT("32.0.101.5989 "), TEXT("32.0..5989"), TEXT("32.0.101.-5989"),
        TEXT("32.0.101.65536"), TEXT("32.0.101.5989 WHQL")})
    {
        Verify(Bad, ETNWKIntelDriverStatus::UnrecognizedVersion, true);
    }

    TestEqual(TEXT("Minimum version text"), FTNWKIntelDriverPolicy::MinimumVersion.ToString(), FString(TEXT("32.0.101.5989")));
    TestEqual(TEXT("Measurement driver text"), FTNWKIntelDriverPolicy::MeasurementVersion.ToString(), FString(TEXT("32.0.101.7077")));
    return true;
}
#endif
