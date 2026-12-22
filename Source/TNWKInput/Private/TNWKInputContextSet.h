#pragma once

#include "TNWKInputTypes.h"
#include "UObject/Object.h"
#include "TNWKInputContextSet.generated.h"

class FTNWKInputBindingSet;
class UInputAction;
class UInputMappingContext;

/**
 * Builds the Enhanced Input actions and mapping contexts from the registry and the player's bindings, with no
 * assets. Each action has one UInputAction per device family, so a value always says which device made it.
 * Values stay raw: dead zones, sensitivity and toggles are applied by UTNWKInputSubsystem.
 */
UCLASS(Transient)
class UTNWKInputContextSet : public UObject
{
    GENERATED_BODY()

public:
    /** Safe to call again after a rebind: the same objects are refilled, so they can stay applied to a player. */
    void Build(const FTNWKInputBindingSet& Bindings, bool bSwapSticks);

    const UInputAction* GetAction(ETNWKInputAction Action, ETNWKInputFamily Family) const;
    const UInputMappingContext* GetMappingContext(ETNWKInputContext Context) const;

private:
    void CreateObjects();

    /** Action index x family count + family index. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UInputAction>> Actions;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UInputMappingContext>> MappingContexts;
};
