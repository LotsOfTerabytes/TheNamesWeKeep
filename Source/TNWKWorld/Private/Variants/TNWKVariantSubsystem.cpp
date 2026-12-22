#include "Variants/TNWKVariantSubsystem.h"

#include "ChangePolicy/TNWKNeverInViewMonitor.h"
#include "ChangePolicy/TNWKWorldChangeSubsystem.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Variants/TNWKStateVariantComponent.h"
#include "WorldState/TNWKWorldStateLog.h"

UTNWKVariantSubsystem* UTNWKVariantSubsystem::Get(const UWorld* World)
{
    return World ? World->GetSubsystem<UTNWKVariantSubsystem>() : nullptr;
}

bool UTNWKVariantSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTNWKVariantSubsystem::Deinitialize()
{
    Components.Reset();
    Held.Reset();
    Super::Deinitialize();
}

FName UTNWKVariantSubsystem::GetChangeId(const UTNWKStateVariantComponent& Component)
{
    // Two actors may stand for one object, a table in each of two layers for one.
    return FName(*FString::Printf(TEXT("Variant.%s.%u"), *Component.ObjectId.ToString(), Component.GetUniqueID()));
}

void UTNWKVariantSubsystem::Register(UTNWKStateVariantComponent* Component)
{
    if (Component && !Components.Contains(Component))
    {
        Components.Add(Component);
        Refresh(*Component, true);
    }
}

void UTNWKVariantSubsystem::Unregister(UTNWKStateVariantComponent* Component)
{
    if (Component && Components.Remove(Component) > 0)
    {
        if (UTNWKWorldChangeSubsystem* Changes = UTNWKWorldChangeSubsystem::Get(GetWorld()))
        {
            Changes->Cancel(GetChangeId(*Component));
        }
    }
}

void UTNWKVariantSubsystem::RefreshAll(bool bNow)
{
    for (const TObjectPtr<UTNWKStateVariantComponent>& Component : Components)
    {
        if (Component)
        {
            Refresh(*Component, bNow);
        }
    }
}

void UTNWKVariantSubsystem::RefreshForScene(FName ObjectId)
{
    for (const TObjectPtr<UTNWKStateVariantComponent>& Component : Components)
    {
        if (Component && Component->ObjectId == ObjectId)
        {
            Refresh(*Component, false);
        }
    }
}

void UTNWKVariantSubsystem::HoldVariant(FName ObjectId)
{
    Held.Add(ObjectId);
    if (UTNWKWorldChangeSubsystem* Changes = UTNWKWorldChangeSubsystem::Get(GetWorld()))
    {
        for (const TObjectPtr<UTNWKStateVariantComponent>& Component : Components)
        {
            if (Component && Component->ObjectId == ObjectId)
            {
                Changes->Cancel(GetChangeId(*Component));
            }
        }
    }
}

void UTNWKVariantSubsystem::ReleaseVariant(FName ObjectId)
{
    if (Held.Remove(ObjectId) > 0)
    {
        RefreshForScene(ObjectId);
    }
}

void UTNWKVariantSubsystem::Refresh(UTNWKStateVariantComponent& Component, bool bNow)
{
    UTNWKWorldChangeSubsystem* Changes = UTNWKWorldChangeSubsystem::Get(GetWorld());
    // An object that has never shown a variant still needs its first one, held or not.
    if (!Changes || !Changes->IsWired() || (Held.Contains(Component.ObjectId) && !Component.GetShownVariant().IsNone()))
    {
        return;
    }
    FName Wanted;
    if (!Changes->ResolveVariant(Component.ObjectId, Wanted))
    {
        UE_LOG(LogTNWKWorldState, Warning, TEXT("'%s' on %s isn't an object in objects.json."), *Component.ObjectId.ToString(), *GetNameSafe(Component.GetOwner()));
        return;
    }
    const FName ChangeId = GetChangeId(Component);
    if (Wanted == Component.GetShownVariant())
    {
        Changes->Cancel(ChangeId);
        return;
    }
    if (bNow)
    {
        Changes->Cancel(ChangeId);
        Component.ShowVariant(Wanted);
        return;
    }

    FTNWKWorldChange Change;
    Change.Id = ChangeId;
    Change.Trigger = ETNWKChangeTrigger::OutOfSight;
    Change.Bounds = Component.GetVariantBounds();
    Change.Apply = [WeakComponent = TWeakObjectPtr<UTNWKStateVariantComponent>(&Component), Wanted]()
    {
        UTNWKStateVariantComponent* Target = WeakComponent.Get();
        if (!Target)
        {
            return;
        }
        if (UTNWKNeverInViewMonitor* Monitor = UTNWKNeverInViewMonitor::Get(Target->GetWorld()))
        {
            Monitor->ReportChange(Target->ObjectId, Target->GetVariantBounds(), TEXT("Variant"));
        }
        Target->ShowVariant(Wanted);
    };
    Changes->Submit(MoveTemp(Change));
}

FName UTNWKVariantSubsystem::GetShownVariant(FName ObjectId) const
{
    for (const TObjectPtr<UTNWKStateVariantComponent>& Component : Components)
    {
        if (Component && Component->ObjectId == ObjectId)
        {
            return Component->GetShownVariant();
        }
    }
    return NAME_None;
}

void UTNWKVariantSubsystem::GetDebugLines(TArray<FString>& OutLines) const
{
    const UTNWKWorldChangeSubsystem* Changes = UTNWKWorldChangeSubsystem::Get(GetWorld());
    for (const TObjectPtr<UTNWKStateVariantComponent>& Component : Components)
    {
        if (!Component)
        {
            continue;
        }
        FName Wanted;
        const bool bKnown = Changes && Changes->ResolveVariant(Component->ObjectId, Wanted);
        OutLines.Add(FString::Printf(TEXT("%s: shows %s, story wants %s%s%s"), *Component->ObjectId.ToString(),
            *Component->GetShownVariant().ToString(), bKnown ? *Wanted.ToString() : TEXT("(unknown)"),
            Held.Contains(Component->ObjectId) ? TEXT(", held") : TEXT(""),
            Changes && Changes->IsPending(GetChangeId(*Component)) ? TEXT(", waiting to be unseen") : TEXT("")));
    }
}

#if !UE_BUILD_SHIPPING
namespace TNWKVariants
{
    void VariantsCommand(const TArray<FString>& Args, UWorld* InWorld)
    {
        if (const UTNWKVariantSubsystem* Variants = UTNWKVariantSubsystem::Get(InWorld))
        {
            TArray<FString> Lines;
            Variants->GetDebugLines(Lines);
            UE_LOG(LogTNWKWorldState, Display, TEXT("%d state variants placed."), Lines.Num());
            for (const FString& Line : Lines)
            {
                UE_LOG(LogTNWKWorldState, Display, TEXT("  %s"), *Line);
            }
        }
    }

    FAutoConsoleCommandWithWorldAndArgs GVariantsCommand(
        TEXT("tnwk.World.Variants"),
        TEXT("Lists every placed state variant: what it shows, what the story wants, and whether it is held or waiting."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&VariantsCommand));
}
#endif
