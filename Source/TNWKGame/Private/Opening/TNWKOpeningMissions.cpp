// The steps of P01, P02 and C1_01, one function per mission. Lines come from docs/DIALOGUE_DRAFT.md by ID.

#include "Opening/TNWKOpeningDirector.h"

#include "Cover/TNWKCoverSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Horse/TNWKHorse.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Opening/TNWKGreybox.h"
#include "Opening/TNWKOpeningBlaze.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Opening/TNWKOpeningSound.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Script/TNWKMissionDirector.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

#define LOCTEXT_NAMESPACE "TNWKOpening"

using FPlaces = FTNWKOpeningPlaces;

namespace
{
    constexpr double TableReach = 125.0; // From the table's middle to whoever carries that end.

    struct FSeat { const TCHAR* Who; FVector At; float Yaw; };
    // Four sides of the table at TableHome; Amos has his own place (AmosSeat).
    const FSeat SupperSeats[] = {
        { TEXT("nell"), FVector(-125, 1125, 0), 180.0f },
        { TEXT("rosa"), FVector(-125, 1255, 0), 180.0f },
        { TEXT("tom"), FVector(-295, 1125, 0), 0.0f },
        { TEXT("bea"), FVector(-295, 1190, 0), 0.0f },
        { TEXT("silas"), FVector(-295, 1255, 0), 0.0f },
        { TEXT("june"), FVector(-210, 1065, 0), 90.0f },
        { TEXT("nathan"), FVector(-210, 1315, 0), -90.0f },
        { TEXT("archie"), FVector(-95, 1050, 0), 120.0f }
    };
}

// ---------------------------------------------------------------------------------------------------------------
// Staging

void ATNWKOpeningDirector::QuietBlackCreek()
{
    if (Blaze)
    {
        Blaze->SetDoorOpen(false);
        Blaze->SetLevel(0.0f, true);
    }
    if (Girl) { Girl->SetVisibility(false, true); }
}

void ATNWKOpeningDirector::StageMercy(bool bDoorOff, bool bTableInside)
{
    QuietBlackCreek();
    // Everyone who is not in this scene waits out of sight; each builder shows who it needs.
    for (const TPair<FName, TObjectPtr<ATNWKGreyboxPerson>>& Each : People)
    {
        Each.Value->SetActorHiddenInGame(true);
        Each.Value->LookAt(nullptr);
        Each.Value->Place(FVector(0, -90000, 0), 0.0f);
        Each.Value->SetOnHorse(false);
    }
    if (bDoorOff)
    {
        Door->SetActorLocationAndRotation(FVector(-185, 861, 0), FRotator(0, 0, 6)); // Leaning on the wall outside.
    }
    else
    {
        Door->SetActorLocationAndRotation(FPlaces::Doorway + FVector(-42, 6, 0), FRotator(0, 88, 0)); // Open, on its pins.
    }
    TableYaw = 90.0f;
    Table->SetActorLocationAndRotation(bTableInside ? FPlaces::TableHome : FPlaces::TableStart, FRotator(0, TableYaw, 0));
    SupperThings->SetActorHiddenInGame(true);
    CalendarMark->SetActorHiddenInGame(Story->GetJournalState()->World().Status(TEXT("P01")) != EStoryMissionStatus::Complete);
    Strongbox->SetActorHiddenInGame(true);
    Wagon->StopNow();
    Wagon->SetActorLocationAndRotation(FPlaces::MercyWagon, FRotator(0, 90, 0));
    if (!Player() || !Player()->IsMounted())
    {
        PlaceHorse(FPlaces::MercyWagon + FVector(420, -250, 0), 90.0f);
    }
}

void ATNWKOpeningDirector::SeatSupper(bool bPlayerToo)
{
    for (const FSeat& Seat : SupperSeats)
    {
        ATNWKGreyboxPerson* Someone = Person(Seat.Who);
        Someone->SetActorHiddenInGame(false);
        Someone->Sit(Seat.At, Seat.Yaw, Seat.Who == FString(TEXT("archie")) ? 40.0f : 46.0f);
    }
    SupperThings->SetActorHiddenInGame(false);
    if (bPlayerToo)
    {
        SeatPlayer(FPlaces::AmosSeat, 180.0f);
        bCameraStale = true;
    }
}

void ATNWKOpeningDirector::SeatFireside(FName Completed)
{
    const bool bFirst = Completed == FName(TEXT("P01"));
    const FVector Left = FPlaces::Fire + FVector(-150, 85, 0);
    const FVector Right = FPlaces::Fire + FVector(120, 125, 0);
    for (const TPair<const TCHAR*, FVector>& Each : { TPair<const TCHAR*, FVector>(bFirst ? TEXT("rosa") : TEXT("bea"), Left), TPair<const TCHAR*, FVector>(bFirst ? TEXT("tom") : TEXT("nathan"), Right) })
    {
        ATNWKGreyboxPerson* Someone = Person(Each.Key);
        Someone->SetActorHiddenInGame(false);
        Someone->Sit(Each.Value, static_cast<float>((FPlaces::Fire - Each.Value).Rotation().Yaw), 42.0f);
    }
}

void ATNWKOpeningDirector::UpdateWagonEscort(double StopY)
{
    // Rosa keeps level with Amos: a little ahead, waiting if he falls behind, never past the stop.
    const double WagonY = Wagon->GetActorLocation().Y;
    const double Left = StopY - WagonY;
    const double Ahead = WagonY - PlayerLocation().Y;
    float Speed = Ahead > 1400.0 ? 0.0f : Ahead > 700.0 ? 220.0f : Ahead > -300.0 ? 360.0f : 480.0f;
    // Braking distance at 220 cm/s each second.
    if (Left <= FMath::Square(Wagon->GetSpeed()) / 440.0 + 20.0) { Speed = 0.0f; }
    Wagon->SetTargetSpeed(Speed);
}

// ---------------------------------------------------------------------------------------------------------------
// Special steps

FTNWKOpeningStep ATNWKOpeningDirector::CarryTable(const FText& Objective, const FVector& Destination, float Radius)
{
    FTNWKOpeningStep Step;
    Step.Objective = Objective;
    const TSharedRef<FTNWKLocomotionIntent> Wanted = MakeShared<FTNWKLocomotionIntent>();
    Step.Begin = [this, Wanted, Destination]()
    {
        bCarrying = true;
        Person(TEXT("nell"))->LookAt(nullptr);
        Player()->LocomotionIntentHandler.BindLambda([Wanted](const FTNWKLocomotionIntent& Intent) { *Wanted = Intent; });
        ShowMarker(0, Destination + FVector(0, 0, 190));
    };
    Step.Tick = [this, Wanted, Destination, Radius](float DeltaSeconds)
    {
        ATNWKPlayerCharacter* Amos = Player();
        const auto Along = [](float Yaw) { return FRotator(0, Yaw, 0).Vector(); };
        const auto Blocked = [this, Amos, &Along](const FVector& Feet, float Yaw)
        {
            // A little smaller than the table and Nell, so a scrape is allowed and a wall is not.
            const FVector Middle = Feet + Along(Yaw) * (TableReach + 30.0) + FVector(0, 0, 60);
            FCollisionQueryParams Params(SCENE_QUERY_STAT(TNWKCarry), false, Amos);
            return GetWorld()->OverlapBlockingTestByChannel(Middle, FRotator(0, Yaw, 0).Quaternion(), ECC_WorldStatic, FCollisionShape::MakeBox(FVector(105, 30, 40)), Params);
        };
        const FVector Feet = Amos->GetActorLocation() - FVector(0, 0, 88);

        float Turned = TableYaw;
        if (Wanted->Magnitude > 0.0f)
        {
            // Two people and a table swing slowly towards where Amos is going; walking backwards does not spin it.
            const float Heading = static_cast<float>(Wanted->WorldDirection.Rotation().Yaw);
            const float Off = FMath::FindDeltaAngleDegrees(TableYaw, Heading);
            if (FMath::Abs(Off) < 125.0f)
            {
                Turned = TableYaw + FMath::Clamp(Off, -95.0f * DeltaSeconds, 95.0f * DeltaSeconds);
            }
            if (!Blocked(Feet, Turned)) { TableYaw = Turned; }

            const FVector Stride = Wanted->WorldDirection * 26.0;
            UCharacterMovementComponent* Move = Amos->GetCharacterMovement();
            Move->MaxWalkSpeed = 185.0f;
            for (const FVector& Try : { Stride, FVector(Stride.X, 0, 0), FVector(0, Stride.Y, 0) })
            {
                if (!Try.IsNearlyZero(4.0) && !Blocked(Feet + Try, TableYaw))
                {
                    Amos->AddMovementInput(Try.GetSafeNormal(), 1.0f);
                    break;
                }
            }
        }
        const FVector Middle = Feet + Along(TableYaw) * TableReach;
        const double Bob = 24.0 + (Amos->GetVelocity().Size2D() > 20.0 ? 1.5 * FMath::Sin(GetWorld()->GetTimeSeconds() * 8.0) : 0.0);
        Table->SetActorLocationAndRotation(FVector(Middle.X, Middle.Y, Bob), FRotator(0, TableYaw, 0));
        ATNWKGreyboxPerson* Nell = Person(TEXT("nell"));
        const FVector NellAt = Middle + Along(TableYaw) * TableReach;
        Nell->SetActorLocationAndRotation(FVector(NellAt.X, NellAt.Y, 0), FRotator(0, TableYaw + 180.0f, 0));
        Nell->GetFigure()->SetPose(ETNWKGreyPose::Carry);

        // Automated play walks to where Amos stands when the table is at the mark, square to it.
        Goal.MoveTo = RouteTo(Feet, Destination - Along(90.0f) * TableReach);
        Goal.StopWithin = 12.0f;
        if (FVector::Dist2D(Middle, Destination) > Radius)
        {
            return false;
        }
        Amos->LocomotionIntentHandler.Unbind();
        Amos->GetCharacterMovement()->StopMovementImmediately();
        HideMarkers();
        bCarrying = false;
        Nell->GetFigure()->SetPose(ETNWKGreyPose::Stand);
        return true;
    };
    return Step;
}

FTNWKOpeningStep ATNWKOpeningDirector::RideTo(const FText& Objective, const FVector& Destination, float Radius, TArray<FName> Lines)
{
    FTNWKOpeningStep Step;
    Step.Objective = Objective;
    const TSharedRef<FTNWKConversationHandle> Handle = MakeShared<FTNWKConversationHandle>();
    Step.Begin = [this, Destination, Handle, Lines = MoveTemp(Lines)]()
    {
        ShowMarker(0, Destination + FVector(0, 0, 330));
        if (!Lines.IsEmpty()) { *Handle = Talk(Lines); }
    };
    Step.Tick = [this, Destination, Radius, Handle](float)
    {
        Goal.MoveTo = Destination;
        Goal.StopWithin = Radius * 0.6f;
        if (FVector::Dist2D(PlayerLocation(), Destination) > Radius || IsTalking(*Handle))
        {
            return false; // Arriving early lets the talk finish.
        }
        HideMarkers();
        return true;
    };
    return Step;
}

FTNWKOpeningStep ATNWKOpeningDirector::Scuffle(const FText& Objective)
{
    // Two men, two shoves each, no weapon and no meter. A shove lands or it does not; tapping faster changes nothing.
    FTNWKOpeningStep Step;
    Step.Objective = Objective;
    struct FFight { int32 Shoved[2] = { 0, 0 }; float Reel[2] = { 0, 0 }; float Ready = 0.0f; };
    const TSharedRef<FFight> Fight = MakeShared<FFight>();
    Step.Begin = [this]() { bScuffling = true; };
    Step.Tick = [this, Fight](float DeltaSeconds)
    {
        const FName Names[2] = { TEXT("road_man"), TEXT("road_man_2") };
        Fight->Ready -= DeltaSeconds;
        int32 Nearest = INDEX_NONE;
        double Best = 1.0e9;
        for (int32 Index = 0; Index < 2; ++Index)
        {
            ATNWKGreyboxPerson* Man = Person(Names[Index]);
            if (Fight->Shoved[Index] >= 2) { continue; }
            Fight->Reel[Index] -= DeltaSeconds;
            const FVector To = PlayerLocation() - Man->GetActorLocation();
            if (Fight->Reel[Index] <= 0.0f && To.Size2D() > 130.0)
            {
                Man->WalkTo(FVector(PlayerLocation().X, PlayerLocation().Y, 0) - To.GetSafeNormal2D() * 110.0, 95.0f);
            }
            if (To.Size2D() < Best) { Best = To.Size2D(); Nearest = Index; }
        }
        if (Nearest == INDEX_NONE)
        {
            bScuffling = false;
            Hud->ClearPrompt();
            return true;
        }
        ATNWKGreyboxPerson* Man = Person(Names[Nearest]);
        Goal.MoveTo = Man->GetActorLocation();
        Goal.StopWithin = 130.0f;
        const bool bClose = Best < 190.0 && Fight->Ready <= 0.0f && Fight->Reel[Nearest] <= 0.0f;
        if (!bClose)
        {
            Hud->ClearPrompt();
            return false;
        }
        FTNWKPlayPrompt Prompt;
        Prompt.Verb = LOCTEXT("Shove", "Shove");
        Hud->SetPrompt(Prompt);
        Goal.bTapPrimary = true;
        if (Input().bPrimaryPressed)
        {
            Fight->Ready = 0.5f;
            Fight->Reel[Nearest] = 1.1f;
            const FVector Away = (Man->GetActorLocation() - PlayerLocation()).GetSafeNormal2D();
            const bool bBeaten = ++Fight->Shoved[Nearest] >= 2;
            const FVector To = Man->GetActorLocation() + Away * (bBeaten ? 5000.0 : 190.0);
            Man->WalkTo(FVector(To.X, To.Y, 0), bBeaten ? 460.0f : 420.0f);
        }
        return false;
    };
    return Step;
}

FTNWKOpeningStep ATNWKOpeningDirector::StopCoachAtTree()
{
    return Until(LOCTEXT("FellTree", "Fell the tree across the road before the coach reaches it"), [this, Held = MakeShared<float>(0.0f), bWorking = MakeShared<bool>(false)](float DeltaSeconds)
    {
        const FVector Base = FPlaces::Pass + FVector(-520, FPlaces::TreeY, 0);
        const double CoachY = Coach->GetLeadLocation().Y;
        if (bTreeDown)
        {
            Goal = FTNWKOpeningGoal();
            // Slow to a stop short of the trunk.
            const double Left = CoachY - (FPlaces::Pass.Y + FPlaces::TreeY + 320.0);
            Coach->SetTargetSpeed(Left <= FMath::Square(Coach->GetSpeed()) / 440.0 + 30.0 ? 0.0f : 620.0f);
            return Coach->GetSpeed() <= 1.0f && Left < 500.0;
        }
        Coach->SetTargetSpeed(620.0f);
        if (CoachY < FPlaces::Pass.Y + FPlaces::CoachGoneY)
        {
            Hud->ClearPrompt();
            HideMarkers();
            Missions->RaiseFailure(TEXT("coach_escapes"));
            return false;
        }
        ShowMarker(0, Base + FVector(0, 0, 210));
        if (bFailCoach && Restarts == 0) { return false; }
        const bool bNear = FVector::Dist2D(PlayerLocation(), Base) < 240.0 && !Player()->IsMounted();
        Goal.MoveTo = Base + FVector(-110, -60, 0);
        Goal.bHoldPrimary = bNear;
        if (!bNear)
        {
            *Held = 0.0f;
            *bWorking = false;
            Hud->ClearPrompt();
            return false;
        }
        // The cut stays: stopping to look up the road costs nothing but the time.
        const float Seconds = HoldTime(3.0f);
        if (IsWorking(*bWorking)) { *Held += DeltaSeconds; }
        FTNWKPlayPrompt Prompt;
        Prompt.Verb = LOCTEXT("Chop", "Chop through");
        Prompt.bHold = true;
        Prompt.Progress = FMath::Min(1.0f, *Held / Seconds);
        Hud->SetPrompt(Prompt);
        if (*Held >= Seconds)
        {
            bTreeDown = true;
            Hud->ClearPrompt();
            HideMarkers();
            Tree->SetActorRotation(FRotator(-88, 0, 0)); // Falls along +X, across the road.
        }
        return false;
    });
}

FTNWKOpeningStep ATNWKOpeningDirector::StopCoachOnTheBend()
{
    return Until(LOCTEXT("TakeBridle", "Take the lead horse's bridle while the coach is slow on the bend"), [this, Held = MakeShared<float>(0.0f), bWorking = MakeShared<bool>(false), bCaught = MakeShared<bool>(false)](float DeltaSeconds)
    {
        const double CoachY = Coach->GetLeadLocation().Y - FPlaces::Pass.Y;
        if (*bCaught)
        {
            Goal = FTNWKOpeningGoal();
            Coach->SetTargetSpeed(0.0f);
            return Coach->GetSpeed() <= 1.0f;
        }
        const bool bSlow = CoachY < 17500.0 && CoachY > 12900.0;
        Coach->SetTargetSpeed(bSlow ? 170.0f : 620.0f);
        if (CoachY < FPlaces::CoachGoneY)
        {
            Hud->ClearPrompt();
            HideMarkers();
            Missions->RaiseFailure(TEXT("coach_escapes"));
            return false;
        }
        const FVector Lead = Coach->GetLeadLocation();
        ShowMarker(0, Lead + FVector(0, 0, 260));
        if (bFailCoach && Restarts == 0) { return false; }
        const bool bNear = FVector::Dist2D(PlayerLocation(), Lead) < 480.0;
        // Wait beside the bend, then close in.
        Goal.MoveTo = bSlow ? FVector(Lead.X + 200.0, Lead.Y - 100.0, 0) : FPlaces::Pass + FVector(330, 15300, 0);
        Goal.StopWithin = bSlow ? 200.0f : 260.0f;
        Goal.bHoldPrimary = bNear;
        if (!bNear)
        {
            *Held = 0.0f;
            *bWorking = false;
            Hud->ClearPrompt();
            return false;
        }
        const float Seconds = HoldTime(1.0f);
        *Held = IsWorking(*bWorking) ? *Held + DeltaSeconds : 0.0f;
        FTNWKPlayPrompt Prompt;
        Prompt.Verb = LOCTEXT("Bridle", "Take the bridle");
        Prompt.bHold = true;
        Prompt.Progress = FMath::Min(1.0f, *Held / Seconds);
        Hud->SetPrompt(Prompt);
        if (*Held >= Seconds)
        {
            *bCaught = true;
            Hud->ClearPrompt();
            HideMarkers();
        }
        return false;
    });
}

// ---------------------------------------------------------------------------------------------------------------
// P01 A Table for Seven

void ATNWKOpeningDirector::BuildP01(FName Stage)
{
    const auto Show = [this](const TCHAR* Who, const FVector& At, float Yaw)
    {
        Person(Who)->SetActorHiddenInGame(false);
        Person(Who)->Place(At, Yaw);
    };
    ATNWKGreyboxPerson* Nell = Person(TEXT("nell"));

    if (Stage == TEXT("carry"))
    {
        StageMercy(false, false);
        SetTime(16, 30);
        PlacePlayer(FPlaces::TableStart + FVector(-60, -420, 0), 80.0f);
        Show(TEXT("nell"), FPlaces::TableStart + FVector(0, TableReach, 0), -90.0f);
        Show(TEXT("bea"), FVector(420, 620, 0), 180.0f);
        Show(TEXT("june"), FVector(520, 560, 0), 160.0f);
        Show(TEXT("tom"), FVector(1080, 60, 0), 190.0f);
        Show(TEXT("silas"), FVector(-560, 470, 0), -60.0f);
        Show(TEXT("nathan"), FVector(-640, 420, 0), 0.0f);
        Show(TEXT("archie"), FVector(560, 470, 0), 140.0f);
        Show(TEXT("rosa"), FPlaces::MercyWagon + FVector(170, 60, 0), 0.0f);
        for (const TCHAR* Who : { TEXT("nell"), TEXT("archie") }) { Person(Who)->LookAt(Player()); }

        Add(Use(LOCTEXT("TakeEnd", "Take the other end of the table"), FPlaces::TableStart + FVector(0, -100, 70), LOCTEXT("TakeEndVerb", "Take this end")));
        Add(Do([this]()
        {
            const FVector Feet = Table->GetActorLocation() - FVector(0, TableReach, 0);
            StandPlayer(Feet, 90.0f);
        }));
        Add(CarryTable(LOCTEXT("Carry", "Carry the table across the yard with Nell"), FPlaces::TableAtDoor, 75.0f));
    }
    else if (Stage == TEXT("doorway"))
    {
        // On its edge and into the frame, where it sticks.
        Add(Do([this, Nell]()
        {
            // Out to the clear side of the door, where Amos (and the camera) can see who is talking.
            Nell->WalkTo(FVector(230, 790, 0), 190.0f);
            Nell->LookAt(Player());
        }));
        Add(Slide(Table, FTransform(FRotator(0, 90, 64), FVector(30, 800, 22)), 1.2f));
        Add(Say({ TEXT("p01_nell_0010"), TEXT("p01_amos_0010"), TEXT("p01_nell_0020"), TEXT("p01_amos_0020"), TEXT("p01_nell_0030") }));
        Add(Slide(Table, FTransform(FRotator(0, 90, 118), FVector(-32, 800, 78)), 0.9f));
        Add(Say({ TEXT("p01_amos_0030"), TEXT("p01_nell_0040"), TEXT("p01_amos_0040") }));
        Add(Slide(Table, FTransform(FRotator(0, 90, 0), FPlaces::TableAtDoor - FVector(150, 60, 0)), 1.1f));
        Add(Say({ TEXT("p01_amos_0050"), TEXT("p01_nell_0050"), TEXT("p01_amos_0060") }));
        Add(Use(LOCTEXT("Pins", "Take the door off its pins"), FPlaces::Doorway + FVector(-42, -20, 175), LOCTEXT("TopPin", "Lift the top pin"), 0.8f, 230.0f));
        Add(Slide(Door, FTransform(FRotator(3, 88, 0), FPlaces::Doorway + FVector(-42, 6, 0)), 0.3f));
        Add(Use(FText(), FPlaces::Doorway + FVector(-42, -20, 45), LOCTEXT("BottomPin", "Lift the bottom pin"), 0.8f, 230.0f));
        Add(Slide(Door, FTransform(FRotator(0, 20, 0), FVector(-120, 800, 6)), 0.9f));
        Add(Slide(Door, FTransform(FRotator(0, 0, 6), FVector(-185, 861, 0)), 0.7f));
        Add(Say({ TEXT("p01_nell_0060"), TEXT("p01_amos_0070") }));
        Add(Use(LOCTEXT("Again", "Bring the table in"), FPlaces::TableAtDoor + FVector(-150, -130, 70), LOCTEXT("TakeEndVerb2", "Take this end")));
        Add(Do([this, Nell]()
        {
            TableYaw = 90.0f;
            StandPlayer(FPlaces::TableAtDoor - FVector(0, TableReach + 20.0, 0), 90.0f);
            Nell->WalkTo(FPlaces::TableAtDoor + FVector(0, TableReach - 20.0, 0), 330.0f);
        }));
        Add(Slide(Table, FTransform(FRotator(0, 90, 0), FPlaces::TableAtDoor - FVector(0, 20, 0)), 0.8f));
        Add(CarryTable(FText(), FPlaces::Doorway + FVector(0, 200, 0), 80.0f));
        Add(Do([this, Nell]()
        {
            Nell->WalkTo(FVector(30, 1390, 0));
            Nell->LookAt(Player());
        }));
        Add(Slide(Table, FTransform(FRotator(0, 90, 0), FPlaces::TableHome), 1.4f));
    }
    else if (Stage == TEXT("level"))
    {
        const FTransform Level(FRotator(0, 90, 0), FPlaces::TableHome);
        const FTransform Tipped(FRotator(2.2, 90, 1.4), FPlaces::TableHome);
        Add(GoTo(LOCTEXT("StepIn", "Step inside"), FVector(30, 1170, 0), 110.0f));
        Add(Slide(Table, Tipped, 0.35f));
        Add(Slide(Table, Level, 0.35f));
        Add(Slide(Table, Tipped, 0.35f));
        Add(Say({ TEXT("p01_nell_0070"), TEXT("p01_amos_0080"), TEXT("p01_nell_0080"), TEXT("p01_amos_0090") }));
        Add(Do([Nell]() { Nell->WalkTo(FVector(-300, 1150, 0)); }));
        Add(Use(LOCTEXT("Lift", "Lift the short corner so Nell can level it"), FPlaces::TableHome + FVector(45, 75, 70), LOCTEXT("LiftVerb", "Lift the corner"), 1.2f));
        Add(Slide(Table, Level, 0.5f));
        Add(Say({ TEXT("p01_nell_0090"), TEXT("p01_amos_0100"), TEXT("p01_nell_0100"), TEXT("p01_amos_0110") }));
    }
    else if (Stage == TEXT("supper"))
    {
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("SupperTitle", "Supper");
        Card.Line = LOCTEXT("SupperLine", "The same evening");
        Add(Cover(Card, [this]()
        {
            StageMercy(true, true);
            SetTime(20, 15); // Under lamps, the afterglow gone from over the slatted roof.
            SeatSupper(false);
            PlacePlayer(FPlaces::StoveAt + FVector(-190, 40, 0), -10.0f);
        }));
        const FText Pour = LOCTEXT("Pour", "Pour coffee for Bea, Nathan and Rosa");
        Add(Use(Pour, FPlaces::StoveAt + FVector(0, 0, 105), LOCTEXT("TakePot", "Take the pot")));
        Add(Use(FText(), FVector(-295, 1190, 110), LOCTEXT("PourBea", "Pour for Bea, black"), 0.8f, 230.0f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Pour, FVector(-295, 1190, 110), 0.35f); }));
        Add(Use(FText(), FVector(-210, 1315, 110), LOCTEXT("PourNathan", "Pour for Nathan, and the sugar"), 0.8f, 200.0f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Pour, FVector(-210, 1315, 110), 0.35f); }));
        Add(Use(FText(), FVector(-125, 1255, 110), LOCTEXT("PourRosa", "Pour for Rosa"), 0.8f, 170.0f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Pour, FVector(-125, 1255, 110), 0.35f); }));
        Add(Say({ TEXT("p01_amos_0120"), TEXT("p01_rosa_0010") }));
        Add(Use(LOCTEXT("SitDown", "Sit down with the crew"), FPlaces::AmosSeat + FVector(0, 0, 60), LOCTEXT("Sit", "Sit")));
        Add(Do([this]()
        {
            SeatPlayer(FPlaces::AmosSeat, 180.0f);
            FaceCamera();
        }));
        Add(Say({ TEXT("p01_tom_0010"), TEXT("p01_silas_0010"), TEXT("p01_tom_0020"), TEXT("p01_bea_0010"), TEXT("p01_nell_0110"), TEXT("p01_bea_0020"),
            TEXT("p01_nell_0120"), TEXT("p01_silas_0020"), TEXT("p01_june_0010") }));
    }
    else if (Stage == TEXT("promise"))
    {
        Add(Say({ TEXT("p01_nell_0130"), TEXT("p01_amos_0130"), TEXT("p01_nell_0140"), TEXT("p01_amos_0140"), TEXT("p01_nell_0150"), TEXT("p01_amos_0150"),
            TEXT("p01_nell_0160"), TEXT("p01_amos_0160") }));
        Add(Do([this, Nell]()
        {
            StandPlayer(FVector(-20, 1190, 0), 45.0f);
            Nell->Place(FVector(20, 1120, 0), 60.0f);
            Nell->WalkTo(FPlaces::Calendar * FVector(1, 1, 0) + FVector(-95, -60, 0));
        }));
        Add(Use(LOCTEXT("Mark", "Mark the first Saturday on the calendar"), FPlaces::Calendar, LOCTEXT("MarkVerb", "Mark the day"), 1.0f, 230.0f));
        Add(Do([this]() { CalendarMark->SetActorHiddenInGame(false); }));
        Add(Wait(2.0f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// P02 Return Address

void ATNWKOpeningDirector::BuildP02(FName Stage)
{
    const FVector LogAt = FPlaces::Road + FVector(0, FPlaces::LogY, 0);
    const FVector Station = FPlaces::Road + FVector(0, FPlaces::StationY, 0);
    const auto WagonTo = [this](double StopY) { Escort = [this, StopY](float) { UpdateWagonEscort(StopY); }; };
    ATNWKGreyboxPerson* Man = Person(TEXT("road_man"));
    ATNWKGreyboxPerson* Man2 = Person(TEXT("road_man_2"));

    if (Stage == TEXT("ride") || (Stage == TEXT("roadside") && CoverApi->IsCovered()))
    {
        const bool bAtLog = Stage != TEXT("ride");
        StageMercy(true, true);
        SetTime(13, 30); // Midday road, the sun behind the riders: it runs east.
        Log->SetActorLocationAndRotation(LogAt, FRotator::ZeroRotator);
        const double From = bAtLog ? FPlaces::LogY - 1900.0 : 0.0;
        Wagon->SetActorLocationAndRotation(FPlaces::Road + FVector(-120, From + 700, 0), FRotator(0, 90, 0));
        Person(TEXT("rosa"))->SetActorHiddenInGame(false);
        Wagon->Seat(Person(TEXT("rosa")), 0);
        PlaceHorse(FPlaces::Road + FVector(190, From + 250, 0), 90.0f);
        PlacePlayer(FPlaces::Road + FVector(150, From, 0), 90.0f);
        Man->SetActorHiddenInGame(false);
        Man->Place(LogAt + FVector(60, 150, 0), -90.0f);
        Man2->SetActorHiddenInGame(false);
        Man2->Place(LogAt + FVector(230, 170, 0), -100.0f);
        ATNWKGreyboxPerson* Clerk = Person(TEXT("clerk"));
        Clerk->SetActorHiddenInGame(false);
        Clerk->Place(Station + FVector(950, 890, 20), -90.0f);
        Sack->SetActorHiddenInGame(false);
        Sack->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform); // Loaded on the wagon last time, if there was one.
        Sack->SetActorLocation(Station + FPlaces::FlourAt);
    }

    if (Stage == TEXT("ride"))
    {
        Add(MountUp(LOCTEXT("MountUp", "Mount up")));
        Add(Do([WagonTo, LogAt]() { WagonTo(LogAt.Y - 900.0); }));
        Add(RideTo(LOCTEXT("RideRosa", "Ride with Rosa to the mail stop"), LogAt + FVector(150, -750, 0), 420.0f,
            { TEXT("p02_rosa_0010"), TEXT("p02_amos_0010"), TEXT("p02_rosa_0020"), TEXT("p02_amos_0020"), TEXT("p02_rosa_0030") }));
    }
    else if (Stage == TEXT("roadside"))
    {
        WagonTo(LogAt.Y - 900.0);
        Add(GetDown(LOCTEXT("SeeMen", "See what the men on the road want")));
        Add(Do([Man, Man2, LogAt]()
        {
            Man->WalkTo(LogAt + FVector(60, -170, 0), 110.0f);
            Man2->WalkTo(LogAt + FVector(230, -150, 0), 110.0f);
        }));
        Add(GoTo(FText(), LogAt + FVector(110, -400, 0), 260.0f));
        Add(Say({ TEXT("p02_road_man_0010"), TEXT("p02_amos_0030"), TEXT("p02_road_man_0020"), TEXT("p02_amos_0040"), TEXT("p02_rosa_0040") }));
        Add(Choose({ LOCTEXT("Talk", "Talk them off the road"), LOCTEXT("Fight", "Fight without drawing") }, [this, Man, Man2, LogAt](int32 Option)
        {
            // The rest of this stage depends on the answer; the steps below are added after this one.
            const auto Run = [Man, Man2, LogAt]()
            {
                Man->WalkTo(LogAt + FVector(3600, 900, 0), 430.0f);
                Man2->WalkTo(LogAt + FVector(3900, 300, 0), 460.0f);
            };
            if (Option == 0)
            {
                Missions->ChooseApproach(TEXT("intimidate"));
                Add(Say({ TEXT("p02_amos_0050") }));
                Add(Do(Run));
            }
            else
            {
                Missions->ChooseApproach(TEXT("restrained_fight"));
                Add(Scuffle(LOCTEXT("ScuffleLine", "Move them off the road without drawing")));
            }
            Add(Use(LOCTEXT("ClearLog", "Clear the log so the wagon can pass"), LogAt + FVector(120, -40, 60), LOCTEXT("Drag", "Swing the log clear"), 1.5f, 260.0f));
            Add(Slide(Log, FTransform(FRotator(0, 74, 0), LogAt + FVector(-560, 60, 0)), 2.0f));
        }));
    }
    else if (Stage == TEXT("mail"))
    {
        Add(MountUp(LOCTEXT("OnToRiggs", "Mount up and ride on to Riggs Station")));
        Add(Do([WagonTo, Station]() { WagonTo(Station.Y + 250.0); }));
        Add(RideTo(FText(), Station + FVector(300, 200, 0), 430.0f, {}));
        Add(GetDown(LOCTEXT("GetDownRiggs", "Get down at the station")));
        // The mail and the flour, in whichever order the player comes to them. Rosa asks about the letter once both are done.
        const FText Supplies = LOCTEXT("Supplies", "Load the flour on Rosa's wagon");
        FTNWKOpeningTarget Ask;
        Ask.Location = Station + FVector(950, 800, 130);
        Ask.Verb = LOCTEXT("Ask", "Ask for Mercy's mail");
        FTNWKOpeningTarget PickUp;
        PickUp.Location = Station + FPlaces::FlourAt + FVector(0, 0, 30);
        PickUp.Verb = LOCTEXT("PickUp", "Pick up the flour");
        PickUp.Range = 180.0f;
        const auto ReadMail = [this, Ask]()
        {
            Add(Say({ TEXT("p02_clerk_0010") }));
            Add(Do([this]() { Caption(LOCTEXT("Envelope", "\"A. Rook, late of Security, Black Creek Division\""), 4.0f); }));
            Add(Use(LOCTEXT("ThirdLetter", "The third letter has your name on it"), Ask.Location, LOCTEXT("FoldLetter", "Fold it into your coat lining"), 1.0f));
        };
        const auto LoadFlour = [this, Supplies]()
        {
            Add(Do([this]()
            {
                Sack->AttachToComponent(Player()->GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
                Sack->SetActorRelativeLocation(FVector(42, 0, 2));
                bCarrying = true;
            }));
            // Into the clear end of the bed. The arrow stands over that spot, and stays there if the wagon is still rolling up.
            Add(UseOn(Supplies, Wagon, FVector(-90, -10, 100), LOCTEXT("LoadIt", "Load it"), 270.0f, 85.0));
            Add(Do([this]()
            {
                bCarrying = false;
                Sack->AttachToComponent(Wagon->GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
                Sack->SetActorRelativeLocation(FVector(-90, -25, 84));
            }));
        };
        Add(UseOneOf(LOCTEXT("MailAndFlour", "Collect the mail, and load the flour on Rosa's wagon"), { Ask, PickUp }, [this, Supplies, Ask, PickUp, ReadMail, LoadFlour](int32 Option)
        {
            if (Option == 0)
            {
                ReadMail();
                Add(Use(Supplies, PickUp.Location, PickUp.Verb, 0.0f, PickUp.Range));
                LoadFlour();
            }
            else
            {
                LoadFlour();
                Add(Use(LOCTEXT("Mail", "Collect the mail at the post counter"), Ask.Location, Ask.Verb));
                ReadMail();
            }
            Add(Say({ TEXT("p02_rosa_0050"), TEXT("p02_amos_0070"), TEXT("p02_rosa_0060"), TEXT("p02_amos_0080") }));
        }));
    }
    else if (Stage == TEXT("notice"))
    {
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("NoticeNight", "Mercy");
        Card.Line = LOCTEXT("NoticeNightLine", "That night");
        Add(Cover(Card, [this]()
        {
            StageMercy(true, true);
            SetTime(21, 0);
            SeatSupper(true);
        }));
        Add(Say({ TEXT("p02_bea_0010"), TEXT("p02_tom_0010"), TEXT("p02_bea_0020") }));
        Add(Use(LOCTEXT("ReadNotice", "Read Meridian's notice"), FPlaces::AmosSeat + FVector(-60, 0, 80), LOCTEXT("Signature", "Look at the signature"), 1.0f));
    }
    else if (Stage == TEXT("memory"))
    {
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("BlackCreek", "Black Creek, 1891");
        Card.Line = LOCTEXT("BlackCreekLine", "Twelve years ago. Harker was the company's foreman, and Amos was one of his men.");
        const FVector Here = FPlaces::Bunkhouse;
        const FVector DoorAt = Here + FVector(0, 200, 115);
        Add(Cover(Card, [this, Here]()
        {
            StageMercy(true, true);
            SetTime(23, 0);
            PlacePlayer(Here + FVector(-60, -700, 0), 86.0f); // Far enough back to see what the building is.
            Person(TEXT("harker"))->SetActorHiddenInGame(false);
            Person(TEXT("harker"))->Place(Here + FVector(215, -40, 0), -150.0f);
            Bar->SetActorLocationAndRotation(Here + FVector(-250, 160, 60), FRotator(62, 0, 0)); // Leaning by the door.
        }));
        Add(Do([this]() { Caption(LOCTEXT("Inside", "[Voices inside. Strikers and their families, shut in for the night.]"), 5.0f); }));
        Add(Wait(4.0f));
        Add(Say({ TEXT("p02_1891_harker_0010"), TEXT("p02_1891_amos_0010"), TEXT("p02_1891_harker_0020") }));
        Add(Use(LOCTEXT("BarIt", "Bar the bunkhouse door"), DoorAt, LOCTEXT("DropBar", "Drop the bar"), 1.2f, 240.0f));
        Add(Slide(Bar, FTransform(FRotator::ZeroRotator, Here + FVector(0, 188, 150)), 0.7f));
        Add(Slide(Bar, FTransform(FRotator::ZeroRotator, Here + FVector(0, 188, 123)), 0.25f));
        Add(Do([this]() { Caption(LOCTEXT("Voices1", "[A woman calls for the door to be opened. A child coughs.]"), 4.5f); }));
        // He holds his post, back where he can see all of it. Nothing here can be done sooner.
        Add(GoTo(LOCTEXT("TakePost", "Go back to your post"), Here + FVector(-60, -660, 0), 130.0f));
        Add(TurnTo(DoorAt));
        Add(Do([this]()
        {
            Blaze->SetLevel(0.08f, true); // It has been smouldering while his back was turned.
            Blaze->SetLevel(0.36f);
            Caption(LOCTEXT("Catches", "[The far end of the building catches fire.]"), 4.0f);
        }));
        Add(Wait(3.6f));
        Add(Say({ TEXT("p02_1891_amos_0020"), TEXT("p02_1891_harker_0030"), TEXT("p02_1891_harker_0040") }));
        Add(Do([this, Here, DoorAt]()
        {
            Blaze->SetLevel(0.78f);
            Caption(LOCTEXT("Voices2", "[They beat on the door. Men shout in two languages.]"), 5.0f);
            // Fists on the other side, and the bar jumping in its irons.
            Escort = [this, Here, DoorAt, Next = MakeShared<float>(0.0f), Shake = MakeShared<float>(0.0f)](float DeltaSeconds)
            {
                *Shake = FMath::Max(0.0f, *Shake - DeltaSeconds * 5.0f);
                if ((*Next -= DeltaSeconds) <= 0.0f)
                {
                    *Next = FMath::FRandRange(0.28f, 0.75f);
                    *Shake = 1.0f;
                    Sound->PlayAt(ETNWKSynthSound::Knock, DoorAt, FMath::FRandRange(0.35f, 0.6f), FMath::FRandRange(0.7f, 0.95f));
                }
                Bar->SetActorLocation(Here + FVector(0, 188.0 - 2.5 * *Shake, 123.0 + 2.0 * *Shake));
            };
        }));
        Add(Until(LOCTEXT("HoldPost", "Hold your post"), [Left = MakeShared<float>(6.5f)](float DeltaSeconds) { return (*Left -= DeltaSeconds) <= 0.0f; }));
        Add(Do([this]()
        {
            Blaze->SetLevel(0.92f);
            Caption(LOCTEXT("Voices3", "[The shouting turns to screams.]"), 4.0f);
        }));
        Add(Wait(4.0f));
        Add(Use(LOCTEXT("LiftBarLine", "Get them out. Lift the bar"), DoorAt, LOCTEXT("LiftBar", "Lift the bar"), 1.6f, 240.0f));
        Add(Do([this]()
        {
            Escort = nullptr;
            Caption(LOCTEXT("Burns", "[The iron burns his arm.]"), 2.5f);
        }));
        Add(Slide(Bar, FTransform(FRotator::ZeroRotator, Here + FVector(0, 172, 186)), 0.5f));
        Add(Slide(Bar, FTransform(FRotator(0, 24, 0), Here + FVector(-250, 60, 8)), 0.55f));
        Add(Do([this, DoorAt]()
        {
            Blaze->SetDoorOpen(true);
            Sound->PlayAt(ETNWKSynthSound::Scrape, DoorAt, 0.6f);
        }));
        Add(GoTo(LOCTEXT("GoIn", "Go in"), Here + FVector(0, 150, 0), 105.0f));
        Add(Cover(FTNWKCoverCard(), [this, Here]()
        {
            Blaze->SetLevel(1.0f, true);
            Person(TEXT("harker"))->SetActorHiddenInGame(true);
            PlacePlayer(Here + FVector(-40, -780, 0), 87.0f);
            bCarrying = true;
            Girl->SetVisibility(true, true);
        }));
        Add(Until(LOCTEXT("GirlOut", "He came out with a girl of ten"), [Left = MakeShared<float>(2.2f)](float DeltaSeconds) { return (*Left -= DeltaSeconds) <= 0.0f; }));
        Add(Say({ TEXT("p02_1891_amos_0030") }));
        Add(Do([this]() { Caption(LOCTEXT("HerName", "[\"Nell,\" the girl says.]"), 3.6f); }));
        Add(Wait(4.0f));
        Add(Do([this]() { Caption(LOCTEXT("HerMother", "[Her mother does not come out.]"), 4.0f); }));
        Add(Wait(4.6f));
    }
    else if (Stage == TEXT("hide_reply"))
    {
        Add(Cover(FTNWKCoverCard(), [this]()
        {
            StageMercy(true, true);
            SetTime(21, 0);
            SeatSupper(true);
        }));
        Add(Say({ TEXT("p02_nell_0010"), TEXT("p02_amos_0090") }));
        Add(Use(LOCTEXT("PutAway", "Put the reply away before anyone asks"), FPlaces::AmosSeat + FVector(-60, 0, 80), LOCTEXT("PutAwayVerb", "Put the reply away"), 1.0f));
        Add(Wait(1.5f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C1_01 Other Men's Wages

void ATNWKOpeningDirector::BuildC1_01(FName Stage)
{
    const FVector Camp = FPlaces::Pass;
    const FVector Ambush = FPlaces::Pass + FVector(0, FPlaces::AmbushY, 0);
    ATNWKGreyboxPerson* Bea = Person(TEXT("bea"));
    ATNWKGreyboxPerson* Silas = Person(TEXT("silas"));
    ATNWKGreyboxPerson* Rosa = Person(TEXT("rosa"));
    ATNWKGreyboxPerson* Guard = Person(TEXT("guard"));
    ATNWKGreyboxPerson* Driver = Person(TEXT("driver"));
    const bool bRoadblock = Missions->GetChosenApproach() == TEXT("roadblock");

    // The crew ride behind Amos and keep their places when he stops.
    const auto CrewFollows = [this, Bea, Silas, Rosa]()
    {
        Escort = [this, Bea, Silas, Rosa](float)
        {
            const FVector Lead = PlayerLocation();
            int32 Place = 0;
            for (ATNWKGreyboxPerson* Rider : { Bea, Silas, Rosa })
            {
                const FVector Want(FPlaces::Pass.X + (Place == 0 ? -260.0 : Place == 1 ? 260.0 : -120.0), Lead.Y - 420.0 - 260.0 * Place, 0);
                ++Place;
                const double Behind = Want.Y - Rider->GetActorLocation().Y;
                if (Behind > 120.0) { Rider->WalkTo(Want, static_cast<float>(FMath::Clamp(Behind * 0.9, 170.0, 1100.0))); }
            }
        };
    };

    if (Stage == TEXT("plan"))
    {
        StageMercy(true, true);
        SetTime(13, 30);
        Tree->SetActorRotation(FRotator::ZeroRotator);
        bTreeDown = false;
        Coach->StopNow();
        Coach->SetActorLocationAndRotation(FPlaces::Pass + FVector(0, FPlaces::CoachStartY, 0), FRotator(0, -90, 0));
        PlacePlayer(Camp + FVector(0, 90, 0), 90.0f);
        PlaceHorse(Camp + FVector(420, 150, 0), 90.0f);
        const auto Show = [this](ATNWKGreyboxPerson* Who, const FVector& At, float Yaw)
        {
            Who->SetActorHiddenInGame(false);
            Who->Place(At, Yaw);
            Who->LookAt(Player());
        };
        Show(Bea, Camp + FVector(0, 440, 0), -90.0f);
        Show(Silas, Camp + FVector(170, 320, 0), 180.0f);
        Show(Rosa, Camp + FVector(-170, 330, 0), 0.0f);

        Add(Until(LOCTEXT("Plan", "Hear Bea's plan"), nullptr));
        Add(Say({ TEXT("c1_01_bea_0010"), TEXT("c1_01_silas_0010"), TEXT("c1_01_bea_0020") }));
        Add(Choose({ LOCTEXT("Switchback", "Stop it on the switchback"), LOCTEXT("Roadblock", "Fell a tree across the road") }, [this](int32 Option)
        {
            Missions->ChooseApproach(Option == 0 ? TEXT("switchback") : TEXT("roadblock"));
        }));
    }
    else if (Stage == TEXT("ride"))
    {
        Add(Do([Bea, Silas, Rosa]() { for (ATNWKGreyboxPerson* Rider : { Bea, Silas, Rosa }) { Rider->SetOnHorse(true); } }));
        Add(MountUp(LOCTEXT("MountPass", "Mount up")));
        Add(Do(CrewFollows));
        Add(RideTo(LOCTEXT("RidePass", "Ride up to the pass"), Ambush + FVector(330, -300, 0), 420.0f, {}));
    }
    else if (Stage == TEXT("stop_coach"))
    {
        Coach->StopNow();
        Coach->SetActorLocationAndRotation(FPlaces::Pass + FVector(0, FPlaces::CoachStartY, 0), FRotator(0, -90, 0));
        for (ATNWKGreyboxPerson* Each : { Guard, Driver }) { Each->SetActorHiddenInGame(false); }
        Coach->Seat(Driver, 0);
        Coach->Seat(Guard, 1);
        bTreeDown = false;
        Tree->SetActorRotation(FRotator::ZeroRotator);
        if (CoverApi->IsCovered())
        {
            // Back from the checkpoint: everyone is where the ride left them.
            SetTime(14, 0);
            PlaceHorse(Ambush + FVector(330, -300, 0), 90.0f);
            PlacePlayer(Ambush + FVector(200, -340, 0), 90.0f);
            int32 Place = 0;
            for (ATNWKGreyboxPerson* Rider : { Bea, Silas, Rosa })
            {
                Rider->SetActorHiddenInGame(false);
                Rider->Place(Ambush + FVector(-260 + 260 * Place, -900 - 200 * Place, 0), 90.0f);
                Rider->SetOnHorse(true);
                ++Place;
            }
        }
        Add(Do([this]() { Caption(LOCTEXT("Harness", "[Harness bells, a long way up the pass]"), 4.0f); }));
        if (bRoadblock)
        {
            Add(Do([this]() { Coach->SetTargetSpeed(620.0f); }));
            if (Player()->IsMounted()) { Add(GetDown(LOCTEXT("DownTree", "Get down and take the axe to the dead tree"))); }
            Add(StopCoachAtTree());
        }
        else
        {
            Add(StopCoachOnTheBend());
        }
        Add(Until(FText(), [this](float)
        {
            HideMarkers();
            return true;
        }));
        Add(Say({ TEXT("c1_01_amos_0010"), TEXT("c1_01_guard_0010"), TEXT("c1_01_amos_0020") }));
        Add(GetDown(LOCTEXT("DownCoach", "Get down and see to the strongbox")));
        FTNWKOpeningStep Take = Until(FText(), nullptr);
        const TSharedRef<TOptional<FTNWKOpeningStep>> Inner = MakeShared<TOptional<FTNWKOpeningStep>>();
        Take.Begin = [this, Inner]()
        {
            *Inner = Use(LOCTEXT("Strongbox", "Take the strongbox down"), Coach->GetActorLocation() + FVector(-130, 60, 110), LOCTEXT("TakeBox", "Take it down"), 1.2f, 260.0f);
            Hud->SetObjective((*Inner)->Objective);
            (*Inner)->Begin();
        };
        Take.Tick = [Inner](float DeltaSeconds) { return (*Inner)->Tick(DeltaSeconds); };
        Add(MoveTemp(Take));
    }
    else if (Stage == TEXT("allocate"))
    {
        // Clear of the stopped coach, so the camera has room: the box between two places the packets can go.
        const FVector Beside = FVector(FPlaces::Pass.X - 700.0, Coach->GetActorLocation().Y - 40.0, 0);
        Add(Do([this, Beside, Bea, Silas, Rosa]()
        {
            Escort = nullptr;
            Strongbox->SetActorHiddenInGame(false);
            Strongbox->SetActorLocationAndRotation(Beside, FRotator(0, 90, 0));
            Bea->SetOnHorse(false);
            Bea->WalkTo(Beside + FVector(-190, 330, 0), 330.0f);
            Silas->SetOnHorse(false);
            Silas->WalkTo(Beside + FVector(-210, -60, 0), 330.0f);
            Rosa->WalkTo(Beside + FVector(-300, -500, 0), 330.0f);
        }));
        Add(Use(LOCTEXT("Open", "Open the strongbox"), Beside + FVector(0, 0, 40), LOCTEXT("ReadPacket", "Read the top packet"), 0.0f));
        Add(Do([this, Silas]()
        {
            // Round to where the player is looking, so he can be seen giving his opinion.
            const FRotator Look(0.0, UGameplayStatics::GetPlayerCameraManager(this, 0)->GetCameraRotation().Yaw, 0.0);
            FVector At = PlayerLocation() + Look.RotateVector(FVector(210, 120, 0));
            At.Z = 0.0;
            if (FVector::Dist2D(Silas->GetActorLocation(), At) > 700.0)
            {
                Silas->Place(At + Look.RotateVector(FVector(-60, 620, 0)), static_cast<float>(Look.Yaw) - 90.0f); // Still a way off: just out of the picture.
            }
            Silas->WalkTo(At, 300.0f);
            Silas->LookAt(Player());
        }));
        Add(Say({ TEXT("c1_01_amos_0030"), TEXT("c1_01_silas_0020") }));
        FTNWKOpeningTarget Return;
        Return.Location = Beside + FVector(40, -330, 70);
        Return.Verb = LOCTEXT("Return", "Put the packets in your saddlebag for the camp clerk");
        Return.HoldSeconds = 1.0f;
        Return.Range = 170.0f;
        FTNWKOpeningTarget Keep = Return;
        Keep.Location = Beside + FVector(-60, 330, 70);
        Keep.Verb = LOCTEXT("Keep", "Drop the packets in Bea's jar with the rest");
        Add(Do([this, Beside]() { PlaceHorse(Beside + FVector(130, -370, 0), 180.0f); }));
        Add(UseOneOf(LOCTEXT("Allocate", "Decide what happens to the wage packets: your saddlebag, or Bea's jar"), { Return, Keep }, [this](int32 Option)
        {
            if (!Missions->CommitChoice(TEXT("c1_01.wage_packets"), FTNWKChoiceValue::MakeString(Option == 0 ? TEXT("returned") : TEXT("kept"))))
            {
                Problem(TEXT("the wage choice was refused"));
            }
            Add(Say({ Option == 0 ? FName(TEXT("c1_01_amos_0040")) : FName(TEXT("c1_01_amos_0050")) }));
        }));
    }
    else if (Stage == TEXT("supper"))
    {
        const bool bReturned = Story->GetJournalState()->World().Flag(TEXT("c1_01.wage_packets")).ToJsString() == TEXT("returned");
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("HomeTitle", "Mercy");
        Card.Line = LOCTEXT("HomeLine", "Home for supper");
        Add(Cover(Card, [this]()
        {
            StageMercy(true, true);
            SetTime(20, 40); // Later than April's: the May sun is still high at half past six.
            SeatSupper(true);
        }));
        if (bReturned)
        {
            Add(Say({ TEXT("c1_01_tom_0010"), TEXT("c1_01_bea_0030"), TEXT("c1_01_silas_0030") }));
        }
        else
        {
            Add(Say({ TEXT("c1_01_tom_0020"), TEXT("c1_01_june_0010"), TEXT("c1_01_bea_0040") }));
        }
        Add(Wait(1.5f));
    }
}

#undef LOCTEXT_NAMESPACE
