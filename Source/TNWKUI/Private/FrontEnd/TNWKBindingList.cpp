// WRITERS: the messages here are NEW LINES.

#include "FrontEnd/TNWKBindingList.h"

#include "Prompts/TNWKSymbols.h"

#define LOCTEXT_NAMESPACE "TNWKBindings"

namespace TNWKBindingListPrivate
{
    static FText KeyName(const FKey& Key)
    {
        // Shapes have no printed label, so the message says their name.
        const FTNWKSymbolSpec Spec = TNWKSymbols::ForKey(Key);
        switch (Spec.Symbol)
        {
        case ETNWKSymbol::Cross: return LOCTEXT("Cross", "Cross");
        case ETNWKSymbol::Circle: return LOCTEXT("Circle", "Circle");
        case ETNWKSymbol::Square: return LOCTEXT("Square", "Square");
        case ETNWKSymbol::Triangle: return LOCTEXT("Triangle", "Triangle");
        default: return Spec.Label.IsEmpty() ? Key.GetDisplayName() : Spec.Label;
        }
    }

    static bool IsStickDirection(const FKey& Key)
    {
        return Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::Gamepad_LeftStick_Down || Key == EKeys::Gamepad_LeftStick_Left || Key == EKeys::Gamepad_LeftStick_Right
            || Key == EKeys::Gamepad_RightStick_Up || Key == EKeys::Gamepad_RightStick_Down || Key == EKeys::Gamepad_RightStick_Left || Key == EKeys::Gamepad_RightStick_Right;
    }
}

FTNWKBindingsInMemory::FTNWKBindingsInMemory(TArray<FTNWKBindingRow> InDefaults)
    : Defaults(MoveTemp(InDefaults))
    , Rows(Defaults)
{
}

ETNWKBindAnswer FTNWKBindingsInMemory::Bind(FName Action, bool bPad, const FKey& Key, bool bSwap, FText& OutOther)
{
    const auto KeyOf = [bPad](FTNWKBindingRow& Row) -> FKey& { return bPad ? Row.Pad : Row.Keyboard; };
    FTNWKBindingRow* Mine = Rows.FindByPredicate([Action](const FTNWKBindingRow& Each) { return Each.Action == Action; });
    if (!Mine || Mine->IsFixed(bPad) || !Key.IsValid()) { return ETNWKBindAnswer::NotAllowed; }

    FTNWKBindingRow* Other = Rows.FindByPredicate([&](const FTNWKBindingRow& Each) { return Each.Action != Action && Each.GetKey(bPad) == Key; });
    if (Other)
    {
        OutOther = Other->Label;
        if (Other->IsFixed(bPad)) { return ETNWKBindAnswer::NotAllowed; }
        if (!bSwap) { return ETNWKBindAnswer::Taken; }
        if (!Mine->GetKey(bPad).IsValid()) { return ETNWKBindAnswer::LeavesNone; }
        KeyOf(*Other) = Mine->GetKey(bPad);
    }
    KeyOf(*Mine) = Key;
    return ETNWKBindAnswer::Done;
}

void FTNWKBindingsInMemory::ResetDevice(bool bPad)
{
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        (bPad ? Rows[Index].Pad : Rows[Index].Keyboard) = Defaults[Index].GetKey(bPad);
    }
}

bool FTNWKRemapModel::IsBindable(const FKey& Key, bool bPad)
{
    if (!Key.IsValid() || Key.IsGamepadKey() != bPad || Key.IsAxis1D() || Key.IsAxis2D() || Key.IsAxis3D() || Key.IsTouch())
    {
        return false;
    }
    return !TNWKBindingListPrivate::IsStickDirection(Key) && Key != EKeys::LeftCommand && Key != EKeys::RightCommand && Key != EKeys::AnyKey;
}

void FTNWKRemapModel::SetList(const TSharedPtr<ITNWKBindingList>& InList)
{
    List = InList;
    Cancel();
    Refresh();
}

void FTNWKRemapModel::Refresh()
{
    Rows.Reset();
    if (List.IsValid()) { List->GetRows(Rows); }
}

bool FTNWKRemapModel::Begin(int32 Row, bool bPad)
{
    if (!Rows.IsValidIndex(Row) || Rows[Row].IsFixed(bPad)) { return false; }
    Active = Row;
    bActivePad = bPad;
    State = EState::Listening;
    Message = FText::Format(bPad ? LOCTEXT("PressButton", "{0}: press a button on the controller. Options leaves it as it is.")
        : LOCTEXT("PressKey", "{0}: press a key or a mouse button. Esc leaves it as it is."), Rows[Row].Label);
    return true;
}

void FTNWKRemapModel::Cancel()
{
    State = EState::Idle;
    Message = FText();
}

bool FTNWKRemapModel::OnKey(const FKey& Key)
{
    if (State != EState::Listening) { return false; }
    const bool bLeave = Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right;
    if (bLeave)
    {
        Cancel();
    }
    else if (IsBindable(Key, bActivePad))
    {
        Try(Key, false);
    }
    else if (Key.IsGamepadKey() == bActivePad && !TNWKBindingListPrivate::IsStickDirection(Key))
    {
        Message = LOCTEXT("NotThat", "Not that one. Press another.");
    }
    return true;
}

void FTNWKRemapModel::Answer(bool bSwap)
{
    if (State != EState::Asking) { return; }
    if (bSwap) { Try(Wanted, true); }
    else { Cancel(); }
}

void FTNWKRemapModel::Try(const FKey& Key, bool bSwap)
{
    if (!List.IsValid() || !Rows.IsValidIndex(Active)) { Cancel(); return; }
    using TNWKBindingListPrivate::KeyName;
    const FText Label = Rows[Active].Label;
    FText Other;
    switch (List->Bind(Rows[Active].Action, bActivePad, Key, bSwap, Other))
    {
    case ETNWKBindAnswer::Done:
        State = EState::Idle;
        Message = FText::Format(LOCTEXT("Now", "{0} is now {1}."), Label, KeyName(Key));
        break;
    case ETNWKBindAnswer::Taken:
        State = EState::Asking;
        Wanted = Key;
        Message = FText::Format(LOCTEXT("Taken", "{0} is already {1}. Swap the two?"), KeyName(Key), Other);
        break;
    case ETNWKBindAnswer::LeavesNone:
        State = EState::Idle;
        Message = FText::Format(LOCTEXT("LeavesNone", "That would leave {0} with nothing. Give it another first."), Other);
        break;
    default:
        State = EState::Listening;
        Message = LOCTEXT("NotThat", "Not that one. Press another.");
        break;
    }
    Refresh();
}

void FTNWKRemapModel::ResetDevice(bool bPad)
{
    if (!List.IsValid()) { return; }
    List->ResetDevice(bPad);
    Refresh();
    State = EState::Idle;
    Message = bPad ? LOCTEXT("PadReset", "The controller is as it came.") : LOCTEXT("KeysReset", "The keyboard and mouse are as they came.");
}

#undef LOCTEXT_NAMESPACE
