// The rest of Chapter One: C1_02 to C1_05, one function per mission, and the days between them. Lines come from
// docs/DIALOGUE_DRAFT.md by ID; stages, choices and dates come from the records (world-state/data). TEMP staging, like the rest
// of the opening: captions, objectives and answers here are new text for the writers.

#include "Opening/TNWKOpeningDirector.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "FreeRoam/TNWKFreeRoamDirector.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Horse/TNWKHorse.h"
#include "Opening/TNWKArt.h"
#include "Opening/TNWKGreybox.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Opening/TNWKOpeningSound.h"
#include "Opening/TNWKSolid.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Script/TNWKMissionDirector.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

#define LOCTEXT_NAMESPACE "TNWKOpeningC1"

using FPlaces = FTNWKOpeningPlaces;
using TNWKGreybox::EShape;

namespace
{
    /** Who a mission is taken up with, and what is said about it. */
    struct FChapterOffer
    {
        const TCHAR* Mission;
        const TCHAR* Giver;
        FText Ready;
    };

    const TArray<FChapterOffer>& ChapterOffers()
    {
        static const TArray<FChapterOffer> All = {
            { TEXT("C1_01"), TEXT("bea"), LOCTEXT("ReadyPass", "I'm ready to ride to the pass.") },
            { TEXT("C1_02"), TEXT("nathan"), LOCTEXT("ReadyMove", "Let's get you loaded.") },
            { TEXT("C1_03"), TEXT("bea"), LOCTEXT("ReadyLawyer", "Get your receipt. We'll go and see the lawyer.") },
            { TEXT("C1_04"), TEXT("nell"), LOCTEXT("ReadyPress", "I said I'd help you with the press.") },
            { TEXT("C1_05"), TEXT("bea"), LOCTEXT("ReadyHarker", "Let him come.") } };
        return All;
    }

    /** Days an errand takes out of the month: two of them, and the day promised to Nell has gone by (calendar.json, promise.press_day). */
    constexpr int32 ErrandDays = 8;

    /** The press's loose parts, where they go on its frame (art/manifest/county.json, SM_PressWhole's parts). */
    struct FPressPart
    {
        const TCHAR* Mesh;
        FVector At;
        FRotator Turn;
        FVector Rough;
        /** Where it waits, on the sheet by the door. */
        FVector Loose;
    };
    const FPressPart PressParts[] = {
        { TEXT("SM_PressPlaten"), FVector(0, 16, 92), FRotator::ZeroRotator, FVector(64, 50, 12), FVector(150, -250, 6) },
        { TEXT("SM_PressRollers"), FVector(0, -34, 74.5), FRotator::ZeroRotator, FVector(60, 12, 12), FVector(215, -235, 7) },
        { TEXT("SM_PressInkDisc"), FVector(-41, -22, 86), FRotator::ZeroRotator, FVector(44, 44, 4), FVector(262, -262, 2) },
        { TEXT("SM_WagonSpring"), FVector(0, 16, 141.8), FRotator::ZeroRotator, FVector(90, 10, 12), FVector(0, 0, 0) } };
}

// ---------------------------------------------------------------------------------------------------------------
// Sets

void ATNWKOpeningDirector::BuildChapterSets()
{
    using namespace TNWKGreybox;
    const auto Thing = [this](const FVector& At, float Yaw, EShape Shape, const FVector& Size, const FLinearColor& Colour, const TCHAR* Mesh)
    {
        ATNWKGreyboxSet* Out = NewSet(At, Yaw);
        Out->Add(Shape, FVector(0, 0, Size.Z * 0.5), Size, Colour);
        Out->Cover(0, Mesh);
        return Out;
    };
    const auto Building = [](ATNWKGreyboxSet& Set, const TCHAR* Mesh, const FVector& At, float Yaw, const FVector& Size, const FLinearColor& Colour)
    {
        const int32 From = Set.Mark();
        Set.Add(EShape::Cube, At + FVector(0, 0, Size.Z * 0.5), Size, Colour, FRotator(0, Yaw, 0), true);
        Set.Cover(From, Mesh, At, FRotator(0, Yaw, 0));
    };

    // ---- The rented cottage, by the road at Riggs ----
    ATNWKGreyboxSet* Cottage = NewSet(FPlaces::Cottage);
    Cottage->SetFixed();
    Building(*Cottage, TEXT("SM_RentedCottage"), FVector::ZeroVector, 90.0f, FVector(680, 440, 380), Cloth * 0.8f);

    // ---- Blackwater: one street, seen from the saddle ----
    ATNWKGreyboxSet* Town = NewSet(FPlaces::CountySeat);
    Town->SetFixed();
    Building(*Town, TEXT("SM_LawOffice"), FVector(-900, 900, 0), 90.0f, FVector(760, 620, 700), Wood);
    Building(*Town, TEXT("SM_SheriffOffice"), FVector(900, 900, 0), -90.0f, FVector(760, 620, 440), Rock);
    int32 Next = 0;
    for (const double Y : { 60.0, 1740.0, 2560.0 })
    {
        for (const double Side : { -1.0, 1.0 })
        {
            Building(*Town, Next++ % 2 ? TEXT("SM_SeatShopA") : TEXT("SM_SeatShopB"), FVector(Side * 900, Y, 0), Side < 0 ? 90.0f : -90.0f, FVector(700, 600, 520), Next % 2 ? PaleWood : Wood);
        }
    }
    Building(*Town, TEXT("SM_Courthouse"), FVector(0, 4700, 0), 0.0f, FVector(1600, 1000, 900), Rock * 1.1f);
    for (const double Side : { -1.0, 1.0 })
    {
        for (double Y = 100.0; Y < 2900.0; Y += 800.0)
        {
            const int32 From = Town->Mark();
            Town->Add(EShape::Cube, FVector(Side * 480, Y, 11), FVector(800, 220, 22), PaleWood, FRotator(0, 90, 0), true);
            Town->Cover(From, TEXT("SM_Boardwalk"), FVector(Side * 480, Y, 0), FRotator(0, 90, 0));
        }
    }
    for (const double Y : { 420.0, 1400.0 }) { TNWKArt::Place(*Town, Town->GetRootComponent(), TEXT("SM_HitchingRail"), FVector(330, Y, 0), FRotator(0, 90, 0)); }

    // ---- Two rooms, each a place of its own ----
    const auto Room = [this](const FVector& Where, const TCHAR* Mesh, const TCHAR* Desk)
    {
        ATNWKGreyboxSet* Set = NewSet(Where);
        Set->SetFixed();
        const int32 From = Set->Mark();
        Set->Add(EShape::Cube, FVector(0, 0, -10), FVector(700, 600, 20), Wood, FRotator::ZeroRotator, true);
        Set->Add(EShape::Cube, FVector(0, 266, 145), FVector(640, 12, 290), PaleWood, FRotator::ZeroRotator, true);
        Set->Add(EShape::Cube, FVector(0, -266, 145), FVector(640, 12, 290), PaleWood, FRotator::ZeroRotator, true);
        for (const double Side : { -1.0, 1.0 }) { Set->Add(EShape::Cube, FVector(Side * 316, 0, 145), FVector(12, 540, 290), PaleWood, FRotator::ZeroRotator, true); }
        Set->Add(EShape::Cube, FVector(0, 0, 296), FVector(660, 560, 12), Wood, FRotator::ZeroRotator, true);
        Set->Cover(From, Mesh);
        const int32 Table = Set->Mark();
        Set->Add(EShape::Cube, FVector(0, 95, 38), FVector(160, 78, 76), DarkWood, FRotator::ZeroRotator, true);
        Set->Cover(Table, Desk, FVector(0, 95, 0));
        const int32 Seat = Set->Mark();
        Set->Add(EShape::Cube, FVector(0, 178, 23), FVector(42, 42, 46), Wood);
        Set->Cover(Seat, TEXT("SM_ChairPlain"), FVector(0, 178, 0));
        // Daylight from the window side, as the reading room has it.
        UPointLightComponent* Day = NewObject<UPointLightComponent>(Set);
        Day->SetMobility(EComponentMobility::Movable);
        Day->SetupAttachment(Set->GetRootComponent());
        Day->SetRelativeLocation(FVector(150, -40, 255));
        Day->SetIntensityUnits(ELightUnits::Candelas);
        Day->SetIntensity(9500.0f);
        Day->SetLightColor(FLinearColor(0.93f, 0.96f, 1.0f));
        Day->SetAttenuationRadius(700.0f);
        Day->SetSourceRadius(120.0f);
        Day->SetSpecularScale(0.0f);
        Day->SetCastShadows(false);
        Day->RegisterComponent();
    };
    Room(FPlaces::PikeRoom, TEXT("SM_PikeRoom"), TEXT("SM_LawDesk"));
    Room(FPlaces::DaneRoom, TEXT("SM_DaneRoom"), TEXT("SM_SheriffDesk"));

    // ---- The press, in the space Nell chalked for it ----
    PressFrame = Thing(FPlaces::Press, 0.0f, EShape::Cube, FVector(90, 70, 100), Iron, TEXT("SM_PressFrame"));
    PressWhole = Thing(FPlaces::Press, 0.0f, EShape::Cube, FVector(100, 80, 155), Iron, TEXT("SM_PressWhole"));
    for (const FPressPart& Part : PressParts)
    {
        PressPieces.Add(Thing(FPlaces::Press + Part.Loose, 0.0f, EShape::Cube, Part.Rough, Iron, Part.Mesh));
    }
    TypeCase = Thing(FPlaces::TypeCase, 0.0f, EShape::Cube, FVector(90, 60, 105), DarkWood, TEXT("SM_TypeCase"));
    Sheet = NewSet(FPlaces::Press + FVector(0, -52, 88));
    Sheet->Add(EShape::Cube, FVector::ZeroVector, FVector(30, 42, 0.4), Paper);
    Sheet->Cover(0, TEXT("SM_PrintedSheet"));

    // ---- The wagon that gives up its spring ----
    ATNWKGreyboxSet* Dead = NewSet(FPlaces::OldWagon, 205.0f);
    Dead->SetFixed();
    int32 Bed = Dead->Mark();
    Dead->Add(EShape::Cube, FVector(0, 0, 45), FVector(280, 120, 60), DarkWood, FRotator(-9, 0, 4), true);
    Dead->Cover(Bed, TEXT("SM_WagonBody"), FVector(0, 0, -34), FRotator(-9, 0, 4));
    TNWKArt::Place(*Dead, Dead->GetRootComponent(), TEXT("SM_Wheel"), FVector(60, 96, 38), FRotator(0, 14, 62));

    // ---- The Prices' things ----
    Tub = Thing(FVector::ZeroVector, 0.0f, EShape::Cylinder, FVector(60, 60, 30), Iron * 2.0f, TEXT("SM_Washtub"));
    Trunk = Thing(FVector::ZeroVector, 0.0f, EShape::Cube, FVector(80, 45, 50), DarkWood, TEXT("SM_Trunk"));
    OneChair = Thing(FVector::ZeroVector, 0.0f, EShape::Cube, FVector(45, 45, 80), Wood, TEXT("SM_ChairPlain"));
    ShowChapterThings();
}

/** The press as the story has it, and nothing of the Prices' lying about. */
void ATNWKOpeningDirector::ShowChapterThings()
{
    if (!PressFrame) { return; }
    const FStoryWorld& World = Story->GetJournalState()->World();
    const bool bHere = World.Status(TEXT("C1_01")) == EStoryMissionStatus::Complete; // It came with the supplies.
    const bool bWorking = World.Status(TEXT("C1_04")) == EStoryMissionStatus::Complete;
    PressWhole->SetActorHiddenInGame(!bWorking);
    PressFrame->SetActorHiddenInGame(!bHere || bWorking);
    TypeCase->SetActorHiddenInGame(!bHere);
    Sheet->SetActorHiddenInGame(true);
    for (int32 Index = 0; Index < PressPieces.Num(); ++Index)
    {
        const FPressPart& Part = PressParts[Index];
        PressPieces[Index]->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
        PressPieces[Index]->SetActorLocationAndRotation(FPlaces::Press + Part.Loose, FRotator(0, 24.0 * Index, 0));
        PressPieces[Index]->SetActorHiddenInGame(!bHere || bWorking || Part.Loose.IsZero()); // The spring has yet to be found.
    }
    for (ATNWKGreyboxSet* Each : { Tub.Get(), Trunk.Get(), OneChair.Get() })
    {
        Each->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
        Each->SetActorHiddenInGame(true);
    }
}

FTNWKOpeningStep ATNWKOpeningDirector::TakeUp(ATNWKGreyboxSet* What, const FVector& Held)
{
    return Do([this, What, Held]()
    {
        What->SetActorHiddenInGame(false);
        What->AttachToComponent(Player()->GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
        What->SetActorRelativeLocation(Held);
        What->SetActorRelativeRotation(FRotator::ZeroRotator);
        bCarrying = true;
    });
}

FTNWKOpeningStep ATNWKOpeningDirector::PutDown(ATNWKGreyboxSet* What, AActor* On, const FVector& At, float Yaw)
{
    return Do([this, What, On, At, Yaw]()
    {
        bCarrying = false;
        What->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
        if (On)
        {
            What->AttachToActor(On, FAttachmentTransformRules::KeepWorldTransform);
            What->SetActorRelativeLocation(At);
            What->SetActorRelativeRotation(FRotator(0, Yaw, 0));
        }
        else { What->SetActorLocationAndRotation(At, FRotator(0, Yaw, 0)); }
    });
}

ATNWKGreyboxPerson* ATNWKOpeningDirector::ShowPerson(FName Who, const FVector& At, float Yaw)
{
    ATNWKGreyboxPerson* Someone = Person(Who);
    if (!Someone) { Problem(FString::Printf(TEXT("nobody called %s"), *Who.ToString())); return nullptr; }
    Someone->SetActorHiddenInGame(false);
    Someone->Place(At, Yaw);
    return Someone;
}

void ATNWKOpeningDirector::Commit(FName Flag, const FTNWKChoiceValue& Value)
{
    if (!Missions->CommitChoice(Flag, Value)) { Problem(FString::Printf(TEXT("%s was refused"), *Flag.ToString())); }
}

// ---------------------------------------------------------------------------------------------------------------
// The days: what is open, and who to talk to about it

TArray<FName> ATNWKOpeningDirector::OpenMissions() const
{
    const FStoryWorld& World = Story->GetJournalState()->World();
    TArray<FName> Out;
    for (const FName Mission : PlayableMissions())
    {
        const FStoryMissionDef* Record = World.Content().FindMission(Mission);
        if (!Record || World.Status(Mission) == EStoryMissionStatus::Complete) { continue; }
        bool bReady = true;
        for (const FName Before : Record->Prerequisites) { bReady &= World.Status(Before) == EStoryMissionStatus::Complete; }
        if (bReady) { Out.Add(Mission); }
    }
    return Out;
}

/** One arrow over each person with something to do; talking to them offers it, or a chat. */
void ATNWKOpeningDirector::AddOffers(FName Completed)
{
    const TArray<FName> Open = OpenMissions();
    ChatHeldBy.Reset();
    if (Open.IsEmpty())
    {
        Add(Until(LOCTEXT("DayLast", "Nothing has to be done today. The valley is open."), [](float) { return false; }));
        return;
    }
    TArray<FTNWKOpeningTarget> Targets;
    TArray<FName> Which;
    for (const FName Mission : Open)
    {
        const FChapterOffer* Offer = ChapterOffers().FindByPredicate([Mission](const FChapterOffer& Each) { return Mission == Each.Mission; });
        if (!Offer) { continue; }
        FTNWKOpeningTarget& Target = Targets.AddDefaulted_GetRef();
        Target.On = Person(Offer->Giver);
        Target.Location = FVector(0, 0, 100);
        Target.Verb = ChatVerb(Offer->Giver);
        Target.Range = 220.0f;
        Target.ArrowAbove = 125.0;
        Which.Add(Mission);
        ChatHeldBy.Add(Offer->Giver);
    }
    const bool bPress = Open.Contains(FName(TEXT("C1_04")));
    const FText Line = Open.Contains(FName(TEXT("C1_01"))) ? LOCTEXT("DayTwo", "The valley is open. When you are ready to ride to the pass, find Bea by the reading room")
        : Open.Contains(FName(TEXT("C1_05"))) ? LOCTEXT("DayHarker", "Harker is on his way to Mercy. Tell Bea when you are ready for him")
        : Open.Num() == 3 ? LOCTEXT("DayThree", "Three things want doing, in any order. Nathan is moving out, Bea has a receipt to show a lawyer, and you promised Nell a day for her press")
        : bPress && Open.Num() == 1 ? LOCTEXT("DayLate", "Nell started on the press without you. Go and help her")
        : bPress ? LOCTEXT("DayPromise", "The Saturday you promised Nell has come round. Her press is waiting, and so is the other errand")
        : Open[0] == FName(TEXT("C1_02")) ? LOCTEXT("DayMove", "Nathan and June are ready to go. Talk to Nathan when you can help them load") : LOCTEXT("DayLawyer", "Bea still has that receipt. Talk to her when you are ready to see the lawyer");
    Add(UseOneOf(Line, Targets, [this, Completed, Which](int32 Option)
    {
        const FName Mission = Which[Option];
        const FChapterOffer& Offer = *ChapterOffers().FindByPredicate([Mission](const FChapterOffer& Each) { return Mission == Each.Mission; });
        const auto SetOut = [this, Mission]() { RequestMission(Mission); };
        if (AutoOption != INDEX_NONE)
        {
            Add(Do(SetOut)); // An automated run has nothing else to say to anyone.
            return;
        }
        const FName Giver(Offer.Giver);
        if (ATNWKGreyboxPerson* Someone = Person(Giver))
        {
            Someone->StandStill();
            Someone->LookAt(Player());
        }
        Add(Choose({ Offer.Ready, LOCTEXT("JustChat", "Not yet. Just passing the time.") }, [this, Completed, SetOut, Giver](int32 Answer)
        {
            if (Answer == 0)
            {
                Add(Do(SetOut));
                return;
            }
            FTNWKOpeningStep Chat;
            Chat.Begin = [this, Giver]() { StartChat(Giver); };
            Chat.Tick = [this, Giver](float) { return ChatWith != Giver; };
            Add(MoveTemp(Chat));
            AddOffers(Completed);
        }));
    }));
}

/** An errand done: the days it took go by, and it is morning in Mercy again. */
void ATNWKOpeningDirector::PassErrandDays()
{
    Story->GetJournalState()->Mutate([](FStoryWorld& World) { World.AdvanceDays(ErrandDays); });
}

// ---------------------------------------------------------------------------------------------------------------
// C1_02 The Price Cottage

void ATNWKOpeningDirector::BuildC1_02(FName Stage)
{
    const FVector Station = FPlaces::Road + FVector(0, FPlaces::StationY, 0);
    const FVector Porch = FPlaces::Cottage + FVector(330, 0, 0);
    ATNWKGreyboxPerson* Nathan = Person(TEXT("nathan"));
    ATNWKGreyboxPerson* June = Person(TEXT("june"));
    ATNWKGreyboxPerson* Archie = Person(TEXT("archie"));
    const FVector OnTub(-95, -18, 86), OnTrunk(-20, 24, 86), OnChair(-55, -28, 86);
    const auto SeatPrices = [this, Nathan, June, Archie, OnTub, OnTrunk, OnChair]()
    {
        for (ATNWKGreyboxPerson* Each : { Nathan, June, Archie }) { Each->SetActorHiddenInGame(false); }
        Wagon->Seat(Nathan, 0);
        Wagon->Seat(June, 1);
        Archie->Sit(FVector::ZeroVector, 0.0f, 40.0f);
        Archie->AttachToActor(Wagon, FAttachmentTransformRules::KeepRelativeTransform);
        Archie->SetActorRelativeLocation(FVector(-112, 34, 44));
        Archie->SetActorRelativeRotation(FRotator(0, 180, 0)); // Watching where they have been.
        const TPair<ATNWKGreyboxSet*, FVector> Load[] = { { Tub, OnTub }, { Trunk, OnTrunk }, { OneChair, OnChair } };
        for (const TPair<ATNWKGreyboxSet*, FVector>& Each : Load)
        {
            Each.Key->SetActorHiddenInGame(false);
            Each.Key->AttachToActor(Wagon, FAttachmentTransformRules::KeepWorldTransform);
            Each.Key->SetActorRelativeLocation(Each.Value);
            Each.Key->SetActorRelativeRotation(FRotator::ZeroRotator);
        }
    };

    if (Stage == TEXT("load"))
    {
        const FVector Pile = FPlaces::MercyWagon + FVector(560, 320, 0);
        StageMercy(true, true);
        SetTime(9, 20);
        PlacePlayer(Pile + FVector(180, -120, 0), 150.0f);
        ShowPerson(TEXT("nathan"), FPlaces::MercyWagon + FVector(205, 60, 0), 40.0f)->LookAt(Player());
        ShowPerson(TEXT("june"), FPlaces::MercyWagon + FVector(230, -140, 0), 60.0f)->LookAt(Nathan);
        ShowPerson(TEXT("archie"), FPlaces::MercyWagon + FVector(360, 40, 0), 30.0f)->LookAt(Player());
        Tub->SetActorLocationAndRotation(Pile, FRotator(0, 20, 0));
        Trunk->SetActorLocationAndRotation(Pile + FVector(-30, 105, 0), FRotator(0, -14, 0));
        for (ATNWKGreyboxSet* Each : { Tub.Get(), Trunk.Get() }) { Each->SetActorHiddenInGame(false); }
        OneChair->SetActorHiddenInGame(false);
        OneChair->AttachToActor(Wagon, FAttachmentTransformRules::KeepWorldTransform); // Nathan carried one chair, and talked.
        OneChair->SetActorRelativeLocation(OnChair);

        Add(Say({ TEXT("c1_02_nathan_0010"), TEXT("c1_02_june_0010"), TEXT("c1_02_nathan_0020") }));
        const FText Load = LOCTEXT("LoadPrices", "Load the Prices' things on the wagon");
        Add(Use(Load, Pile + FVector(0, 0, 40), LOCTEXT("TakeTub", "Pick up the washtub")));
        Add(TakeUp(Tub, FVector(40, 0, -6)));
        Add(UseOn(Load, Wagon, FVector(-90, -10, 100), LOCTEXT("LoadIt", "Load it"), 270.0f, 85.0));
        Add(PutDown(Tub, Wagon, OnTub));
        Add(Use(Load, Pile + FVector(-30, 105, 40), LOCTEXT("TakeTrunk", "Pick up the trunk")));
        Add(TakeUp(Trunk, FVector(44, 0, -16)));
        Add(UseOn(Load, Wagon, FVector(-90, -10, 100), LOCTEXT("LoadIt", "Load it"), 270.0f, 85.0));
        Add(PutDown(Trunk, Wagon, OnTrunk));
        Add(Say({ TEXT("c1_02_amos_0010"), TEXT("c1_02_nathan_0030"), TEXT("c1_02_june_0020") }));
        Add(Choose({ LOCTEXT("LendWagon", "Lend them the wagon"), LOCTEXT("OneMore", "Ask Nathan for one more job") }, [this](int32 Option)
        {
            Commit(TEXT("c1_02.wagon_lent"), FTNWKChoiceValue::MakeBool(Option == 0));
            Commit(TEXT("c1_02.farewell"), FTNWKChoiceValue::MakeString(Option == 0 ? TEXT("honoured") : TEXT("pressured")));
            Add(Option == 0 ? Say({ TEXT("c1_02_amos_0020") }) : Say({ TEXT("c1_02_amos_0030"), TEXT("c1_02_nathan_0040"), TEXT("c1_02_june_0030") }));
        }));
    }
    else if (Stage == TEXT("road"))
    {
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("ToRiggs", "The road to Riggs");
        Card.Line = LOCTEXT("ToRiggsLine", "Everything they own, and room left over");
        Add(Cover(Card, [this, Station, SeatPrices]()
        {
            StageMercy(true, true);
            SetTime(12, 30);
            Log->SetActorLocation(FPlaces::Road + FVector(-560, FPlaces::LogY, 0)); // Off the road since April.
            Wagon->SetActorLocationAndRotation(Station + FVector(-120, -11300, 0), FRotator(0, 90, 0));
            SeatPrices();
            PlaceHorse(Station + FVector(190, -11750, 0), 90.0f);
            PlacePlayer(Station + FVector(330, -11900, 0), 100.0f);
        }));
        Add(MountUp(LOCTEXT("MountRiggs", "Mount up and see them to the cottage")));
        Add(Do([this]() { Escort = [this](float) { UpdateWagonEscort(FPlaces::StationY - 1350.0); }; }));
        Add(RideTo(LOCTEXT("SeeThem", "Ride with the Prices to their cottage"), Station + FVector(120, -1500, 0), 430.0f,
            { TEXT("c1_02_nathan_0050"), TEXT("c1_02_june_0040"), TEXT("c1_02_nathan_0060"), TEXT("c1_02_june_0050"), TEXT("c1_02_archie_0010"), TEXT("c1_02_june_0060"), TEXT("c1_02_amos_0040"), TEXT("c1_02_nathan_0070") }));
        Add(GetDown(LOCTEXT("DownCottage", "Get down at the cottage")));
    }
    else if (Stage == TEXT("farewell"))
    {
        const bool bHonoured = Story->GetJournalState()->World().Flag(TEXT("c1_02.farewell")).ToJsString() == TEXT("honoured");
        if (CoverApi->IsCovered())
        {
            // Picked up from a save: they have just pulled in.
            SetTime(13, 10);
            Wagon->SetActorLocationAndRotation(Station + FVector(-120, -1350, 0), FRotator(0, 90, 0));
            SeatPrices();
            PlaceHorse(Station + FVector(260, -1500, 0), 90.0f);
            PlacePlayer(Station + FVector(150, -1700, 0), 120.0f);
        }
        Add(Do([this, Porch, Nathan, June, Archie]()
        {
            Escort = nullptr;
            Wagon->SetTargetSpeed(0.0f);
            const FVector By = Wagon->GetActorLocation();
            Nathan->Place(By + FVector(-140, 130, 0), 180.0f);
            June->Place(By + FVector(-150, 40, 0), 180.0f);
            Archie->Place(By + FVector(-150, -80, 0), 180.0f);
            Nathan->WalkTo(Porch + FVector(120, 190, 0), 150.0f);
            June->WalkTo(Porch + FVector(110, -60, 0), 150.0f);
            Archie->WalkTo(Porch + FVector(190, 90, 0), 230.0f);
        }));
        const FText Unload = LOCTEXT("Unload", "Carry their things to the porch");
        Add(UseOn(Unload, Wagon, FVector(-95, -18, 100), LOCTEXT("TubOff", "Take the washtub down"), 270.0f, 85.0));
        Add(TakeUp(Tub, FVector(40, 0, -6)));
        Add(Use(Unload, Porch + FVector(60, -190, 50), LOCTEXT("SetDown", "Set it down")));
        Add(PutDown(Tub, nullptr, Porch + FVector(-85, -175, 20)));
        Add(Do([this, Nathan, June, Archie]() { for (ATNWKGreyboxPerson* Each : { Nathan, June, Archie }) { Each->LookAt(Player()); } }));
        Add(Say({ TEXT("c1_02_amos_0050"), TEXT("c1_02_june_0070") }));
        Add(UseOn(LOCTEXT("OtherOne", "Just carry the other one"), Wagon, FVector(-20, 24, 100), LOCTEXT("TrunkOff", "Take the trunk down"), 270.0f, 85.0));
        Add(TakeUp(Trunk, FVector(44, 0, -16)));
        Add(Use(FText(), Porch + FVector(60, 130, 50), LOCTEXT("SetDown", "Set it down")));
        Add(PutDown(Trunk, nullptr, Porch + FVector(-90, 165, 20), 90.0f));
        if (bHonoured) { Add(Say({ TEXT("c1_02_archie_0020"), TEXT("c1_02_amos_0060"), TEXT("c1_02_archie_0030") })); }
        else
        {
            Add(Do([this]() { Caption(LOCTEXT("NoWave", "[June takes the chair in and shuts the door. Nathan lifts a hand, and follows her.]"), 5.0f); }));
            Add(Wait(5.0f));
        }
        Add(MountUp(LOCTEXT("GoHome", "Mount up and go home")));
        Add(Wait(1.0f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C1_03 A Receipt Is Not a Deed

void ATNWKOpeningDirector::BuildC1_03(FName Stage)
{
    const FVector Town = FPlaces::CountySeat;
    ATNWKGreyboxPerson* Bea = Person(TEXT("bea"));
    ATNWKGreyboxPerson* Nell = Person(TEXT("nell"));
    const auto Street = [this, Town]()
    {
        StageMercy(true, true);
        PlaceHorse(Town + FVector(200, 520, 0), 90.0f);
        ShowPerson(TEXT("nell"), Town + FVector(-300, 700, 0), 0.0f)->LookAt(Player());
        ShowPerson(TEXT("bea"), Town + FVector(-340, 840, 0), 0.0f)->LookAt(Player());
    };

    if (Stage == TEXT("ride"))
    {
        StageMercy(true, true);
        SetTime(10, 30);
        PlacePlayer(Town + FVector(80, -8600, 0), 90.0f);
        PlaceHorse(Town + FVector(260, -8350, 0), 90.0f);
        for (const TPair<ATNWKGreyboxPerson*, double>& Each : { TPair<ATNWKGreyboxPerson*, double>(Bea, -230.0), TPair<ATNWKGreyboxPerson*, double>(Nell, -480.0) })
        {
            Each.Key->SetActorHiddenInGame(false);
            Each.Key->Place(Town + FVector(Each.Value, -8300, 0), 90.0f);
            Each.Key->SetOnHorse(true);
        }
        Add(MountUp(LOCTEXT("MountTown", "Mount up. Blackwater is up the road")));
        Add(Do([this, Bea, Nell, Town]()
        {
            Escort = [this, Bea, Nell, Town](float)
            {
                int32 Place = 0;
                for (ATNWKGreyboxPerson* Rider : { Bea, Nell })
                {
                    const FVector Want(Town.X - 250.0 - 210.0 * Place, FMath::Min(PlayerLocation().Y + 120.0 - 220.0 * Place, Town.Y + 640.0 - 260.0 * Place), 0);
                    ++Place;
                    const double Behind = Want.Y - Rider->GetActorLocation().Y;
                    if (Behind > 100.0) { Rider->WalkTo(Want, static_cast<float>(FMath::Clamp(Behind * 0.9, 170.0, 1100.0))); }
                }
            };
        }));
        Add(RideTo(LOCTEXT("RideTown", "Ride into Blackwater with Bea and Nell"), Town + FVector(40, 560, 0), 380.0f,
            { TEXT("c1_03_bea_0010"), TEXT("c1_03_nell_0010"), TEXT("c1_03_bea_0020"), TEXT("c1_03_amos_0010"), TEXT("c1_03_bea_0030"), TEXT("c1_03_amos_0020") }));
        Add(GetDown(LOCTEXT("DownTown", "Get down outside the lawyer's")));
    }
    else if (Stage == TEXT("pike"))
    {
        if (CoverApi->IsCovered())
        {
            SetTime(11, 0);
            Street();
            PlacePlayer(Town + FVector(60, 760, 0), 160.0f);
        }
        Add(Do([this, Bea, Nell, Town]()
        {
            Escort = nullptr;
            for (ATNWKGreyboxPerson* Each : { Bea, Nell }) { Each->SetOnHorse(false); }
            Bea->WalkTo(Town + FVector(-330, 820, 0), 170.0f);
            Nell->WalkTo(Town + FVector(-320, 660, 0), 170.0f);
        }));
        Add(Use(LOCTEXT("ToPike", "Take Bea's receipt in to the lawyer"), Town + FVector(-560, 900, 120), LOCTEXT("GoInPike", "Go in"), 0.0f, 250.0f));
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("PikeTitle", "Harriet Pike");
        Card.Line = LOCTEXT("PikeLine", "Attorney, Blackwater");
        Add(Cover(Card, [this]()
        {
            StageMercy(true, true);
            SetTime(11, 20);
            const FVector In = FPlaces::PikeRoom;
            PlacePlayer(In + FVector(-95, -150, 0), 70.0f);
            ShowPerson(TEXT("pike"), In, 0.0f)->Sit(In + FVector(0, 172, 0), -90.0f);
            ShowPerson(TEXT("bea"), In + FVector(35, -28, 0), 90.0f)->LookAt(Person(TEXT("pike")));
            ShowPerson(TEXT("nell"), In + FVector(170, -40, 0), 110.0f)->LookAt(Person(TEXT("pike")));
        }));
        Add(Say({ TEXT("c1_03_pike_0010"), TEXT("c1_03_bea_0040"), TEXT("c1_03_pike_0020"), TEXT("c1_03_bea_0050"), TEXT("c1_03_pike_0030") }));
        Add(Use(LOCTEXT("LookBoth", "Look at the two papers side by side"), FPlaces::PikeRoom + FVector(-60, 70, 85), LOCTEXT("ReadBoth", "Look at them"), 1.0f, 190.0f));
        Add(Say({ TEXT("c1_03_bea_0060"), TEXT("c1_03_pike_0040"), TEXT("c1_03_bea_0070"), TEXT("c1_03_pike_0050") }));
        Add(Use(LOCTEXT("LeavePike", "Go back out to the street"), FPlaces::PikeRoom + FVector(0, -245, 110), LOCTEXT("GoOut", "Go out"), 0.0f, 170.0f));
    }
    else if (Stage == TEXT("dane"))
    {
        const auto Outside = [this, Town, Street]()
        {
            SetTime(12, 10);
            Street();
            PlacePlayer(Town + FVector(-330, 960, 0), 0.0f);
            ShowPerson(TEXT("dane"), Town + FVector(500, 900, 22), 180.0f)->LookAt(Player());
        };
        if (CoverApi->IsCovered()) { Outside(); }
        else { Add(Cover(FTNWKCoverCard(), Outside)); }
        Add(Do([this]() { Caption(LOCTEXT("DaneCalls", "[Across the street, the sheriff is holding his door open. He is looking at Amos.]"), 4.5f); }));
        Add(Use(LOCTEXT("ToDane", "See what the sheriff wants"), Town + FVector(560, 900, 120), LOCTEXT("GoInDane", "Go in"), 0.0f, 260.0f));
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("DaneTitle", "Hollis Dane");
        Card.Line = LOCTEXT("DaneLine", "County sheriff");
        Add(Cover(Card, [this]()
        {
            StageMercy(true, true);
            SetTime(12, 20);
            const FVector In = FPlaces::DaneRoom;
            PlacePlayer(In + FVector(-70, -140, 0), 80.0f);
            ShowPerson(TEXT("dane"), In + FVector(120, 20, 0), -120.0f)->LookAt(Player());
        }));
        Add(Say({ TEXT("c1_03_dane_0010") }));
        Add(Choose({ LOCTEXT("TellTruth", "Tell him some of it"), LOCTEXT("TellLie", "Tell him you build things") }, [this](int32 Option)
        {
            Commit(TEXT("c1_03.dane_answer"), FTNWKChoiceValue::MakeString(Option == 0 ? TEXT("limited_truth") : TEXT("lie")));
            Add(Option == 0 ? Say({ TEXT("c1_03_amos_0030"), TEXT("c1_03_dane_0020") }) : Say({ TEXT("c1_03_amos_0040"), TEXT("c1_03_dane_0030") }));
            Add(Say({ TEXT("c1_03_dane_0040") }));
            Add(Use(LOCTEXT("LeaveDane", "Leave while the door is open"), FPlaces::DaneRoom + FVector(0, -245, 110), LOCTEXT("GoOut", "Go out"), 0.0f, 170.0f));
        }));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C1_04 The Work We Promised

void ATNWKOpeningDirector::BuildC1_04(FName Stage)
{
    const FVector Press = FPlaces::Press;
    const FVector Spur = FPlaces::OldWagon;
    ATNWKGreyboxPerson* Nell = Person(TEXT("nell"));
    const FString Promise = Story->GetJournalState()->World().Flag(TEXT("c1_04.press_promise")).ToJsString();
    const bool bLate = Promise == TEXT("late");
    enum { Platen, Rollers, Disc, Spring };
    const auto Fitted = [this](int32 Index)
    {
        PressPieces[Index]->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
        PressPieces[Index]->SetActorHiddenInGame(false);
        PressPieces[Index]->SetActorLocationAndRotation(FPlaces::Press + PressParts[Index].At, PressParts[Index].Turn);
    };
    const auto Inside = [this, Press, bLate](bool bSpringFound)
    {
        StageMercy(true, true);
        SetTime(bLate ? 15 : 9, 30);
        ShowPerson(TEXT("nell"), Press + FVector(120, -60, 0), 170.0f)->LookAt(Player());
        PlacePlayer(FVector(20, 1010, 0), 80.0f);
        if (bSpringFound) { PressPieces[Spring]->SetActorHiddenInGame(false); PressPieces[Spring]->SetActorLocation(Press + FVector(95, -215, 6)); }
    };

    if (Stage == TEXT("scavenge"))
    {
        Inside(false);
        if (bLate) { Fitted(Rollers); }
        Add(bLate ? Say({ TEXT("c1_04_nell_0020"), TEXT("c1_04_amos_0020"), TEXT("c1_04_nell_0030") }) : Say({ TEXT("c1_04_nell_0010"), TEXT("c1_04_amos_0010") }));
        Add(Use(LOCTEXT("LookParts", "See what the press came with"), Press + PressParts[Disc].Loose + FVector(0, 0, 20), LOCTEXT("PickDisc", "Pick up the ink disc"), 0.0f, 170.0f));
        Add(Say({ TEXT("c1_04_amos_0030"), TEXT("c1_04_nell_0040"), TEXT("c1_04_amos_0040"), TEXT("c1_04_nell_0050"), TEXT("c1_04_amos_0050") }));
        Add(Use(LOCTEXT("FindSpring", "Get a spring off the old wagon by the spur"), Spur + FVector(0, 0, 60), LOCTEXT("Unbolt", "Work the spring loose"), 2.0f, 240.0f));
        Add(TakeUp(PressPieces[Spring], FVector(40, 0, 4)));
        Add(Use(LOCTEXT("BringSpring", "Take the spring back to Nell"), Press + FVector(95, -170, 40), LOCTEXT("PutSpring", "Put it with the rest"), 0.0f, 190.0f));
        Add(PutDown(PressPieces[Spring], nullptr, Press + FVector(95, -215, 6), 30.0f));
    }
    else if (Stage == TEXT("clean_type"))
    {
        if (CoverApi->IsCovered()) { Inside(true); if (bLate) { Fitted(Rollers); } }
        Add(Do([Nell]() { Nell->WalkTo(FPlaces::TypeCase + FVector(95, -45, 0), 130.0f); }));
        const FText Clean = LOCTEXT("CleanType", "Clean the type with Nell");
        Add(Use(Clean, FPlaces::TypeCase + FVector(0, -40, 95), LOCTEXT("ScrubA", "Scrub the first tray"), 1.6f, 150.0f));
        Add(Say({ TEXT("c1_04_nell_0060"), TEXT("c1_04_amos_0060") }));
        Add(Use(Clean, FPlaces::TypeCase + FVector(0, -40, 95), LOCTEXT("ScrubB", "Do the small letters"), 1.6f, 150.0f));
    }
    else if (Stage == TEXT("assemble"))
    {
        if (CoverApi->IsCovered()) { Inside(true); if (bLate) { Fitted(Rollers); } }
        Add(Do([Nell, Press]() { Nell->WalkTo(Press + FVector(125, 20, 0), 130.0f); }));
        const FText Build = LOCTEXT("PutTogether", "Put the press together");
        const auto Fit = [this, Build, Press, Fitted](int32 Index, const FText& Take, const FText& Set, const FVector& From)
        {
            Add(Use(Build, From + FVector(0, 0, 20), Take, 0.0f, 150.0f));
            Add(TakeUp(PressPieces[Index], FVector(42, 0, 0)));
            Add(Use(Build, Press + FVector(0, -40, 100), Set, 1.2f, 150.0f));
            Add(Do([this, Index, Fitted]()
            {
                bCarrying = false;
                Fitted(Index);
                Sound->PlayAt(ETNWKSynthSound::Knock, FPlaces::Press + FVector(0, 0, 110), 0.5f, 0.8f);
            }));
        };
        Fit(Spring, LOCTEXT("TakeSpring", "Take the spring"), LOCTEXT("SeatSpring", "Seat the spring"), Press + FVector(95, -215, 0));
        Fit(Platen, LOCTEXT("TakePlaten", "Lift the platen"), LOCTEXT("HangPlaten", "Hang the platen on it"), Press + PressParts[Platen].Loose);
        if (!bLate) { Fit(Rollers, LOCTEXT("TakeRollers", "Take the rollers"), LOCTEXT("SetRollers", "Set the rollers"), Press + PressParts[Rollers].Loose); }
        Fit(Disc, LOCTEXT("TakeDisc", "Take the cracked disc"), LOCTEXT("PinDisc", "Pin the disc, crack and all"), Press + PressParts[Disc].Loose);
    }
    else if (Stage == TEXT("print"))
    {
        if (CoverApi->IsCovered()) { Inside(true); }
        for (int32 Index = 0; Index < PressPieces.Num(); ++Index) { PressPieces[Index]->SetActorHiddenInGame(true); }
        PressFrame->SetActorHiddenInGame(true);
        PressWhole->SetActorHiddenInGame(false);
        const FText Print = LOCTEXT("PrintIt", "Print Mercy's first notice");
        Add(Use(Print, Press + FVector(0, -40, 110), LOCTEXT("InkIt", "Ink the type"), 1.4f, 150.0f));
        Add(Use(Print, Press + FVector(0, -40, 110), LOCTEXT("PullBar", "Pull the bar"), 1.2f, 150.0f));
        Add(Do([this, Nell]()
        {
            Sound->PlayAt(ETNWKSynthSound::Paper, FPlaces::Press + FVector(0, 0, 110), 0.7f);
            Sheet->SetActorHiddenInGame(false);
            Nell->LookAt(Sheet);
        }));
        Add(Wait(1.2f));
        Add(Do([this, Nell]() { Nell->LookAt(Player()); }));
        Add(Say({ TEXT("c1_04_nell_0070"), TEXT("c1_04_amos_0070"), TEXT("c1_04_nell_0080") }));
        Add(Wait(1.0f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C1_05 A Polite Eviction

void ATNWKOpeningDirector::BuildC1_05(FName Stage)
{
    const FVector At = FPlaces::YardTable;
    const FVector Apart = FPlaces::Apart;
    static const TCHAR* const Escorts[] = { TEXT("suit"), TEXT("suit_2"), TEXT("suit_3"), TEXT("suit_4") };
    ATNWKGreyboxPerson* Harker = Person(TEXT("harker"));
    ATNWKGreyboxPerson* Bea = Person(TEXT("bea"));
    const auto Yard = [this, At]()
    {
        StageMercy(true, true);
        SetTime(12, 0);
        Table->SetActorLocationAndRotation(At, FRotator(0, 0, 0)); // Bea had it carried out: she does her business in the open.
        TableYaw = 0.0f;
        Coach->StopNow();
        Coach->SetActorLocationAndRotation(FVector(-500, -1700, 0), FRotator(0, 25, 0));
        ShowPerson(TEXT("bea"), At, 90.0f)->Sit(At + FVector(0, 80, 0), -90.0f);
        ShowPerson(TEXT("nell"), At + FVector(170, 170, 0), -110.0f);
        ShowPerson(TEXT("rosa"), At + FVector(-190, 160, 0), -70.0f);
        ShowPerson(TEXT("silas"), At + FVector(-470, 90, 0), -20.0f);
        ShowPerson(TEXT("tom"), At + FVector(-340, 330, 0), -70.0f);
    };
    const auto AtTable = [this, At, Harker]()
    {
        Harker->SetActorHiddenInGame(false);
        Harker->Sit(At + FVector(0, -85, 0), 90.0f);
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Escorts); ++Index) { ShowPerson(Escorts[Index], At + FVector(-240 + 160 * Index, -330 - 30 * (Index % 2), 0), 90.0f); }
    };

    if (Stage == TEXT("arrival"))
    {
        Yard();
        PlacePlayer(At + FVector(-330, 40, 0), -60.0f);
        const FVector From(-330, -1330, 0);
        ShowPerson(TEXT("harker"), From, 70.0f);
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Escorts); ++Index) { ShowPerson(Escorts[Index], From + FVector(-190 + 130 * Index, -170, 0), 70.0f); }
        Add(Do([this, At, Harker]()
        {
            Harker->WalkTo(At + FVector(20, -160, 0), 165.0f);
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(Escorts); ++Index) { Person(Escorts[Index])->WalkTo(At + FVector(-240 + 160 * Index, -330 - 30 * (Index % 2), 0), 165.0f); }
            Caption(LOCTEXT("FiveMen", "[A company coach, and five men in good coats. None of them hurries.]"), 5.0f);
        }));
        Add(GoTo(LOCTEXT("MeetHarker", "Meet Harker's party at Bea's table"), At + FVector(-190, -20, 0), 150.0f));
        Add(Until(FText(), [Harker, Waited = MakeShared<float>(0.0f)](float DeltaSeconds) { return !Harker->IsWalking() || (*Waited += DeltaSeconds) > 14.0f; }));
        Add(Do(AtTable));
        Add(Say({ TEXT("c1_05_harker_0010"), TEXT("c1_05_bea_0010"), TEXT("c1_05_harker_0020") }));
    }
    else if (Stage == TEXT("offer"))
    {
        if (CoverApi->IsCovered()) { Yard(); AtTable(); PlacePlayer(At + FVector(-190, -20, 0), 0.0f); }
        Add(Do([this, At, Apart, Harker]()
        {
            Caption(LOCTEXT("WordWith", "[Harker gives Bea a minute to think, and nods Amos aside.]"), 5.0f);
            Harker->Place(At + FVector(110, -130, 0), 0.0f);
            Harker->WalkTo(Apart, 235.0f);
        }));
        Add(GoTo(LOCTEXT("HearHarker", "Hear Harker out, away from the others"), Apart + FVector(-110, -60, 0), 190.0f));
        Add(Until(FText(), [this, Harker, Apart, Waited = MakeShared<float>(0.0f)](float DeltaSeconds)
        {
            if (FVector::Dist2D(Harker->GetActorLocation(), Apart) > 150.0 && (*Waited += DeltaSeconds) < 20.0f) { return false; }
            Harker->LookAt(Player());
            return true;
        }));
        Add(Say({ TEXT("c1_05_harker_0050"), TEXT("c1_05_amos_0010"), TEXT("c1_05_harker_0060"), TEXT("c1_05_amos_0020"), TEXT("c1_05_harker_0070"), TEXT("c1_05_amos_0030"), TEXT("c1_05_harker_0080") }));
    }
    else if (Stage == TEXT("negotiate"))
    {
        if (CoverApi->IsCovered()) { Yard(); PlacePlayer(Apart + FVector(-200, -160, 0), -130.0f); }
        Add(Do([this, At, Harker, AtTable]()
        {
            const FVector Was = Harker->GetActorLocation();
            AtTable();
            Harker->SetActorHiddenInGame(false);
            if (FVector::Dist2D(Was, At) > 600.0 && !CoverApi->IsCovered())
            {
                Harker->Place(Was, 200.0f);
                Harker->LookAt(nullptr);
                Harker->WalkTo(At + FVector(110, -130, 0), 260.0f);
            }
        }));
        Add(GoTo(LOCTEXT("BackToTable", "Go back to the table. Let Bea do the talking"), At + FVector(210, 30, 0), 170.0f));
        Add(Until(FText(), [Harker, Waited = MakeShared<float>(0.0f)](float DeltaSeconds) { return !Harker->IsWalking() || (*Waited += DeltaSeconds) > 14.0f; }));
        Add(Do(AtTable));
        Add(Say({ TEXT("c1_05_bea_0020"), TEXT("c1_05_harker_0030"), TEXT("c1_05_bea_0030"), TEXT("c1_05_harker_0040"), TEXT("c1_05_bea_0040") }));
        Add(Do([this, At, Harker]()
        {
            Harker->Place(At + FVector(40, -170, 0), -110.0f);
            Harker->LookAt(nullptr);
            Harker->WalkTo(FVector(-330, -1430, 0), 165.0f);
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(Escorts); ++Index) { Person(Escorts[Index])->WalkTo(FVector(-520 + 130 * Index, -1600, 0), 165.0f); }
            Caption(LOCTEXT("SeventyFive", "[Seventy-five days. Harker puts his gloves back on.]"), 4.5f);
        }));
        Add(Wait(4.5f));
        Add(Do([this, Bea, At]() { Bea->Place(At + FVector(95, 95, 0), -40.0f); Bea->LookAt(Player()); }));
        Add(Say({ TEXT("c1_05_bea_0050"), TEXT("c1_05_amos_0040"), TEXT("c1_05_bea_0060"), TEXT("c1_05_amos_0050") }));
        Add(Wait(1.5f));
    }
}

#undef LOCTEXT_NAMESPACE
