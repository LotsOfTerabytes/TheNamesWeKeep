#include "Wiring/TNWKInputBindingList.h"

#include "TNWKInputActionRegistry.h"
#include "TNWKInputSubsystem.h"

namespace TNWKInputBindingListPrivate
{
    using EAction = ETNWKInputAction;

    constexpr ETNWKInputContext PlayContexts[] = { ETNWKInputContext::Shared, ETNWKInputContext::OnFoot, ETNWKInputContext::Riding, ETNWKInputContext::Carry };

    ETNWKInputFamily FamilyOf(bool bPad) { return bPad ? ETNWKInputFamily::Gamepad : ETNWKInputFamily::KeyboardMouse; }

    bool IsDirection(EAction Action) { return Action >= EAction::MoveForward && Action <= EAction::MoveRight; }

    const FText& LabelOf(EAction Action) { return FTNWKInputActionRegistry::GetInfo(Action).Label; }

    FTNWKBindingRef MakeRef(ETNWKInputContext Context, EAction Action, ETNWKInputFamily Family, int32 Slot)
    {
        FTNWKBindingRef Ref;
        Ref.Context = Context;
        Ref.Action = Action;
        Ref.Family = Family;
        Ref.Slot = Slot;
        return Ref;
    }
}

TConstArrayView<ETNWKInputAction> FTNWKInputBindingList::Listed()
{
    using enum ETNWKInputAction;
    // Look closer has nothing behind it yet: add it here with the system that reads it.
    static const ETNWKInputAction Actions[] = { MoveForward, MoveBack, MoveLeft, MoveRight, Look, Run, WalkToggle, Jump, Primary, Back, Mount, Whistle,
        Map, Journal, Objective, Aim, Fire, Hands, Warn, Adjust, Draw, Camera, Zoom, Pause };
    return Actions;
}

FTNWKInputBindingList::FTNWKInputBindingList(UTNWKInputSubsystem* InInput)
    : Input(InInput)
{
}

FKey FTNWKInputBindingList::KeyOf(const FTNWKInputBindingSet& Bindings, ETNWKInputAction Action, bool bPad)
{
    using namespace TNWKInputBindingListPrivate;
    for (const ETNWKInputContext Context : PlayContexts)
    {
        const FKey Key = Bindings.GetFirstKey(Context, Action, FamilyOf(bPad));
        if (Key.IsValid()) { return Key; }
    }
    return FKey();
}

TArray<FKey> FTNWKInputBindingList::AllKeysOf(const FTNWKInputBindingSet& Bindings, ETNWKInputAction Action)
{
    using namespace TNWKInputBindingListPrivate;
    TArray<FKey> Out;
    for (const ETNWKInputContext Context : PlayContexts)
    {
        for (const bool bPad : { false, true })
        {
            for (int32 Slot = 0; Slot < TNWKInputSlotCount; ++Slot)
            {
                const FKey Key = Bindings.GetKey(MakeRef(Context, Action, FamilyOf(bPad), Slot));
                if (Key.IsValid()) { Out.AddUnique(Key); }
            }
        }
    }
    return Out;
}

void FTNWKInputBindingList::ListRows(const FTNWKInputBindingSet& Bindings, bool bSwapSticks, TArray<FTNWKBindingRow>& OutRows)
{
    using namespace TNWKInputBindingListPrivate;
    const FKey MoveStick = bSwapSticks ? EKeys::Gamepad_Right2D : EKeys::Gamepad_Left2D;
    const FKey LookStick = bSwapSticks ? EKeys::Gamepad_Left2D : EKeys::Gamepad_Right2D;
    OutRows.Reset();
    for (const EAction Action : Listed())
    {
        const FTNWKInputActionInfo& Info = FTNWKInputActionRegistry::GetInfo(Action);
        FTNWKBindingRow& Row = OutRows.AddDefaulted_GetRef();
        Row.Action = FName(Info.Id);
        Row.Label = Info.Label;
        Row.Keyboard = KeyOf(Bindings, Action, false);
        Row.Pad = IsDirection(Action) ? MoveStick : Action == EAction::Look ? LookStick : KeyOf(Bindings, Action, true);
        Row.bKeyboardFixed = Info.bAnalog;
        Row.bPadFixed = Info.bAnalog || IsDirection(Action);
    }
}

ETNWKBindAnswer FTNWKInputBindingList::BindIn(FTNWKInputBindingSet& Bindings, FName ActionId, bool bPad, const FKey& Key, bool bSwap, FText& OutOther)
{
    using namespace TNWKInputBindingListPrivate;
    const EAction* Found = Listed().FindByPredicate([ActionId](EAction Each) { return FName(FTNWKInputActionRegistry::GetInfo(Each).Id) == ActionId; });
    if (!Found || (bPad && IsDirection(*Found))) { return ETNWKBindAnswer::NotAllowed; }
    const EAction Action = *Found;
    const ETNWKInputFamily Family = FamilyOf(bPad);

    // The key on show is the one that changes, whichever slot it sits in.
    const FKey Old = KeyOf(Bindings, Action, bPad);
    int32 Slot = 0;
    for (const ETNWKInputContext Context : PlayContexts)
    {
        if (Old.IsValid() && Bindings.GetKey(MakeRef(Context, Action, Family, 1)) == Old) { Slot = 1; }
    }

    FTNWKInputBindingSet Next = Bindings;
    TArray<FTNWKBindingRef> Clashes;
    ETNWKRebindResult Result = Next.RebindInGameplay(Action, Family, Slot, Key, ETNWKConflictPolicy::Refuse, &Clashes);
    if (Result == ETNWKRebindResult::Conflict)
    {
        const FTNWKBindingRef* Asked = Clashes.FindByPredicate([](const FTNWKBindingRef& Each) { return Listed().Contains(Each.Action); });
        if (Asked)
        {
            OutOther = LabelOf(Asked->Action);
            if (!bSwap) { return ETNWKBindAnswer::Taken; }
            if (!Old.IsValid() || FTNWKInputActionRegistry::IsReservedFrom(Asked->Context, Asked->Action, Old)) { return ETNWKBindAnswer::LeavesNone; }
        }
        Result = Next.RebindInGameplay(Action, Family, Slot, Key, ETNWKConflictPolicy::Swap, nullptr);
        if (Result != ETNWKRebindResult::Done)
        {
            if (Asked) { return ETNWKBindAnswer::LeavesNone; }
            // Only actions with nothing behind them yet: they go without.
            for (const FTNWKBindingRef& Clash : Clashes) { Next.Clear(Clash); }
            Result = Next.RebindInGameplay(Action, Family, Slot, Key, ETNWKConflictPolicy::Refuse, nullptr);
        }
        // The other action changes where it doesn't meet this one too: walking and riding keep one key for one thing.
        for (const FTNWKBindingRef& Clash : Clashes)
        {
            for (const ETNWKInputContext Context : PlayContexts)
            {
                const FTNWKBindingRef Ref = MakeRef(Context, Clash.Action, Family, Clash.Slot);
                if (Result != ETNWKRebindResult::Done || Next.GetKey(Ref) != Key) { continue; }
                Result = Old.IsValid() ? Next.Rebind(Ref, Old, ETNWKConflictPolicy::Refuse) : Next.Clear(Ref);
                if (Result != ETNWKRebindResult::Done) { return ETNWKBindAnswer::LeavesNone; }
            }
        }
    }
    if (Result != ETNWKRebindResult::Done) { return ETNWKBindAnswer::NotAllowed; }
    Bindings = Next;
    return ETNWKBindAnswer::Done;
}

void FTNWKInputBindingList::GetRows(TArray<FTNWKBindingRow>& OutRows) const
{
    if (const UTNWKInputSubsystem* Layer = Input.Get()) { ListRows(Layer->GetBindings(), Layer->GetTuning().bSwapSticks, OutRows); }
}

ETNWKBindAnswer FTNWKInputBindingList::Bind(FName Action, bool bPad, const FKey& Key, bool bSwap, FText& OutOther)
{
    UTNWKInputSubsystem* Layer = Input.Get();
    if (!Layer) { return ETNWKBindAnswer::NotAllowed; }
    FTNWKInputBindingSet Next = Layer->GetBindings();
    const ETNWKBindAnswer Answer = BindIn(Next, Action, bPad, Key, bSwap, OutOther);
    if (Answer == ETNWKBindAnswer::Done)
    {
        Layer->SetBindings(Next);
        Layer->SaveUserSettings();
    }
    return Answer;
}

void FTNWKInputBindingList::ResetDevice(bool bPad)
{
    if (UTNWKInputSubsystem* Layer = Input.Get())
    {
        Layer->ResetBindings(TNWKInputBindingListPrivate::FamilyOf(bPad));
        Layer->SaveUserSettings();
    }
}
