#include "TNWKInputTuning.h"

#include "Misc/ConfigCacheIni.h"
#include "Misc/DefaultValueHelper.h"
#include "TNWKInputActionRegistry.h"

namespace TNWKInputTuningPrivate
{
    constexpr int32 SaveVersion = 1;
    constexpr float LongestStickFrame = 0.1f;
    const TCHAR* const Section = TEXT("TNWK.InputTuning");

    FString MakeHoldKey(ETNWKInputAction Action, ETNWKInputFamily Family)
    {
        return FString::Printf(TEXT("Toggle.%s.%s"), FTNWKInputActionRegistry::GetInfo(Action).Id, FTNWKInputActionRegistry::GetFamilyId(Family));
    }

    void ReadFloat(const FConfigFile& File, const TCHAR* Key, float& Value)
    {
        FString Text;
        float Parsed = 0.0f;
        if (File.GetString(Section, Key, Text) && FDefaultValueHelper::ParseFloat(Text, Parsed))
        {
            Value = Parsed;
        }
    }

    void ReadBool(const FConfigFile& File, const TCHAR* Key, bool& bValue)
    {
        FString Text;
        if (File.GetString(Section, Key, Text))
        {
            bValue = Text.ToBool();
        }
    }

    void WriteFloat(FConfigFile& File, const TCHAR* Key, float Value)
    {
        File.SetString(Section, Key, *FString::Printf(TEXT("%.6f"), Value));
    }

    void WriteBool(FConfigFile& File, const TCHAR* Key, bool bValue)
    {
        File.SetString(Section, Key, bValue ? TEXT("True") : TEXT("False"));
    }

    void ClampOrDefault(float& Value, float Low, float High, float Default)
    {
        Value = FMath::IsFinite(Value) ? FMath::Clamp(Value, Low, High) : Default;
    }
}

FTNWKInputTuning::FTNWKInputTuning()
{
    for (int32 Action = 0; Action < TNWKInputActionCount; ++Action)
    {
        for (int32 Family = 0; Family < TNWKInputFamilyCount; ++Family)
        {
            HoldModes[Action][Family] = ETNWKHoldMode::Hold;
        }
    }
    // Holding a stick click while steering with the same thumb hurts, so L3 is a toggle from the start.
    HoldModes[static_cast<int32>(ETNWKInputAction::Run)][static_cast<int32>(ETNWKInputFamily::Gamepad)] = ETNWKHoldMode::Toggle;
}

ETNWKHoldMode FTNWKInputTuning::GetHoldMode(ETNWKInputAction Action, ETNWKInputFamily Family) const
{
    return HoldModes[static_cast<int32>(Action)][static_cast<int32>(Family)];
}

void FTNWKInputTuning::SetHoldMode(ETNWKInputAction Action, ETNWKInputFamily Family, ETNWKHoldMode Mode)
{
    if (FTNWKInputActionRegistry::GetInfo(Action).bCanToggle)
    {
        HoldModes[static_cast<int32>(Action)][static_cast<int32>(Family)] = Mode;
    }
}

void FTNWKInputTuning::Sanitise()
{
    using namespace TNWKInputTuningPrivate;
    const FTNWKInputTuning Default;
    ClampOrDefault(MouseDegreesPerCountX, MinMouseDegreesPerCount, MaxMouseDegreesPerCount, Default.MouseDegreesPerCountX);
    ClampOrDefault(MouseDegreesPerCountY, MinMouseDegreesPerCount, MaxMouseDegreesPerCount, Default.MouseDegreesPerCountY);
    ClampOrDefault(StickDegreesPerSecondX, 20.0f, 600.0f, Default.StickDegreesPerSecondX);
    ClampOrDefault(StickDegreesPerSecondY, 20.0f, 600.0f, Default.StickDegreesPerSecondY);
    ClampOrDefault(MoveDeadZone, 0.0f, 0.6f, Default.MoveDeadZone);
    ClampOrDefault(LookDeadZone, 0.0f, 0.6f, Default.LookDeadZone);
    ClampOrDefault(FullDeflection, 0.7f, 1.0f, Default.FullDeflection);
    ClampOrDefault(LookExponent, 1.0f, 3.0f, Default.LookExponent);
    ClampOrDefault(MoveExponent, 1.0f, 3.0f, Default.MoveExponent);
    ClampOrDefault(HoldSeconds, MinHoldSeconds, MaxHoldSeconds, Default.HoldSeconds);
}

void FTNWKInputTuning::Read(const FConfigFile& File)
{
    using namespace TNWKInputTuningPrivate;
    *this = FTNWKInputTuning();

    ReadFloat(File, TEXT("MouseDegreesPerCountX"), MouseDegreesPerCountX);
    ReadFloat(File, TEXT("MouseDegreesPerCountY"), MouseDegreesPerCountY);
    ReadBool(File, TEXT("InvertMouseX"), bInvertMouseX);
    ReadBool(File, TEXT("InvertMouseY"), bInvertMouseY);
    ReadFloat(File, TEXT("StickDegreesPerSecondX"), StickDegreesPerSecondX);
    ReadFloat(File, TEXT("StickDegreesPerSecondY"), StickDegreesPerSecondY);
    ReadBool(File, TEXT("InvertStickX"), bInvertStickX);
    ReadBool(File, TEXT("InvertStickY"), bInvertStickY);
    ReadFloat(File, TEXT("MoveDeadZone"), MoveDeadZone);
    ReadFloat(File, TEXT("LookDeadZone"), LookDeadZone);
    ReadFloat(File, TEXT("FullDeflection"), FullDeflection);
    ReadFloat(File, TEXT("LookExponent"), LookExponent);
    ReadFloat(File, TEXT("MoveExponent"), MoveExponent);
    ReadBool(File, TEXT("SwapSticks"), bSwapSticks);
    ReadFloat(File, TEXT("HoldSeconds"), HoldSeconds);

    bool bGenericPad = false;
    ReadBool(File, TEXT("GenericPadGlyphs"), bGenericPad);
    PadGlyphs = bGenericPad ? ETNWKGlyphStyle::GenericPad : ETNWKGlyphStyle::DualShock4;

    for (int32 Index = 0; Index < TNWKInputActionCount; ++Index)
    {
        const ETNWKInputAction Action = static_cast<ETNWKInputAction>(Index);
        for (const ETNWKInputFamily Family : { ETNWKInputFamily::KeyboardMouse, ETNWKInputFamily::Gamepad })
        {
            bool bToggle = GetHoldMode(Action, Family) == ETNWKHoldMode::Toggle;
            ReadBool(File, *MakeHoldKey(Action, Family), bToggle);
            SetHoldMode(Action, Family, bToggle ? ETNWKHoldMode::Toggle : ETNWKHoldMode::Hold);
        }
    }
    Sanitise();
}

void FTNWKInputTuning::Write(FConfigFile& File) const
{
    using namespace TNWKInputTuningPrivate;
    File.Remove(Section);
    File.SetString(Section, TEXT("Version"), *LexToString(SaveVersion));

    WriteFloat(File, TEXT("MouseDegreesPerCountX"), MouseDegreesPerCountX);
    WriteFloat(File, TEXT("MouseDegreesPerCountY"), MouseDegreesPerCountY);
    WriteBool(File, TEXT("InvertMouseX"), bInvertMouseX);
    WriteBool(File, TEXT("InvertMouseY"), bInvertMouseY);
    WriteFloat(File, TEXT("StickDegreesPerSecondX"), StickDegreesPerSecondX);
    WriteFloat(File, TEXT("StickDegreesPerSecondY"), StickDegreesPerSecondY);
    WriteBool(File, TEXT("InvertStickX"), bInvertStickX);
    WriteBool(File, TEXT("InvertStickY"), bInvertStickY);
    WriteFloat(File, TEXT("MoveDeadZone"), MoveDeadZone);
    WriteFloat(File, TEXT("LookDeadZone"), LookDeadZone);
    WriteFloat(File, TEXT("FullDeflection"), FullDeflection);
    WriteFloat(File, TEXT("LookExponent"), LookExponent);
    WriteFloat(File, TEXT("MoveExponent"), MoveExponent);
    WriteBool(File, TEXT("SwapSticks"), bSwapSticks);
    WriteFloat(File, TEXT("HoldSeconds"), HoldSeconds);
    WriteBool(File, TEXT("GenericPadGlyphs"), PadGlyphs == ETNWKGlyphStyle::GenericPad);

    for (int32 Index = 0; Index < TNWKInputActionCount; ++Index)
    {
        const ETNWKInputAction Action = static_cast<ETNWKInputAction>(Index);
        if (!FTNWKInputActionRegistry::GetInfo(Action).bCanToggle)
        {
            continue;
        }
        for (const ETNWKInputFamily Family : { ETNWKInputFamily::KeyboardMouse, ETNWKInputFamily::Gamepad })
        {
            WriteBool(File, *MakeHoldKey(Action, Family), GetHoldMode(Action, Family) == ETNWKHoldMode::Toggle);
        }
    }
}

float FTNWKInputTuning::CentimetresPerTurn(float DegreesPerCount, float CountsPerInch)
{
    const float DegreesPerInch = DegreesPerCount * CountsPerInch;
    return DegreesPerInch > UE_SMALL_NUMBER ? 360.0f / DegreesPerInch * 2.54f : 0.0f;
}

FVector2D FTNWKInputMath::ShapeStick(const FVector2D& Raw, float DeadZone, float FullDeflection, float Exponent)
{
    const double Length = Raw.Size();
    if (Length <= DeadZone || FullDeflection <= DeadZone)
    {
        return FVector2D::ZeroVector;
    }
    const double Travel = FMath::Clamp((Length - DeadZone) / (FullDeflection - DeadZone), 0.0, 1.0);
    return Raw / Length * FMath::Pow(Travel, static_cast<double>(Exponent));
}

FVector2D FTNWKInputMath::MouseCountsToDegrees(const FVector2D& Counts, const FTNWKInputTuning& Tuning)
{
    return FVector2D(
        Counts.X * Tuning.MouseDegreesPerCountX * (Tuning.bInvertMouseX ? -1.0 : 1.0),
        Counts.Y * Tuning.MouseDegreesPerCountY * (Tuning.bInvertMouseY ? -1.0 : 1.0));
}

FVector2D FTNWKInputMath::StickToDegrees(const FVector2D& Raw, const FTNWKInputTuning& Tuning, float DeltaSeconds)
{
    const FVector2D Shaped = ShapeStick(Raw, Tuning.LookDeadZone, Tuning.FullDeflection, Tuning.LookExponent);
    const double Seconds = FMath::Clamp(DeltaSeconds, 0.0f, TNWKInputTuningPrivate::LongestStickFrame);
    return FVector2D(
        Shaped.X * Tuning.StickDegreesPerSecondX * Seconds * (Tuning.bInvertStickX ? -1.0 : 1.0),
        Shaped.Y * Tuning.StickDegreesPerSecondY * Seconds * (Tuning.bInvertStickY ? -1.0 : 1.0));
}

FVector2D FTNWKInputMath::KeysToMove(bool bForward, bool bBack, bool bLeft, bool bRight)
{
    const FVector2D Move((bRight ? 1.0 : 0.0) - (bLeft ? 1.0 : 0.0), (bForward ? 1.0 : 0.0) - (bBack ? 1.0 : 0.0));
    return Move.GetSafeNormal();
}
