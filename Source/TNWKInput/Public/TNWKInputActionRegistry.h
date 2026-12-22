#pragma once

#include "TNWKInputTypes.h"

struct FTNWKInputActionInfo
{
    ETNWKInputAction Action = ETNWKInputAction::Count;

    /** Stable text ID used in saved settings. Never change one that has shipped. */
    const TCHAR* Id = TEXT("");

    /** Name on the remapping screen. New text for the writers to approve. */
    FText Label;

    /** A stick or the mouse. Not remappable key by key; see FTNWKInputTuning::bSwapSticks. */
    bool bAnalog = false;

    /** The player may turn the hold into a toggle (D-CH-08). */
    bool bCanToggle = false;

    /** A state rather than a press: a button already held when the context changes takes effect at once. */
    bool bContinuous = false;

    /** Can never be left without a binding on a device that has one by default. */
    bool bRequired = false;

    /** A toggled-on state ends when the player stands still. */
    bool bEndsWhenStill = false;
};

/** One action in one context, with its default keys. An invalid key means an empty slot. */
struct FTNWKInputBindingRow
{
    ETNWKInputContext Context = ETNWKInputContext::Shared;
    ETNWKInputAction Action = ETNWKInputAction::Count;
    FKey Defaults[TNWKInputFamilyCount][TNWKInputSlotCount];
};

/** The one table of game actions, contexts and default bindings (INP-01, INP-02, INP-08). Game thread only. */
class TNWKINPUT_API FTNWKInputActionRegistry
{
public:
    static const FTNWKInputActionInfo& GetInfo(ETNWKInputAction Action);
    static TConstArrayView<FTNWKInputBindingRow> GetRows();

    /** INDEX_NONE when the action has no place in that context. */
    static int32 FindRow(ETNWKInputContext Context, ETNWKInputAction Action);

    static const TCHAR* GetContextId(ETNWKInputContext Context);
    static const TCHAR* GetFamilyId(ETNWKInputFamily Family);

    /** Two contexts whose bindings can be live at the same moment, so the same key in both is a conflict. */
    static bool CanBeActiveTogether(ETNWKInputContext A, ETNWKInputContext B);

    static ETNWKInputFamily GetKeyFamily(const FKey& Key);

    /** False for axes, stick directions, touch, the console key, the Windows keys, and keys of the other family. */
    static bool IsBindableKey(const FKey& Key, ETNWKInputFamily Family);

    /**
     * Escape and Options. They always pause, whatever else Pause is bound to, and no other gameplay action can take
     * them, so there is no layout a player can't get out of. An invalid key for every other action.
     */
    static FKey GetReservedKey(ETNWKInputAction Action, ETNWKInputFamily Family);
    /** True when the key belongs to another action for good. */
    static bool IsReservedFrom(ETNWKInputContext Context, ETNWKInputAction Action, const FKey& Key);

    /** The digital echoes of a stick (Gamepad_LeftStick_Up and the rest). */
    static bool IsStickDirection(const FKey& Key);
};
