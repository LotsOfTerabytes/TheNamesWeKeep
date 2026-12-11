// The Names We Keep: unofficial fan concept. Original work.

#include "Interaction/TNWKInteractableSubsystem.h"
#include "Interaction/TNWKInteractionSettings.h"
#include "Interaction/TNWKVerbTable.h"
#include "TNWKInteractionLog.h"

void UTNWKInteractableSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    VerbTable = UTNWKInteractionSettings::LoadVerbTable();
    if (!VerbTable)
    {
        UE_LOG(LogTNWKInteraction, Log, TEXT("No verb table is set in TNWK Interaction settings; prompts fall back to verb ids."));
    }
    // Capacity headroom: 400 interactables in a loaded area (2x Mercy's ~200).
    Registered.Reserve(400);
}

void UTNWKInteractableSubsystem::Deinitialize()
{
    Registered.Reset();
    InteractionEvent.Clear();
    OnAnyInteractionEvent.Clear();
    VerbTable = nullptr;
    Super::Deinitialize();
}

bool UTNWKInteractableSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTNWKInteractableSubsystem::RegisterInteractable(UTNWKInteractableComponent* Component)
{
    if (Component)
    {
        Registered.AddUnique(Component);
    }
}

void UTNWKInteractableSubsystem::UnregisterInteractable(UTNWKInteractableComponent* Component)
{
    Registered.RemoveAllSwap([Component](const TWeakObjectPtr<UTNWKInteractableComponent>& Entry)
    {
        return !Entry.IsValid() || Entry.Get() == Component;
    });
}

void UTNWKInteractableSubsystem::FindNearby(const FVector& WorldLocation, float RadiusCm,
    TArray<UTNWKInteractableComponent*>& OutComponents, int32 MaxResults) const
{
    SCOPE_CYCLE_COUNTER(STAT_TNWKInteractableQueries);
    OutComponents.Reset();
    if (RadiusCm <= 0.0f)
    {
        RadiusCm = GetDefault<UTNWKInteractionSettings>()->DefaultFindRadiusCm;
    }
    const double RadiusSquared = FMath::Square(static_cast<double>(RadiusCm));

    // Linear scan: 400 entries is well inside the 0.17 ms budget. A grid replaces it if
    // profiling on the reference laptop says otherwise.
    TArray<TPair<double, UTNWKInteractableComponent*>, TInlineAllocator<32>> Hits;
    for (const TWeakObjectPtr<UTNWKInteractableComponent>& Entry : Registered)
    {
        UTNWKInteractableComponent* Component = Entry.Get();
        if (!Component || !Component->GetDefinition())
        {
            continue;
        }
        const double DistanceSquared = FVector::DistSquared(Component->GetComponentLocation(), WorldLocation);
        if (DistanceSquared <= RadiusSquared)
        {
            Hits.Emplace(DistanceSquared, Component);
        }
    }
    Hits.Sort([](const TPair<double, UTNWKInteractableComponent*>& A, const TPair<double, UTNWKInteractableComponent*>& B)
    {
        return A.Key < B.Key;
    });
    const int32 Count = MaxResults > 0 ? FMath::Min(MaxResults, Hits.Num()) : Hits.Num();
    OutComponents.Reserve(Count);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        OutComponents.Add(Hits[Index].Value);
    }
}

void UTNWKInteractableSubsystem::GetAvailableVerbs(UTNWKInteractableComponent* Component,
    const FTNWKInteractorContext& Interactor, TArray<FTNWKAvailableVerb>& OutVerbs) const
{
    OutVerbs.Reset();
    if (Component)
    {
        Component->GetAvailableVerbs(Interactor, OutVerbs);
    }
}

bool UTNWKInteractableSubsystem::ClaimSlot(UTNWKInteractableComponent* Component, const FTNWKInteractorContext& Interactor, FName SlotId)
{
    return Component && Component->ClaimSlot(Interactor, SlotId);
}

bool UTNWKInteractableSubsystem::ReleaseSlot(UTNWKInteractableComponent* Component, UObject* Interactor, FName SlotId)
{
    return Component && Component->ReleaseSlot(Interactor, SlotId);
}

void UTNWKInteractableSubsystem::BroadcastEvent(const FTNWKInteractionEvent& Event)
{
    InteractionEvent.Broadcast(Event);
    OnAnyInteractionEvent.Broadcast(Event);
}
