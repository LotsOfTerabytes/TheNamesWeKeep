// The Names We Keep: unofficial fan concept. Prompt logic without widgets (US-UI-01): hold timing, the ring, which
// symbol set is in use, how many prompts stack, and the lint rule for verbs. All of it is testable without a screen.

#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

/** Button roles (INP-02). Prompts stack in this order, the primary verb nearest the corner. */
enum class ETNWKPromptRole : uint8
{
    Primary,
    Back,
    Adjust,
    Doors,
    Count
};

/** One prompt: a plain verb and how to do it. A verb that is not available is left out, never greyed. */
struct TNWKUI_API FTNWKPromptEntry
{
    FText Verb;
    ETNWKPromptRole Role = ETNWKPromptRole::Primary;
    bool bHold = false;
    /** The hold is a toggle: one press starts it and a second lets go. */
    bool bToggle = false;
    /** 0 to 1, from FTNWKHoldTracker or the input layer. */
    float Progress = 0.0f;
    bool bPressed = false;
};

/** What the play screen may show. */
enum class ETNWKHudMode : uint8
{
    Normal,
    /** The C5_05 walk and the C6_05 visit: one allowed role and nothing else. */
    OnlyRole,
    /** The execution transition: nothing at all. */
    Nothing
};

/** The one source of hold timing: the ring and the input trigger both ask here, so they never disagree. */
struct TNWKUI_API FTNWKHoldPolicy
{
    static constexpr float DefaultSeconds = 0.8f;
    static constexpr float MinSeconds = 0.3f;
    static constexpr float MaxSeconds = 2.0f;

    /** The authored time scaled by the player's setting (0.8 s leaves it alone), within 0.3 to 2.0 s. */
    static float EffectiveSeconds(float AuthoredSeconds, float PlayerSeconds);
};

/** One hold in progress. Held by default; with toggle on, one press starts it and a second press lets go. */
struct TNWKUI_API FTNWKHoldTracker
{
    /** Call every frame with the button's state. True on the one frame the hold completes. */
    bool Update(bool bDown, float DeltaSeconds, float EffectiveSeconds, bool bToggle);
    void Reset();
    float GetProgress() const { return Progress; }

private:
    float Progress = 0.0f;
    bool bWasDown = false;
    bool bRunning = false;
    /** Completed, and waiting for the button to come up before another can start. */
    bool bSpent = false;
};

/**
 * Which symbol set is showing (INP-03). Any key, click or button switches at once; mouse movement only after 50 px of
 * travel, so a nudged mouse never makes prompts flicker.
 */
struct TNWKUI_API FTNWKSymbolSwitch
{
    static constexpr float MouseTravelPx = 50.0f;
    static constexpr float StickThreshold = 0.3f;

    /** Each returns true when the set changed. */
    bool OnKeyOrButton(const FKey& Key);
    bool OnStick(float Value);
    bool OnMouseTravel(float Pixels);
    bool Set(bool bInController);

    bool IsController() const { return bController; }

private:
    bool bController = false;
    float Travel = 0.0f;
};

namespace TNWKPrompts
{
    inline constexpr int32 MaxVisible = 3;
    inline constexpr int32 MaxVerbLength = 24;

    /** Orders by role, drops empty verbs and what the mode hides, and keeps at most three. */
    TNWKUI_API void Arrange(TArray<FTNWKPromptEntry>& Prompts, ETNWKHudMode Mode, ETNWKPromptRole AllowedRole);

    /** The lint rule for verbs: empty when the verb is fine, otherwise one plain sentence per problem. */
    TNWKUI_API TArray<FString> LintVerb(const FString& Verb);
}
