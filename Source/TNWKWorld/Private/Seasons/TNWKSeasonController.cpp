#include "Seasons/TNWKSeasonController.h"

#include "Atmosphere/TNWKAtmosphereDirector.h"
#include "Atmosphere/TNWKAtmosphereSettings.h"
#include "Atmosphere/TNWKAtmosphereState.h"
#include "Atmosphere/TNWKSeasonProfile.h"
#include "ChangePolicy/TNWKWorldChangeSubsystem.h"
#include "ChangePolicy/TNWKWorldDataLayers.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"
#include "WorldState/TNWKWorldStateDirector.h"
#include "WorldState/TNWKWorldStateLog.h"

namespace TNWKSeasons
{
    const FName ChangeId(TEXT("Season"));

    static_assert(static_cast<int32>(ETNWKWorldSeason::Count) == TNWKSeasonProfileCount
        && static_cast<int32>(ETNWKWorldSeason::LateSummer1910) == static_cast<int32>(ETNWKSeasonProfileId::LateSummer1910)
        && static_cast<int32>(ETNWKWorldSeason::Winter) == static_cast<int32>(ETNWKSeasonProfileId::Winter),
        "ETNWKWorldSeason and the Atmosphere Director's profile ids must stay in the same order.");

    /** The `SP_*` asset's values, or rendering's code defaults while there is no asset. */
    FTNWKSeasonValues LoadValues(ETNWKWorldSeason Season)
    {
        const ETNWKSeasonProfileId Id = static_cast<ETNWKSeasonProfileId>(Season);
        if (const TSoftObjectPtr<UTNWKSeasonProfile>* Soft = GetDefault<UTNWKAtmosphereSettings>()->SeasonProfiles.Find(Id))
        {
            const FString Package = Soft->ToSoftObjectPath().GetLongPackageName();
            if (!Package.IsEmpty() && FPackageName::DoesPackageExist(Package))
            {
                if (const UTNWKSeasonProfile* Asset = Soft->LoadSynchronous())
                {
                    return Asset->Values;
                }
            }
        }
        return FTNWKSeasonValues::MakeDefault(Id);
    }

    /** What the World State Director resolves for the season: the one on screen, so its layers never run ahead of a cover. */
    class FPublishedLayerSource final : public ITNWKSeasonLayerSource
    {
    public:
        explicit FPublishedLayerSource(const UTNWKSeasonController* InController)
            : Controller(InController)
        {
        }

        virtual void GetSeasonLayers(const ITNWKLayerPredicateContext& Story, TArray<FName, TInlineAllocator<4>>& OutLayers) const override
        {
            if (const UTNWKSeasonController* Seasons = Controller.Get())
            {
                FTNWKSeasonSchedule::GetSeasonLayers(Seasons->GetSeason(), OutLayers);
            }
        }

    private:
        TWeakObjectPtr<const UTNWKSeasonController> Controller;
    };
}

UTNWKSeasonController* UTNWKSeasonController::Get(const UWorld* World)
{
    return World ? World->GetSubsystem<UTNWKSeasonController>() : nullptr;
}

bool UTNWKSeasonController::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTNWKSeasonController::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    const FTNWKStoryCalendar& Calendar = FTNWKStoryCalendar::Get();
    StoryDate = Calendar.GetStartDate();
    Target = FTNWKSeasonSchedule::Resolve(Calendar, StoryDate, NAME_None);
    Published = Target;
}

TSharedRef<ITNWKSeasonLayerSource> UTNWKSeasonController::MakeLayerSource()
{
    return MakeShared<TNWKSeasons::FPublishedLayerSource>(this);
}

void UTNWKSeasonController::SetStory(const FDateTime& Date, FName RunningMission, bool bAtLoad)
{
    StoryDate = Date;
    Target = FTNWKSeasonSchedule::Resolve(FTNWKStoryCalendar::Get(), Date, RunningMission);

    UTNWKWorldChangeSubsystem* Changes = GetWorld()->GetSubsystem<UTNWKWorldChangeSubsystem>();
    if (bAtLoad || !bHasPublished)
    {
        if (Changes)
        {
            Changes->Cancel(TNWKSeasons::ChangeId);
        }
        Publish(true);
        return;
    }
    if (Target.LooksLike(Published))
    {
        if (Changes)
        {
            Changes->Cancel(TNWKSeasons::ChangeId);
        }
        return;
    }
    if (!Changes)
    {
        return;
    }

    UE_LOG(LogTNWKWorldState, Log, TEXT("The season turns from %s to %s at the next cover."), LexToString(Published.Season), LexToString(Target.Season));
    FTNWKWorldChange Change;
    Change.Id = TNWKSeasons::ChangeId;
    Change.Trigger = ETNWKChangeTrigger::NextCover;
    Change.bSeasonChange = true;
    Change.Apply = [WeakThis = TWeakObjectPtr<UTNWKSeasonController>(this)]()
    {
        if (UTNWKSeasonController* Self = WeakThis.Get())
        {
            Self->Publish(false);
        }
    };
    Changes->Submit(MoveTemp(Change));
}

void UTNWKSeasonController::Publish(bool bAtLoad)
{
    Published = Target;
    bHasPublished = true;
    PushProfile();
    ApplySeasonLayers();
    if (!bAtLoad)
    {
        // Keeps the Director's record of season layers in step; at load its caller refreshes it next.
        if (UWorldStateDirector* Director = GetWorld()->GetSubsystem<UWorldStateDirector>())
        {
            Director->NotifyDateChanged();
        }
    }
    UE_LOG(LogTNWKWorldState, Log, TEXT("Season: %s on %s (foliage %.2f, aspen gold %.2f)."), LexToString(Published.Season),
        *StoryDate.ToString(TEXT("%Y-%m-%d")), Published.FoliageSeason, Published.AspenGold);
    OnSeasonChanged.Broadcast(Published);
}

void UTNWKSeasonController::PushProfile()
{
    UTNWKAtmosphereDirector* Atmosphere = GetWorld()->GetSubsystem<UTNWKAtmosphereDirector>();
    if (!Atmosphere)
    {
        return;
    }
    UTNWKSeasonProfile* Sent = NewObject<UTNWKSeasonProfile>(this, NAME_None, RF_Transient);
    Sent->Season = static_cast<ETNWKSeasonProfileId>(Published.Season);
    Sent->Values = TNWKSeasons::LoadValues(Published.Season);
    FTNWKSeasonValues& Values = Sent->Values;
    if (Published.Lean > 0.0f)
    {
        const FTNWKSeasonValues Other = TNWKSeasons::LoadValues(Published.LeansTo);
        Values.AerosolHaze = FMath::Lerp(Values.AerosolHaze, Other.AerosolHaze, Published.Lean);
        Values.FoliageHue = TNWKOKLab::Lerp(Values.FoliageHue, Other.FoliageHue, Published.Lean);
        Values.GrassColour = TNWKOKLab::Lerp(Values.GrassColour, Other.GrassColour, Published.Lean);
        Values.GroundAlbedo = TNWKOKLab::Lerp(Values.GroundAlbedo, Other.GroundAlbedo, Published.Lean);
        Values.SnowLineMeters = FMath::Lerp(Values.SnowLineMeters, Other.SnowLineMeters, Published.Lean);
    }
    Values.AerosolHaze *= Published.HazeScale;
    Values.FoliageSeason = Published.FoliageSeason;
    Values.AspenGold = Published.AspenGold;
    Profile = Sent;
    Atmosphere->SetSeasonProfile(Sent);
}

void UTNWKSeasonController::ApplySeasonLayers()
{
    static const FName AllLayers[] = { FName(TEXT("S_Bare")), FName(TEXT("S_Leaf")), FName(TEXT("S_Snowpack")) };
    TArray<FName, TInlineAllocator<4>> Wanted;
    FTNWKSeasonSchedule::GetSeasonLayers(Published, Wanted);
    const UWorld& World = *GetWorld();
    if (World.GetNetMode() == NM_Client)
    {
        return;
    }
    // Out first, so memory falls before it rises. Maps without baked foliage have no such layers, which is fine.
    for (const FName& LayerName : AllLayers)
    {
        if (!Wanted.Contains(LayerName))
        {
            TNWKWorldDataLayers::SetState(World, LayerName, EDataLayerRuntimeState::Unloaded);
        }
    }
    for (const FName& LayerName : Wanted)
    {
        TNWKWorldDataLayers::SetState(World, LayerName, EDataLayerRuntimeState::Activated);
    }
}

#if !UE_BUILD_SHIPPING
namespace TNWKSeasons
{
    /** Applies at once, without waiting for a cover: a debug command. */
    void SeasonCommand(const TArray<FString>& Args, UWorld* InWorld)
    {
        UTNWKSeasonController* Seasons = UTNWKSeasonController::Get(InWorld);
        if (!Seasons)
        {
            return;
        }
        FDateTime Date;
        if (!Args.IsEmpty() && FTNWKStoryCalendar::ParseDate(Args[0], Date))
        {
            Seasons->SetStory(Date, Args.Num() > 1 ? FName(*Args[1]) : NAME_None, true);
        }
        UE_LOG(LogTNWKWorldState, Display, TEXT("Season %s on %s%s. Usage: tnwk.World.Season YYYY-MM-DD [mission]."),
            LexToString(Seasons->GetSeason().Season), *Seasons->GetStoryDate().ToString(TEXT("%Y-%m-%d")),
            Seasons->IsChangePending() ? TEXT(", another waits for a cover") : TEXT(""));
    }

    FAutoConsoleCommandWithWorldAndArgs GSeasonCommand(
        TEXT("tnwk.World.Season"),
        TEXT("Shows the season, or sets it at once from a story date: tnwk.World.Season 1903-11-02 [C5_02]."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SeasonCommand));
}
#endif
