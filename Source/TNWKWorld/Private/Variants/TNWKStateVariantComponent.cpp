#include "Variants/TNWKStateVariantComponent.h"

#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/PackageName.h"
#include "Variants/TNWKVariantSubsystem.h"
#include "WorldState/TNWKWorldStateLog.h"

UTNWKStateVariantComponent::UTNWKStateVariantComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UTNWKStateVariantComponent::BeginPlay()
{
    Super::BeginPlay();
    if (UTNWKVariantSubsystem* Registry = UTNWKVariantSubsystem::Get(GetWorld()))
    {
        Registry->Register(this);
    }
}

void UTNWKStateVariantComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UTNWKVariantSubsystem* Registry = UTNWKVariantSubsystem::Get(GetWorld()))
    {
        Registry->Unregister(this);
    }
    Super::EndPlay(EndPlayReason);
}

void UTNWKStateVariantComponent::AddVariant(FName VariantId, TConstArrayView<USceneComponent*> Components)
{
    FTNWKStateVariantAction& Action = Variants.AddDefaulted_GetRef();
    Action.VariantId = VariantId;
    for (USceneComponent* Component : Components)
    {
        if (Component)
        {
            Action.Components.Add(Component);
        }
    }
}

FBox UTNWKStateVariantComponent::GetVariantBounds() const
{
    const AActor* Owner = GetOwner();
    const FBox Bounds = Owner ? Owner->GetComponentsBoundingBox(true) : FBox(ForceInit);
    // A little room for a variant that stands proud of the one it replaces.
    return Bounds.IsValid ? Bounds.ExpandBy(30.0) : Bounds;
}

USceneComponent* UTNWKStateVariantComponent::FindOwned(FName ComponentName) const
{
    const AActor* Owner = GetOwner();
    if (!Owner || ComponentName.IsNone())
    {
        return Owner ? Owner->GetRootComponent() : nullptr;
    }
    for (UActorComponent* Component : Owner->GetComponents())
    {
        USceneComponent* Scene = Cast<USceneComponent>(Component);
        if (Scene && Scene->GetFName() == ComponentName)
        {
            return Scene;
        }
    }
    return nullptr;
}

void UTNWKStateVariantComponent::GatherShown(const FTNWKStateVariantAction& Action, TArray<USceneComponent*, TInlineAllocator<8>>& OutComponents) const
{
    for (const TObjectPtr<USceneComponent>& Component : Action.Components)
    {
        if (Component)
        {
            OutComponents.AddUnique(Component.Get());
        }
    }
    for (const FName& ComponentName : Action.ShowComponents)
    {
        if (USceneComponent* Component = ComponentName.IsNone() ? nullptr : FindOwned(ComponentName))
        {
            OutComponents.AddUnique(Component);
        }
    }
}

void UTNWKStateVariantComponent::SetShown(USceneComponent& Component, bool bShown)
{
    TArray<USceneComponent*> Parts;
    Component.GetChildrenComponents(true, Parts);
    Parts.Add(&Component);
    for (USceneComponent* Part : Parts)
    {
        if (!Part)
        {
            continue;
        }
        Part->SetVisibility(bShown);
        UPrimitiveComponent* Solid = Cast<UPrimitiveComponent>(Part);
        if (!Solid)
        {
            continue;
        }
        TEnumAsByte<ECollisionEnabled::Type> Before = ECollisionEnabled::NoCollision;
        if (bShown)
        {
            if (HiddenCollision.RemoveAndCopyValue(Solid, Before))
            {
                Solid->SetCollisionEnabled(Before);
            }
        }
        else if (!HiddenCollision.Contains(Solid))
        {
            HiddenCollision.Add(Solid, Solid->GetCollisionEnabled());
            Solid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        }
    }
}

bool UTNWKStateVariantComponent::ShowVariant(FName VariantId)
{
    const FTNWKStateVariantAction* Wanted = Variants.FindByPredicate(
        [VariantId](const FTNWKStateVariantAction& Action) { return Action.VariantId == VariantId; });
    if (!Wanted)
    {
        UE_LOG(LogTNWKWorldState, Warning, TEXT("%s has no action for variant '%s'; it keeps showing '%s'."),
            *ObjectId.ToString(), *VariantId.ToString(), *ShownVariant.ToString());
        return false;
    }

    TArray<USceneComponent*, TInlineAllocator<8>> Shown;
    GatherShown(*Wanted, Shown);
    TArray<USceneComponent*, TInlineAllocator<8>> Every;
    for (const FTNWKStateVariantAction& Action : Variants)
    {
        GatherShown(Action, Every);
    }
    for (USceneComponent* Component : Every)
    {
        if (!Shown.Contains(Component))
        {
            SetShown(*Component, false);
        }
    }
    for (USceneComponent* Component : Shown)
    {
        SetShown(*Component, true);
    }

    USceneComponent* Target = FindOwned(TargetComponent);
    // Hiding and showing again only concerns objects that use bHideTarget: component lists look after themselves.
    const bool bHides = Variants.ContainsByPredicate([](const FTNWKStateVariantAction& Action) { return Action.bHideTarget; });
    if (Target && bHides && !Every.Contains(Target))
    {
        SetShown(*Target, !Wanted->bHideTarget);
    }
    UStaticMeshComponent* MeshTarget = Cast<UStaticMeshComponent>(Target);
    if (MeshTarget && !Wanted->Mesh.IsNull())
    {
        if (FPackageName::DoesPackageExist(Wanted->Mesh.ToSoftObjectPath().GetLongPackageName()))
        {
            MeshTarget->SetStaticMesh(Wanted->Mesh.LoadSynchronous());
        }
        else
        {
            UE_LOG(LogTNWKWorldState, Log, TEXT("%s: the mesh for '%s' isn't built yet."), *ObjectId.ToString(), *VariantId.ToString());
        }
    }
    if (MeshTarget && !Wanted->ScalarParameter.IsNone())
    {
        MeshTarget->SetScalarParameterValueOnMaterials(Wanted->ScalarParameter, Wanted->ScalarValue);
    }
    if (Target && Wanted->bMoveTarget)
    {
        Target->SetRelativeTransform(Wanted->Transform);
    }
    ShownVariant = VariantId;
    return true;
}
