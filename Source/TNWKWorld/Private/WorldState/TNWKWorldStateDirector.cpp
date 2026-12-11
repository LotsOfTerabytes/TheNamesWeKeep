#include "WorldState/TNWKWorldStateDirector.h"

#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "WorldPartition/DataLayer/DataLayerAsset.h"
#include "WorldPartition/DataLayer/DataLayerManager.h"
#include "WorldState/TNWKSpanLayerCatalogue.h"
#include "WorldState/TNWKWorldLayerTags.h"
#include "WorldState/TNWKWorldStateLog.h"

namespace TNWKWorldStateDirector
{
    template <typename ArrayType>
    FString JoinNames(const ArrayType& Names)
    {
        FString Text;
        for (const FName& Name : Names)
        {
            if (!Text.IsEmpty())
            {
                Text += TEXT(", ");
            }
            Text += Name.ToString();
        }
        return Text.IsEmpty() ? FString(TEXT("none")) : Text;
    }
}

UWorldStateDirector::UWorldStateDirector()
    : CatalogueAsset(FSoftObjectPath(TEXT("/Game/WorldState/DA_SpanLayerCatalogue.DA_SpanLayerCatalogue")))
{
}

bool UWorldStateDirector::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UWorldStateDirector::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    ChangePolicy = MakeShared<FTNWKLoadOnlyChangePolicy>();
    SeasonSource = MakeShared<FTNWKLeafSeasonLayerSource>();
}

void UWorldStateDirector::Deinitialize()
{
    WorldStateApplied.Clear();
    Story = nullptr;
    StoryOwner.Reset();
    bStoryHasOwner = false;
    ChangePolicy.Reset();
    SeasonSource.Reset();
    Catalogue = nullptr;
    LastApplied = FResolvedWorldState();
    bHasApplied = false;
    Super::Deinitialize();
}

void UWorldStateDirector::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);

    if (!Catalogue && !CatalogueAsset.IsNull())
    {
        if (UTNWKSpanLayerCatalogue* Loaded = CatalogueAsset.LoadSynchronous())
        {
            SetCatalogue(Loaded);
        }
        else
        {
            UE_LOG(LogTNWKWorldState, Warning, TEXT("No span-layer catalogue at %s; the World State Director has no layers to resolve."),
                *CatalogueAsset.ToString());
        }
    }

    // TODO(US-WLD-02): resolve before World Partition's first streaming pass and hold the load screen until
    // OnWorldStateApplied; today the first resolve happens here or when the story calls NotifyStoryLoaded.
    if (GetStoryContext())
    {
        Refresh(EWorldStateChangeReason::Load);
    }
}

void UWorldStateDirector::SetCatalogue(UTNWKSpanLayerCatalogue* InCatalogue)
{
    Catalogue = InCatalogue;
    if (Catalogue && !Catalogue->IsBuilt())
    {
        Catalogue->Rebuild();
    }
}

void UWorldStateDirector::SetStoryContext(const ITNWKLayerPredicateContext* InStory, const UObject* InOwner)
{
    Story = InStory;
    StoryOwner = InOwner;
    bStoryHasOwner = InOwner != nullptr;
}

void UWorldStateDirector::SetChangePolicy(TSharedPtr<IWorldChangePolicy> InPolicy)
{
    ChangePolicy = InPolicy ? InPolicy : MakeShared<FTNWKLoadOnlyChangePolicy>();
}

void UWorldStateDirector::SetSeasonSource(TSharedPtr<ITNWKSeasonLayerSource> InSource)
{
    SeasonSource = InSource;
}

const ITNWKLayerPredicateContext* UWorldStateDirector::GetStoryContext() const
{
    if (bStoryHasOwner && !StoryOwner.IsValid())
    {
        return nullptr;
    }
    return Story;
}

bool UWorldStateDirector::HasWorldAuthority() const
{
    const UWorld* CurrentWorld = GetWorld();
    return CurrentWorld != nullptr && CurrentWorld->GetNetMode() != NM_Client;
}

FResolvedWorldState UWorldStateDirector::ResolveAt(FTNWKBeatPosition Position, const ITNWKLayerPredicateContext& StoryView) const
{
    if (!Catalogue)
    {
        FTNWKResolveOptions Options;
        Options.Seasons = SeasonSource.Get();
        return FWorldStateResolver::Resolve(TConstArrayView<FTNWKSpanLayerRow>(), Position, StoryView, Options);
    }
    return FWorldStateResolver::Resolve(*Catalogue, Position, StoryView, SeasonSource.Get());
}

void UWorldStateDirector::SetDebugBeatOverride(TOptional<FTNWKBeatPosition> InPosition)
{
#if UE_BUILD_SHIPPING
    (void)InPosition;
#else
    DebugBeatOverride = InPosition;
#endif
}

void UWorldStateDirector::Refresh(EWorldStateChangeReason Reason)
{
    if (!HasWorldAuthority())
    {
        // Clients never resolve or set layer state; they follow the server's replicated Data Layer state.
        return;
    }

    const ITNWKLayerPredicateContext* StoryContext = GetStoryContext();
    if (!StoryContext || !Catalogue)
    {
        UE_LOG(LogTNWKWorldState, Verbose, TEXT("Refresh (%s) skipped: %s."), LexToString(Reason),
            !StoryContext ? TEXT("no story context yet") : TEXT("no span-layer catalogue"));
        return;
    }

    const FTNWKBeatPosition Position = DebugBeatOverride.IsSet() ? DebugBeatOverride.GetValue() : StoryContext->GetBeatPosition();
    const FResolvedWorldState Target = ResolveAt(Position, *StoryContext);
    if (bHasApplied && Target.HasSameLayers(LastApplied))
    {
        return;
    }

    const FWorldStateChangeSet ChangeSet = FWorldStateChangeSet::Make(bHasApplied ? LastApplied : FResolvedWorldState(), Target, Reason);
    if (!ChangePolicy)
    {
        ChangePolicy = MakeShared<FTNWKLoadOnlyChangePolicy>();
    }
    ChangePolicy->SubmitChangeSet(*this, ChangeSet);
}

bool UWorldStateDirector::ApplyChangeSet(const FWorldStateChangeSet& ChangeSet)
{
    if (!ensureMsgf(HasWorldAuthority(),
        TEXT("UWorldStateDirector::ApplyChangeSet without world authority; only the server sets Data Layer state.")))
    {
        return false;
    }

    ApplyDataLayerRuntimeStates(ChangeSet);

    LastApplied = ChangeSet.Target;
    bHasApplied = true;
    LastReason = ChangeSet.Reason;
    const UWorld* CurrentWorld = GetWorld();
    LastChangeTimeSeconds = CurrentWorld ? CurrentWorld->GetTimeSeconds() : 0.0;

    const TConstArrayView<FName> MissionOrder = Catalogue ? TConstArrayView<FName>(Catalogue->RequiredMissionOrder) : TConstArrayView<FName>();
    UE_LOG(LogTNWKWorldState, Log, TEXT("World state applied at %s (%s): added [%s], removed [%s]."),
        *LastApplied.Position.ToString(MissionOrder), LexToString(ChangeSet.Reason),
        *TNWKWorldStateDirector::JoinNames(ChangeSet.Added), *TNWKWorldStateDirector::JoinNames(ChangeSet.Removed));

    // TODO(US-WLD-02): broadcast only once UWorldPartitionSubsystem reports streaming complete for the changed
    // layers, so the cover lifts on finished content.
    WorldStateApplied.Broadcast(LastApplied);
    return true;
}

// =====================================================================================================================
// DATA LAYER APPLY: the only UDataLayerManager calls in the Director. Rows whose Data Layer assets do not exist yet
// are skipped and logged as "not built". UE-294749: verify layer state in packaged builds, never only in the editor.
// =====================================================================================================================
void UWorldStateDirector::ApplyDataLayerRuntimeStates(const FWorldStateChangeSet& ChangeSet)
{
    UWorld* CurrentWorld = GetWorld();
    UDataLayerManager* Manager = CurrentWorld ? UDataLayerManager::GetDataLayerManager(CurrentWorld) : nullptr;
    if (!Manager)
    {
        UE_LOG(LogTNWKWorldState, Log, TEXT("No Data Layer manager in this world (not a World Partition map); layer states recorded but not applied."));
        return;
    }

    auto SetState = [this, Manager](FName LayerName, EDataLayerRuntimeState State)
    {
        const FTNWKSpanLayerRow* Row = Catalogue ? Catalogue->FindRow(LayerName) : nullptr;
        if (!Row)
        {
            UE_LOG(LogTNWKWorldState, Verbose, TEXT("%s has no catalogue row with a Data Layer (season layers map in US-WLD-05)."),
                *LayerName.ToString());
            return;
        }
        if (Row->Layer.IsNull())
        {
            UE_LOG(LogTNWKWorldState, Verbose, TEXT("%s: not built (no Data Layer asset yet)."), *LayerName.ToString());
            return;
        }
        const UDataLayerAsset* Asset = Row->Layer.LoadSynchronous();
        if (!Asset)
        {
            UE_LOG(LogTNWKWorldState, Warning, TEXT("%s: Data Layer asset %s did not load."), *LayerName.ToString(), *Row->Layer.ToString());
            return;
        }
        if (!Manager->SetDataLayerRuntimeState(Asset, State))
        {
            UE_LOG(LogTNWKWorldState, Warning, TEXT("%s: SetDataLayerRuntimeState refused the change."), *LayerName.ToString());
        }
    };

    // Unload first so memory falls before it rises; then activate. US-WLD-03's Prefetch will use Loaded instead.
    for (const FName& LayerName : ChangeSet.Removed)
    {
        SetState(LayerName, EDataLayerRuntimeState::Unloaded);
    }
    for (const FName& LayerName : ChangeSet.Added)
    {
        SetState(LayerName, EDataLayerRuntimeState::Activated);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Development debug commands
// ---------------------------------------------------------------------------------------------------------------------
#if !UE_BUILD_SHIPPING
namespace TNWKWorldStateDirector
{
    void BeatCommand(const TArray<FString>& Args, UWorld* InWorld)
    {
        UWorldStateDirector* Director = InWorld ? InWorld->GetSubsystem<UWorldStateDirector>() : nullptr;
        if (!Director)
        {
            UE_LOG(LogTNWKWorldState, Warning, TEXT("tnwk.World.Beat: no World State Director in this world."));
            return;
        }
        if (Args.IsEmpty() || Args[0].Equals(TEXT("story"), ESearchCase::IgnoreCase))
        {
            Director->SetDebugBeatOverride(TOptional<FTNWKBeatPosition>());
            Director->Refresh(EWorldStateChangeReason::Debug);
            UE_LOG(LogTNWKWorldState, Display, TEXT("tnwk.World.Beat: following the story's beat again."));
            return;
        }
        const UTNWKSpanLayerCatalogue* Catalogue = Director->GetCatalogue();
        FTNWKBeatPosition Position;
        if (!Catalogue || !FTNWKBeatPosition::TryParse(Args[0], Catalogue->RequiredMissionOrder, Position))
        {
            UE_LOG(LogTNWKWorldState, Warning, TEXT("tnwk.World.Beat: '%s' is not a required mission, M+ or END."), *Args[0]);
            return;
        }
        // TODO(US-WLD-02): put the apply behind a debug fade; the M1 policy applies Debug changes at once.
        Director->SetDebugBeatOverride(Position);
        Director->Refresh(EWorldStateChangeReason::Debug);
    }

    void LayersCommand(const TArray<FString>& Args, UWorld* InWorld)
    {
        const UWorldStateDirector* Director = InWorld ? InWorld->GetSubsystem<UWorldStateDirector>() : nullptr;
        if (!Director)
        {
            UE_LOG(LogTNWKWorldState, Warning, TEXT("tnwk.World.Layers: no World State Director in this world."));
            return;
        }
        const UTNWKSpanLayerCatalogue* Catalogue = Director->GetCatalogue();
        const TConstArrayView<FName> MissionOrder = Catalogue ? TConstArrayView<FName>(Catalogue->RequiredMissionOrder) : TConstArrayView<FName>();
        const FResolvedWorldState& State = Director->GetLastAppliedState();
        UE_LOG(LogTNWKWorldState, Display, TEXT("World state at %s; last change %s at %.1f s."),
            *State.Position.ToString(MissionOrder), LexToString(Director->GetLastChangeReason()), Director->GetLastChangeTimeSeconds());
        for (const FName& LayerName : State.SpanLayers)
        {
            const FTNWKSpanLayerRow* Row = Catalogue ? Catalogue->FindRow(LayerName) : nullptr;
            UE_LOG(LogTNWKWorldState, Display, TEXT("  %-16s %s%s"),
                Row ? *TNWKWorldTags::LayerGroupShortName(Row->Group) : TEXT("?"),
                *LayerName.ToString(),
                Row && Row->Layer.IsNull() ? TEXT(" (not built)") : TEXT(""));
        }
        for (const FName& LayerName : State.SeasonLayers)
        {
            UE_LOG(LogTNWKWorldState, Display, TEXT("  %-16s %s"), TEXT("Season"), *LayerName.ToString());
        }
    }

    FAutoConsoleCommandWithWorldAndArgs GBeatCommand(
        TEXT("tnwk.World.Beat"),
        TEXT("Moves the world-state beat for testing: tnwk.World.Beat C4_04, tnwk.World.Beat C1_04+, tnwk.World.Beat END; no argument or 'story' follows the story again."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&BeatCommand));

    FAutoConsoleCommandWithWorldAndArgs GLayersCommand(
        TEXT("tnwk.World.Layers"),
        TEXT("Logs the active span and season layers by group, with the reason and time of the last change."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&LayersCommand));
}
#endif
