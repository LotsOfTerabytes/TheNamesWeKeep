// The Names We Keep: unofficial fan concept. What the remapping page needs from whoever owns the bindings (US-UI-05).
// TNWKUI doesn't depend on TNWKInput: the game implements ITNWKBindingList over UTNWKInputSubsystem in a few lines
// (GetRows from GetFirstKey, Bind from RebindInGameplay with Refuse or Swap, ResetDevice from ResetBindings) and saves there.

#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

struct TNWKUI_API FTNWKBindingRow
{
    FName Action;
    /** What it does, in plain words: "Run", "Mount or get down". */
    FText Label;
    FKey Keyboard;
    FKey Pad;
    /** Shown, not changed: a stick, or the mouse itself. */
    bool bKeyboardFixed = false;
    bool bPadFixed = false;

    const FKey& GetKey(bool bPad) const { return bPad ? Pad : Keyboard; }
    bool IsFixed(bool bPad) const { return bPad ? bPadFixed : bKeyboardFixed; }
};

enum class ETNWKBindAnswer : uint8
{
    Done,
    /** This key can't be used for that. */
    NotAllowed,
    /** Nothing changed: OutOther names the action that has the key. */
    Taken,
    /** Nothing changed: the swap would leave something that must have a key without one. */
    LeavesNone
};

class TNWKUI_API ITNWKBindingList
{
public:
    virtual ~ITNWKBindingList() = default;

    virtual void GetRows(TArray<FTNWKBindingRow>& OutRows) const = 0;
    /** All or nothing. With bSwap, whatever has the key takes the one this action gives up. */
    virtual ETNWKBindAnswer Bind(FName Action, bool bPad, const FKey& Key, bool bSwap, FText& OutOther) = 0;
    virtual void ResetDevice(bool bPad) = 0;
};

/** Bindings held in memory: for tests, and until the real ones are handed over. Every action must keep a key. */
class TNWKUI_API FTNWKBindingsInMemory final : public ITNWKBindingList
{
public:
    explicit FTNWKBindingsInMemory(TArray<FTNWKBindingRow> InDefaults);

    virtual void GetRows(TArray<FTNWKBindingRow>& OutRows) const override { OutRows = Rows; }
    virtual ETNWKBindAnswer Bind(FName Action, bool bPad, const FKey& Key, bool bSwap, FText& OutOther) override;
    virtual void ResetDevice(bool bPad) override;

private:
    TArray<FTNWKBindingRow> Defaults;
    TArray<FTNWKBindingRow> Rows;
};

/** The remapping page without a widget: pick an action, press a key, answer if something else has it. */
class TNWKUI_API FTNWKRemapModel
{
public:
    enum class EState : uint8
    {
        Idle,
        /** Waiting for a key or a button. */
        Listening,
        /** The key is taken: swap, or leave it? */
        Asking
    };

    void SetList(const TSharedPtr<ITNWKBindingList>& InList);
    const TArray<FTNWKBindingRow>& GetRows() const { return Rows; }

    /** False for a fixed row or an unknown one. */
    bool Begin(int32 Row, bool bPad);
    /**
     * A key went down. True when the model used it: while listening it uses everything, so nothing behind it moves. Escape and
     * Options always leave without changing anything, so pausing can never be lost to another action.
     */
    bool OnKey(const FKey& Key);
    void Answer(bool bSwap);
    void Cancel();
    void ResetDevice(bool bPad);

    EState GetState() const { return State; }
    int32 GetRow() const { return Active; }
    bool IsPad() const { return bActivePad; }
    /** What to tell the player now. Empty when there is nothing to say. */
    const FText& GetMessage() const { return Message; }

    /** A key that can be bound on that device: no sticks, no mouse movement, no Windows keys. */
    static bool IsBindable(const FKey& Key, bool bPad);

private:
    void Refresh();
    void Try(const FKey& Key, bool bSwap);

    TSharedPtr<ITNWKBindingList> List;
    TArray<FTNWKBindingRow> Rows;
    FText Message;
    FKey Wanted;
    EState State = EState::Idle;
    int32 Active = INDEX_NONE;
    bool bActivePad = false;
};
