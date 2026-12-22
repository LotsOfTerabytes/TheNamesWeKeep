#pragma once

#include "CoreMinimal.h"
#include "FrontEnd/TNWKBindingList.h"
#include "TNWKInputBindings.h"

class UTNWKInputSubsystem;

/** The settings screen's "Keys and buttons" page over the live bindings (US-UI-05 over US-ENG-05). Every change is saved at once. */
class FTNWKInputBindingList final : public ITNWKBindingList
{
public:
    explicit FTNWKInputBindingList(UTNWKInputSubsystem* InInput);

    virtual void GetRows(TArray<FTNWKBindingRow>& OutRows) const override;
    virtual ETNWKBindAnswer Bind(FName Action, bool bPad, const FKey& Key, bool bSwap, FText& OutOther) override;
    virtual void ResetDevice(bool bPad) override;

    /** The actions this game answers to, in the order they are listed. An action with nothing behind it is left out. */
    static TConstArrayView<ETNWKInputAction> Listed();

    // Without a player, so the rules can be tested.
    static void ListRows(const FTNWKInputBindingSet& Bindings, bool bSwapSticks, TArray<FTNWKBindingRow>& OutRows);
    /** All or nothing. An action stays on one key in every gameplay context, and an unlisted action gives way without a question. */
    static ETNWKBindAnswer BindIn(FTNWKInputBindingSet& Bindings, FName Action, bool bPad, const FKey& Key, bool bSwap, FText& OutOther);

    /** The action's key in play; invalid when it has none on that device. */
    static FKey KeyOf(const FTNWKInputBindingSet& Bindings, ETNWKInputAction Action, bool bPad);
    /** Every key that works it in play, on both devices. */
    static TArray<FKey> AllKeysOf(const FTNWKInputBindingSet& Bindings, ETNWKInputAction Action);

private:
    TWeakObjectPtr<UTNWKInputSubsystem> Input;
};
