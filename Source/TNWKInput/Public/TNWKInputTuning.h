#pragma once

#include "TNWKInputTypes.h"

class FConfigFile;

/**
 * How input feels (INP-07). Every value is in the unit it names.
 *
 * Mouse: degrees turned = mouse counts x MouseDegreesPerCount. Nothing else touches it: no frame time, no field of
 * view, no smoothing, no acceleration. One count is one step reported by the mouse, so at 1000 counts per inch the
 * default of 0.05 is a full turn in 18 cm of hand movement. Up and down is four fifths of that, so a small movement of
 * the hand doesn't throw the view at the sky.
 *
 * Stick: degrees turned = shaped deflection (0..1) x StickDegreesPerSecond x frame time.
 */
struct TNWKINPUT_API FTNWKInputTuning
{
    static constexpr float MinMouseDegreesPerCount = 0.002f;
    static constexpr float MaxMouseDegreesPerCount = 0.5f;
    static constexpr float MinHoldSeconds = 0.3f;
    static constexpr float MaxHoldSeconds = 2.0f;

    float MouseDegreesPerCountX = 0.05f;
    float MouseDegreesPerCountY = 0.04f;
    bool bInvertMouseX = false;
    bool bInvertMouseY = false;

    /** At full deflection. */
    float StickDegreesPerSecondX = 180.0f;
    float StickDegreesPerSecondY = 120.0f;
    bool bInvertStickX = false;
    bool bInvertStickY = false;

    /** Radial, as a fraction of full travel. Output starts from zero at the edge, so there is no jump. */
    float MoveDeadZone = 0.15f;
    float LookDeadZone = 0.12f;
    /** Deflection that already counts as full: a worn DualShock 4 rarely reaches 1.0 on the diagonals. */
    float FullDeflection = 0.95f;

    /** 1 is linear. Higher gives finer aim near the centre. Applied to the length, so diagonals stay true. */
    float LookExponent = 1.7f;
    float MoveExponent = 1.0f;

    /** Left stick looks, right stick moves. */
    bool bSwapSticks = false;

    /** For timed holds, 0.3 to 2.0 seconds (P01 test T8). */
    float HoldSeconds = 0.8f;

    ETNWKGlyphStyle PadGlyphs = ETNWKGlyphStyle::DualShock4;

    FTNWKInputTuning();

    ETNWKHoldMode GetHoldMode(ETNWKInputAction Action, ETNWKInputFamily Family) const;
    /** Ignored for actions that can't be a toggle. */
    void SetHoldMode(ETNWKInputAction Action, ETNWKInputFamily Family, ETNWKHoldMode Mode);

    /** Clamp every field; a value that isn't a number returns to its default. */
    void Sanitise();

    void Read(const FConfigFile& File);
    void Write(FConfigFile& File) const;

    /** Hand movement for a full turn, for the settings screen. */
    static float CentimetresPerTurn(float DegreesPerCount, float CountsPerInch);

private:
    ETNWKHoldMode HoldModes[TNWKInputActionCount][TNWKInputFamilyCount];
};

/** Pure functions, so the units can be tested without a player. */
struct TNWKINPUT_API FTNWKInputMath
{
    /** Radial dead zone, rescaled to 0..1, then the response curve on the length. */
    static FVector2D ShapeStick(const FVector2D& Raw, float DeadZone, float FullDeflection, float Exponent);

    /** X yaw right, Y pitch up. Independent of frame rate and field of view. */
    static FVector2D MouseCountsToDegrees(const FVector2D& Counts, const FTNWKInputTuning& Tuning);

    /** Raw stick to degrees this frame. A hitch counts as at most 0.1 s, so the view never spins past the player. */
    static FVector2D StickToDegrees(const FVector2D& Raw, const FTNWKInputTuning& Tuning, float DeltaSeconds);

    /** Opposite keys cancel; diagonals are no faster than straight lines. */
    static FVector2D KeysToMove(bool bForward, bool bBack, bool bLeft, bool bRight);
};
