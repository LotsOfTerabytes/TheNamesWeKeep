#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TNWKVariantSubsystem.generated.h"

class UTNWKStateVariantComponent;

/**
 * Keeps every state variant on the variant the story resolves (US-WLD-04, D-WS-02). UTNWKWorldChangeSubsystem calls
 * RefreshAll on story events and zone arrivals; a swap then waits until nobody can see the object. Nothing ticks.
 */
UCLASS()
class TNWKWORLD_API UTNWKVariantSubsystem final : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    static UTNWKVariantSubsystem* Get(const UWorld* World);

    virtual void Deinitialize() override;

    /** A component arriving with its cell, or spawned by a set: it shows the right variant from its first frame. */
    void Register(UTNWKStateVariantComponent* Component);
    void Unregister(UTNWKStateVariantComponent* Component);

    /** Resolves everything again. bNow applies at once: a load screen is up. */
    void RefreshAll(bool bNow);

    /** For objects that show the story as of their scene (`scene` in objects.json), as that scene starts. */
    void RefreshForScene(FName ObjectId);

    /** A mission's interactable has the object in hand: it keeps its variant until released. */
    void HoldVariant(FName ObjectId);
    /** Gives it back. If the story now wants another variant, the swap waits until it can't be seen. */
    void ReleaseVariant(FName ObjectId);
    bool IsHeld(FName ObjectId) const { return Held.Contains(ObjectId); }

    /** What the player sees; None if no such object is placed. */
    FName GetShownVariant(FName ObjectId) const;

    int32 GetComponentCount() const { return Components.Num(); }

    /** One line per placed object: id, shown, wanted, held or waiting. */
    void GetDebugLines(TArray<FString>& OutLines) const;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    void Refresh(UTNWKStateVariantComponent& Component, bool bNow);
    static FName GetChangeId(const UTNWKStateVariantComponent& Component);

    UPROPERTY(Transient)
    TArray<TObjectPtr<UTNWKStateVariantComponent>> Components;

    TSet<FName> Held;
};
