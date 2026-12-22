#include "TNWKInputContextSet.h"

#include "InputAction.h"
#include "InputMappingContext.h"
#include "TNWKInputActionRegistry.h"
#include "TNWKInputBindings.h"

namespace TNWKInputContextSetPrivate
{
    FKey SwapStick(const FKey& Key)
    {
        if (Key == EKeys::Gamepad_Left2D)
        {
            return EKeys::Gamepad_Right2D;
        }
        return Key == EKeys::Gamepad_Right2D ? EKeys::Gamepad_Left2D : Key;
    }
}

void UTNWKInputContextSet::CreateObjects()
{
    for (int32 Index = 0; Index < TNWKInputActionCount; ++Index)
    {
        const FTNWKInputActionInfo& Info = FTNWKInputActionRegistry::GetInfo(static_cast<ETNWKInputAction>(Index));
        for (const ETNWKInputFamily Family : { ETNWKInputFamily::KeyboardMouse, ETNWKInputFamily::Gamepad })
        {
            const FString ActionName = FString::Printf(TEXT("IA_%s_%s"), Info.Id, FTNWKInputActionRegistry::GetFamilyId(Family));
            UInputAction* InputAction = NewObject<UInputAction>(this, FName(*ActionName));
            InputAction->ValueType = Info.bAnalog ? EInputActionValueType::Axis2D : EInputActionValueType::Boolean;
            // Clashes are settled when a key is bound, so no action hides another here.
            InputAction->bConsumeInput = false;
            // Menus are used while the game is paused.
            InputAction->bTriggerWhenPaused = true;
            Actions.Add(InputAction);
        }
    }
    for (int32 Index = 0; Index < TNWKInputContextCount; ++Index)
    {
        const FString ContextName = FString::Printf(TEXT("IMC_%s"), FTNWKInputActionRegistry::GetContextId(static_cast<ETNWKInputContext>(Index)));
        MappingContexts.Add(NewObject<UInputMappingContext>(this, FName(*ContextName)));
    }
}

void UTNWKInputContextSet::Build(const FTNWKInputBindingSet& Bindings, bool bSwapSticks)
{
    if (Actions.IsEmpty())
    {
        CreateObjects();
    }
    for (UInputMappingContext* MappingContext : MappingContexts)
    {
        MappingContext->UnmapAll();
    }

    const TConstArrayView<FTNWKInputBindingRow> Table = FTNWKInputActionRegistry::GetRows();
    for (int32 Row = 0; Row < Table.Num(); ++Row)
    {
        UInputMappingContext* MappingContext = MappingContexts[static_cast<int32>(Table[Row].Context)];
        for (const ETNWKInputFamily Family : { ETNWKInputFamily::KeyboardMouse, ETNWKInputFamily::Gamepad })
        {
            for (int32 Slot = 0; Slot < TNWKInputSlotCount; ++Slot)
            {
                const FKey& Key = Bindings.GetRowKey(Row, Family, Slot);
                if (Key.IsValid())
                {
                    MappingContext->MapKey(GetAction(Table[Row].Action, Family), bSwapSticks ? TNWKInputContextSetPrivate::SwapStick(Key) : Key);
                }
            }
            // Escape and Options pause even when the player has given Pause another key.
            const FKey Reserved = FTNWKInputActionRegistry::GetReservedKey(Table[Row].Action, Family);
            if (Table[Row].Context != ETNWKInputContext::Menu && Reserved.IsValid()
                && Bindings.GetRowKey(Row, Family, 0) != Reserved && Bindings.GetRowKey(Row, Family, 1) != Reserved)
            {
                MappingContext->MapKey(GetAction(Table[Row].Action, Family), Reserved);
            }
        }
    }
}

const UInputAction* UTNWKInputContextSet::GetAction(ETNWKInputAction Action, ETNWKInputFamily Family) const
{
    return Actions[static_cast<int32>(Action) * TNWKInputFamilyCount + static_cast<int32>(Family)];
}

const UInputMappingContext* UTNWKInputContextSet::GetMappingContext(ETNWKInputContext Context) const
{
    return MappingContexts[static_cast<int32>(Context)];
}
