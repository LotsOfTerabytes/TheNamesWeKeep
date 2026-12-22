#include "FreeRoam/TNWKFreeRoamKit.h"

#include "FreeRoam/TNWKFreeRoamDirector.h"
#include "GameFramework/Actor.h"
#include "UObject/Package.h"

#define LOCTEXT_NAMESPACE "TNWKFreeRoamKit"

namespace TNWKFreeRoamKit
{
    UTNWKFreeRoamActivity* Make(UObject* Outer, FName Id, ETNWKRoamActivityKind Kind, const FText& Verb, const FVector& At)
    {
        UTNWKFreeRoamActivity* Activity = NewObject<UTNWKFreeRoamActivity>(Outer ? Outer : static_cast<UObject*>(GetTransientPackage()));
        Activity->ActivityId = Id;
        Activity->Kind = Kind;
        Activity->Verb = Verb;
        Activity->Location = At;
        return Activity;
    }

    UTNWKFreeRoamActivity* WaterHorse(UObject* Outer, const FVector& Trough)
    {
        UTNWKFreeRoamActivity* Activity = Make(Outer, TEXT("water_horse"), ETNWKRoamActivityKind::Moment, LOCTEXT("WaterHorse", "Let the horse drink"), Trough);
        Activity->Range = 330.0f;
        Activity->MomentSeconds = 5.0f;
        Activity->CooldownSeconds = 20.0f;
        Activity->bNeedsHorse = true;
        Activity->bFromTheSaddle = true;
        Activity->SoundCue = TEXT("water");
        return Activity;
    }

    UTNWKFreeRoamActivity* SettleHorse(UObject* Outer, AActor* Horse)
    {
        UTNWKFreeRoamActivity* Activity = Make(Outer, TEXT("settle_horse"), ETNWKRoamActivityKind::Moment, LOCTEXT("SettleHorse", "Settle the horse"), FVector::ZeroVector);
        const TWeakObjectPtr<AActor> Weak(Horse);
        // Off the map while there is no horse: it can never be in range.
        Activity->Follow = [Weak]() { return Weak.IsValid() ? Weak->GetActorLocation() : FVector(0.0, 0.0, -1.0e7); };
        Activity->Range = 190.0f;
        Activity->MomentSeconds = 2.5f;
        Activity->CooldownSeconds = 12.0f;
        Activity->SoundCue = TEXT("horse");
        return Activity;
    }

    UTNWKFreeRoamActivity* WashFace(UObject* Outer, const FVector& Trough)
    {
        UTNWKFreeRoamActivity* Activity = Make(Outer, TEXT("wash_face"), ETNWKRoamActivityKind::Moment, LOCTEXT("WashFace", "Wash your face"), Trough);
        Activity->Range = 170.0f;
        Activity->MomentSeconds = 2.5f;
        Activity->CooldownSeconds = 30.0f;
        Activity->SoundCue = TEXT("water");
        return Activity;
    }

    UTNWKFreeRoamActivity* FillBucket(UObject* Outer, const FVector& WaterTower)
    {
        UTNWKFreeRoamActivity* Activity = Make(Outer, TEXT("fill_bucket"), ETNWKRoamActivityKind::PickUp, LOCTEXT("FillBucket", "Fill a bucket"), WaterTower);
        Activity->Range = 260.0f;
        Activity->HoldSeconds = 1.2f;
        Activity->CarryId = TEXT("water");
        Activity->SoundCue = TEXT("water");
        return Activity;
    }

    UTNWKFreeRoamActivity* FillTrough(UObject* Outer, const FVector& Trough)
    {
        UTNWKFreeRoamActivity* Activity = Make(Outer, TEXT("fill_trough"), ETNWKRoamActivityKind::SetDown, LOCTEXT("FillTrough", "Fill the trough"), Trough);
        Activity->Range = 230.0f;
        Activity->HoldSeconds = 1.2f;
        Activity->CarryId = TEXT("water");
        Activity->SoundCue = TEXT("water");
        return Activity;
    }

    UTNWKFreeRoamActivity* SplitWood(UObject* Outer, const FVector& Block)
    {
        UTNWKFreeRoamActivity* Activity = Make(Outer, TEXT("split_wood"), ETNWKRoamActivityKind::Work, LOCTEXT("SplitWood", "Split wood"), Block);
        Activity->StrokeCount = 6;
        Activity->SoundCue = TEXT("axe");
        return Activity;
    }

    UTNWKFreeRoamActivity* TakeFirewood(UObject* Outer, const FVector& Pile)
    {
        UTNWKFreeRoamActivity* Activity = Make(Outer, TEXT("take_firewood"), ETNWKRoamActivityKind::PickUp, LOCTEXT("TakeFirewood", "Take an armful of wood"), Pile);
        Activity->Range = 170.0f;
        Activity->CarryId = TEXT("firewood");
        Activity->SoundCue = TEXT("wood");
        return Activity;
    }

    UTNWKFreeRoamActivity* StackFirewood(UObject* Outer, const FVector& ByTheStove)
    {
        UTNWKFreeRoamActivity* Activity = Make(Outer, TEXT("stack_firewood"), ETNWKRoamActivityKind::SetDown, LOCTEXT("StackFirewood", "Stack it by the stove"), ByTheStove);
        Activity->CarryId = TEXT("firewood");
        Activity->SoundCue = TEXT("wood");
        return Activity;
    }

    UTNWKFreeRoamActivity* Sit(UObject* Outer, FName Id, const FText& Verb, const FVector& Seat, float Yaw)
    {
        UTNWKFreeRoamActivity* Activity = Make(Outer, Id, ETNWKRoamActivityKind::Dwell, Verb, Seat);
        Activity->bSeated = true;
        Activity->FacingYaw = Yaw;
        Activity->Range = 150.0f;
        Activity->StopVerb = LOCTEXT("GetUp", "Get up");
        return Activity;
    }

    UTNWKFreeRoamActivity* SitByFire(UObject* Outer, const FVector& Seat, float Yaw)
    {
        UTNWKFreeRoamActivity* Activity = Sit(Outer, TEXT("sit_fire"), LOCTEXT("SitFire", "Sit by the fire"), Seat, Yaw);
        Activity->HourFrom = 18.0f;
        Activity->HourTo = 5.0f;
        return Activity;
    }

    UTNWKFreeRoamActivity* LookOverValley(UObject* Outer, const FVector& At, float Yaw)
    {
        UTNWKFreeRoamActivity* Activity = Make(Outer, TEXT("look_valley"), ETNWKRoamActivityKind::Dwell, LOCTEXT("LookValley", "Look over the valley"), At);
        Activity->FacingYaw = Yaw;
        Activity->Range = 260.0f;
        Activity->StopVerb = LOCTEXT("LookEnough", "Turn back");
        Activity->Lines.Add(LOCTEXT("ValleyLine", "Hollow Pass is north. Lark Siding's down the wagon road. Riggs Station's east, eight minutes if the horse is willing."));
        Activity->TellsOfPlaces = { TEXT("hollow_pass"), TEXT("lark_siding"), TEXT("riggs_station") };
        return Activity;
    }

    UTNWKFreeRoamActivity* LookAlongSpur(UObject* Outer, const FVector& At, float Yaw)
    {
        UTNWKFreeRoamActivity* Activity = Make(Outer, TEXT("look_spur"), ETNWKRoamActivityKind::Dwell, LOCTEXT("LookSpur", "Look along the old spur"), At);
        Activity->FacingYaw = Yaw;
        Activity->Range = 260.0f;
        Activity->StopVerb = LOCTEXT("SpurEnough", "Turn back");
        Activity->Lines.Add(LOCTEXT("SpurLine", "Company rail. Rusted through."));
        Activity->TellsOfPlaces.Add(TEXT("old_spur"));
        return Activity;
    }

    UTNWKFreeRoamActivity* SkipStones(UObject* Outer, const FVector& Bank)
    {
        UTNWKFreeRoamActivity* Activity = Make(Outer, TEXT("skip_stones"), ETNWKRoamActivityKind::Work, LOCTEXT("SkipStones", "Skip stones"), Bank);
        Activity->Range = 320.0f;
        Activity->StrokeSeconds = 1.6f;
        Activity->StrokeCount = 5;
        Activity->SoundCue = TEXT("splash");
        return Activity;
    }

    UTNWKFreeRoamActivity* PourCoffee(UObject* Outer, const FVector& Stove)
    {
        UTNWKFreeRoamActivity* Activity = Make(Outer, TEXT("pour_coffee"), ETNWKRoamActivityKind::Moment, LOCTEXT("PourCoffee", "Pour a cup of coffee"), Stove);
        Activity->Range = 160.0f;
        Activity->HoldSeconds = 0.8f;
        Activity->MomentSeconds = 3.0f;
        Activity->CooldownSeconds = 30.0f;
        Activity->SoundCue = TEXT("pour");
        return Activity;
    }

    UTNWKFreeRoamActivity* LookAtCalendar(UObject* Outer, const FVector& Calendar)
    {
        UTNWKFreeRoamActivity* Activity = Make(Outer, TEXT("look_calendar"), ETNWKRoamActivityKind::Read, LOCTEXT("LookCalendar", "Look at the calendar"), Calendar);
        Activity->Range = 160.0f;
        Activity->PageTitle = LOCTEXT("CalendarTitle", "The calendar");
        Activity->PageBody.Add(LOCTEXT("CalendarBody", "The first Saturday after the press arrives. The mark is yours."));
        Activity->FromPosition = TEXT("P01+");
        Activity->UntilPosition = TEXT("C1_04"); // Then objects.json shows the promise kept or crossed out.
        Activity->SoundCue = TEXT("paper");
        return Activity;
    }

    UTNWKFreeRoamActivity* ReadEvictionNotice(UObject* Outer, const FVector& Wall)
    {
        UTNWKFreeRoamActivity* Activity = Make(Outer, TEXT("read_eviction_notice"), ETNWKRoamActivityKind::Read, LOCTEXT("ReadNotice", "Read the notice"), Wall);
        Activity->Range = 170.0f;
        Activity->PageTitle = LOCTEXT("NoticeTitle", "Meridian Land and Transit");
        // As Bea reads it aloud in P02 (DIALOGUE_DRAFT.md); Harker's signature is the bible's.
        Activity->PageBody.Add(LOCTEXT("NoticeOffice", "Regional Acquisitions"));
        Activity->PageBody.Add(LOCTEXT("NoticeBody", "All persons presently occupying the premises known as Mercy are directed to vacate."));
        Activity->PageBody.Add(LOCTEXT("NoticeSigned", "Signed, Harker"));
        Activity->FromPosition = TEXT("P02+");
        Activity->UntilPosition = TEXT("C1_05+");
        Activity->SoundCue = TEXT("paper");
        return Activity;
    }

    UTNWKFreeRoamActivity* ReadSignpost(UTNWKFreeRoamDirector& Roam, const FVector& Post, FName RoadNode, const TArray<FName>& Towards)
    {
        UTNWKFreeRoamActivity* Activity = Make(&Roam, FName(FString::Printf(TEXT("signpost_%s"), *RoadNode.ToString())), ETNWKRoamActivityKind::Read, LOCTEXT("ReadSign", "Read the signpost"), Post);
        Activity->Range = 260.0f;
        Activity->bFromTheSaddle = true;
        const FTNWKRoadGraph& Roads = Roam.GetRoads();
        const int32 Here = Roads.FindNode(RoadNode);
        Activity->PageTitle = Here != INDEX_NONE ? Roads.GetNodes()[Here].Name : LOCTEXT("SignTitle", "Signpost");
        for (const FName Name : Towards)
        {
            const int32 There = Roads.FindNode(Name);
            const FTNWKRoute Route = Roads.FindRoute(Here, There);
            if (Route.Nodes.Num() < 2) { continue; }
            // The arm points down the road that leaves here, not across country.
            const FVector2D Arm = Roads.GetNodes()[Route.Nodes[1]].Location - Roads.GetNodes()[Here].Location;
            Activity->PageBody.Add(FText::Format(LOCTEXT("SignArm", "{0}: {1}"), Roads.GetNodes()[There].Name, FTNWKRoadGraph::CompassWord(Arm)));
            Activity->TellsOfPlaces.Add(Name);
        }
        return Activity;
    }

    UTNWKFreeRoamActivity* LieDown(UObject* Outer, const FVector& Bedroll)
    {
        UTNWKFreeRoamActivity* Activity = Make(Outer, TEXT("lie_down"), ETNWKRoamActivityKind::Rest, LOCTEXT("LieDown", "Lie down"), Bedroll);
        Activity->Range = 170.0f;
        return Activity;
    }

    int32 RegisterMercy(UTNWKFreeRoamDirector& Roam, const FMercySpots& Spots)
    {
        const int32 Before = Roam.NumActivities();
        const auto YawTo = [](const FVector& From, const FVector& To) { return static_cast<float>((To - From).Rotation().Yaw); };

        Roam.SetHorse(Spots.Horse);
        Roam.AddActivity(WaterHorse(&Roam, Spots.Trough));
        if (Spots.Horse) { Roam.AddActivity(SettleHorse(&Roam, Spots.Horse)); }
        Roam.AddActivity(WashFace(&Roam, Spots.Trough + FVector(90, 0, 0)));
        Roam.AddActivity(FillBucket(&Roam, Spots.WaterTower));
        Roam.AddActivity(FillTrough(&Roam, Spots.Trough));
        Roam.AddActivity(SplitWood(&Roam, Spots.ChoppingBlock));
        Roam.AddActivity(TakeFirewood(&Roam, Spots.Woodpile));
        Roam.AddActivity(StackFirewood(&Roam, Spots.Stove));
        Roam.AddActivity(PourCoffee(&Roam, Spots.Stove));
        Roam.AddActivity(Sit(&Roam, TEXT("sit_step"), LOCTEXT("SitStep", "Sit on the step"), Spots.Step, -90.0f));
        Roam.AddActivity(SitByFire(&Roam, Spots.FireSeat, YawTo(Spots.FireSeat, FVector(380, 250, 0))));
        Roam.AddActivity(LookOverValley(&Roam, Spots.Lookout, YawTo(Spots.Centre, Spots.Lookout)));
        Roam.AddActivity(LookAlongSpur(&Roam, Spots.OldSpur, 180.0f));
        Roam.AddActivity(LookAtCalendar(&Roam, Spots.Calendar));
        Roam.AddActivity(ReadEvictionNotice(&Roam, Spots.NoticeWall));
        Roam.AddActivity(ReadSignpost(Roam, Spots.Signpost, TEXT("mercy"), { TEXT("riggs_station"), TEXT("lark_siding"), TEXT("hollow_pass") }));
        Roam.AddActivity(LieDown(&Roam, Spots.Bedroll));
        if (Spots.SundayPool.IsSet())
        {
            Roam.AddActivity(SkipStones(&Roam, Spots.SundayPool.GetValue()));
            FTNWKRoamPlace Pool;
            Pool.Id = TEXT("sunday_pool");
            Pool.Name = LOCTEXT("SundayPoolName", "Sunday Pool");
            Pool.Location = Spots.SundayPool.GetValue();
            Pool.Radius = 1200.0f;
            Roam.AddPlace(Pool);
        }

        FTNWKRoamPlace Mercy;
        Mercy.Id = TEXT("mercy");
        Mercy.Name = LOCTEXT("MercyName", "Mercy");
        Mercy.Location = Spots.Centre;
        Mercy.Radius = 2600.0f;
        Mercy.bSafe = true;
        Roam.AddPlace(Mercy);

        FTNWKRoamBounds Edge;
        Edge.Centre = Spots.Centre;
        Edge.Inner = Spots.Inner;
        Edge.Outer = Spots.Outer;
        Edge.TurnBack = LOCTEXT("MercyTurnBack", "Far enough. They'll want me at the table.");
        // Mercy is all the ground there is so far, so its edge serves every stretch. When the valley is built, give
        // Open the valley's own.
        for (const EStoryFreeRoam Scope : { EStoryFreeRoam::Open, EStoryFreeRoam::Mercy, EStoryFreeRoam::Closed }) { Roam.SetBounds(Scope, Edge); }

        Roam.MakeStartsFromRecords();
        return Roam.NumActivities() - Before;
    }
}

#undef LOCTEXT_NAMESPACE
