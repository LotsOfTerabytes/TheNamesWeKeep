#pragma once

#include "TNWKInputTypes.h"

class FConfigFile;

/** One slot the player can rebind. */
struct FTNWKBindingRef
{
    ETNWKInputContext Context = ETNWKInputContext::OnFoot;
    ETNWKInputAction Action = ETNWKInputAction::Primary;
    ETNWKInputFamily Family = ETNWKInputFamily::KeyboardMouse;
    int32 Slot = 0;

    bool operator==(const FTNWKBindingRef& Other) const
    {
        return Context == Other.Context && Action == Other.Action && Family == Other.Family && Slot == Other.Slot;
    }
};

enum class ETNWKRebindResult : uint8
{
    Done,
    /** An analog action, an unknown slot, or an action with no place in that context. */
    NotRemappable,
    KeyNotAllowed,
    /** Nothing changed; OutConflicts names the actions already using the key. */
    Conflict,
    /** Nothing changed; the swap would leave the other action without a key it must have, or hand it Escape or Options. */
    WouldUnbindRequired
};

enum class ETNWKConflictPolicy : uint8
{
    Refuse,
    /** Give the other action the key this one is giving up. */
    Swap
};

/**
 * The player's bindings: the registry's defaults plus changes. Every change is all or nothing, and only changes
 * are saved, so a better default still reaches a player who never touched that action.
 */
class TNWKINPUT_API FTNWKInputBindingSet
{
public:
    FTNWKInputBindingSet();

    void ResetToDefaults();
    void ResetFamily(ETNWKInputFamily Family);

    FKey GetKey(const FTNWKBindingRef& Ref) const;

    /** First bound key for prompts. Invalid if the action has none in that context. */
    FKey GetFirstKey(ETNWKInputContext Context, ETNWKInputAction Action, ETNWKInputFamily Family) const;

    /** Rebind one context only. */
    ETNWKRebindResult Rebind(const FTNWKBindingRef& Ref, const FKey& Key, ETNWKConflictPolicy Policy,
        TArray<FTNWKBindingRef>* OutConflicts = nullptr);

    /** Rebind an action in every gameplay context at once: what a player means by "change the Use key". */
    ETNWKRebindResult RebindInGameplay(ETNWKInputAction Action, ETNWKInputFamily Family, int32 Slot, const FKey& Key,
        ETNWKConflictPolicy Policy, TArray<FTNWKBindingRef>* OutConflicts = nullptr);

    ETNWKRebindResult Clear(const FTNWKBindingRef& Ref);

    bool HasConflicts(ETNWKInputFamily Family) const;
    bool IsDefault() const;

    /** Keys by registry row index, for the context builder. */
    const FKey& GetRowKey(int32 Row, ETNWKInputFamily Family, int32 Slot) const;

    /** Unknown actions and bad keys are ignored; a device whose saved layout can't work goes back to its defaults. */
    void Read(const FConfigFile& File);
    void Write(FConfigFile& File) const;

private:
    struct FRowKeys
    {
        FKey Keys[TNWKInputFamilyCount][TNWKInputSlotCount];
    };

    ETNWKRebindResult ApplyRebind(TConstArrayView<int32> TargetRows, ETNWKInputFamily Family, int32 Slot, const FKey& Key,
        ETNWKConflictPolicy Policy, TArray<FTNWKBindingRef>* OutConflicts);
    bool RowHasConflict(int32 Row, ETNWKInputFamily Family, TArray<FTNWKBindingRef>* OutConflicts) const;
    bool IsRequiredRowUnbound(int32 Row, ETNWKInputFamily Family) const;

    TArray<FRowKeys> Rows;
};
