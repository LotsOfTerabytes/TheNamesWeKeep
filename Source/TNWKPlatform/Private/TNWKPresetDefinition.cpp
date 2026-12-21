#include "TNWKPresetDefinition.h"

bool UTNWKPresetDefinition::IsProtectedConsoleVariable(FName Name)
{
    const FString Key = Name.ToString().ToLower();
    if (!Key.StartsWith(TEXT("r.")))
    {
        return true;
    }

    // Department entries cannot reach higher-level scalability groups or the preset's own controls.
    static const TCHAR* ProtectedTerms[] = {
        TEXT("exposure"), TEXT("eyeadaptation"), TEXT("tonemap"), TEXT("tonecurve"),
        TEXT("color"), TEXT("colour"), TEXT("sun"), TEXT("skylight"),
        TEXT("skyatmosphere"), TEXT("fog"), TEXT("whitebalance"), TEXT("temperature"),
        TEXT("grading"), TEXT("saturation"), TEXT("contrast"), TEXT("weather"), TEXT("season")
    };
    for (const TCHAR* Term : ProtectedTerms)
    {
        if (Key.Contains(Term, ESearchCase::CaseSensitive))
        {
            return true;
        }
    }

    return Key == TEXT("r.screenpercentage") || Key == TEXT("r.streaming.poolsize") || Key == TEXT("r.vsync") ||
        Key.StartsWith(TEXT("r.dynamicres.")) || Key.Contains(TEXT(".lut")) || Key.EndsWith(TEXT("lut"));
}
