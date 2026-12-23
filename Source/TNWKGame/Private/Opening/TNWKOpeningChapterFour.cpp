// Chapter Four: C4_01 to C4_05, one function per mission. How to write one: docs/MISSION_SCRIPTING.md. Lines come from
// docs/DIALOGUE_DRAFT.md by ID; stages, choices and dates come from the records (world-state/data). TEMP staging; captions,
// objectives and answers written here are new text for the writers.

#include "Opening/TNWKOpeningDirector.h"

#include "Atmosphere/TNWKAtmosphereTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontEnd/TNWKFrontEndSubsystem.h"
#include "Horse/TNWKHorse.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Opening/TNWKArt.h"
#include "Opening/TNWKGreybox.h"
#include "Opening/TNWKOpeningBlaze.h"
#include "Opening/TNWKOpeningFight.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Opening/TNWKOpeningSound.h"
#include "Opening/TNWKOpeningValley.h"
#include "Opening/TNWKSolid.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"
#include "Script/TNWKMissionDirector.h"
#include "Wiring/TNWKPlayerOptions.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

#define LOCTEXT_NAMESPACE "TNWKOpeningC4"

using TNWKGreybox::EShape;

namespace
{
    // ---- Sixmile: the line runs along +Y, and the pay train comes down it from the cut, towards -Y ----
    const FVector C4Rail(300000, -380000, 0);
    constexpr double C4MainX = -260.0;
    constexpr double C4SideX = 240.0;
    /** Where the siding leaves the main, and where it runs straight. */
    constexpr double C4PointsY = 7400.0;
    constexpr double C4StraightY = 5000.0;
    constexpr double C4FenceX = 980.0;
    constexpr double C4GateY = 4240.0;
    const FVector C4Gate = C4Rail + FVector(C4FenceX, C4GateY, 0);
    /** The leaf hangs from the near post, and swings out from the line. */
    const FVector C4Hinge = C4Rail + FVector(C4FenceX, C4GateY - 208.0, 0);
    const FVector C4Cross = C4Rail + FVector(C4FenceX - 14.0, C4GateY + 248.0, 150);
    const FVector C4Switch = C4Rail + FVector(-480, 7250, 0);
    const FVector C4Signal = C4Rail + FVector(-480, 7800, 0);
    const FVector C4Arm = C4Signal + FVector(0, 16, 418);
    /** Straight out is stop; dropped is clear. */
    const FRotator C4ArmStop = FRotator::ZeroRotator;
    const FRotator C4ArmClear(-58, 0, 0);
    const FVector C4Shed = C4Rail + FVector(-1250, 7500, 0);
    /** Rocks above the line, and the stacks a person can get down behind. */
    const FVector C4Lookout = C4Rail + FVector(-1520, 4900, 0);
    const FVector C4StackA = C4Rail + FVector(-10, 4700, 0);
    const FVector C4StackB = C4Rail + FVector(760, 4800, 0);
    /** Crates for whoever the fight finds in the open. */
    const FVector C4StackC = C4Rail + FVector(640, 3450, 0);
    const FVector C4StackD = C4Rail + FVector(850, 2850, 0);
    const FVector C4StackE = C4Rail + FVector(600, 6300, 0);
    const FVector C4StackF = C4Rail + FVector(-20, 6050, 0);
    const FVector C4BunkCars = C4Rail + FVector(1950, 5300, 0);
    const FVector C4Waiting = C4Rail + FVector(1800, 3400, 0);
    /** The engine's middle when the train stands in the siding with the workers' car at the gate, and short of the points. */
    constexpr double C4AtGate = 1530.0;
    constexpr double C4PayY = C4AtGate + 1560.0;
    constexpr double C4AtSignal = 8800.0;

    double C4TrackX(double Y, bool bSiding)
    {
        return bSiding ? FMath::Lerp(C4MainX, C4SideX, FMath::SmoothStep(0.0, 1.0, (C4PointsY - Y) / (C4PointsY - C4StraightY))) : C4MainX;
    }

    // ---- Riggs, and Mercy ----
    const FVector C4Riggs = FTNWKOpeningPlaces::Road + FVector(0, FTNWKOpeningPlaces::StationY, 0);
    const FVector C4Store = FTNWKOpeningPlaces::Road + FVector(1300, 28900, 0);
    const FVector C4StoreDoor = C4Store + FVector(-320, 0, 0);
    const FVector C4Slate(-40, 1487, 186);
    const FVector C4Plan(250, 1487, 170);
    const FVector C4HatPeg(-391, 1390, 172);
    const FVector C4Bill(118, 886, 152);
    const FVector C4BierAt(290, 1330, 0);
    const FVector C4Trough(-1900, 260, 0);
    const FVector C4Line(-1900, 640, 0);
    const FVector C4Tack(-1640, 330, 0);
    /** On the table's top, by the reading room's own measures. */
    constexpr double C4TableTop = 75.5;
    const FVector C4CupAt(-245, 1203, C4TableTop);

    /** Tom, by his stove. */
    const FVector C4TomAt(225, 1075, 0);

    const TCHAR* const C4Train[] = { TEXT("c4_engine"), TEXT("c4_tender"), TEXT("c4_pay_car"), TEXT("c4_crew_car") };

    /** The pay train: four things on one line, with its smoke and its noise. Lives as long as whoever drives it. */
    struct FC4Train
    {
        /** From the engine's middle back to each one's. */
        static constexpr double Back[4] = { 0.0, 730.0, 1560.0, 2710.0 };
        static constexpr double Half[4] = { 450.0, 280.0, 550.0, 600.0 };
        struct FPuff
        {
            TWeakObjectPtr<UStaticMeshComponent> Mesh;
            TWeakObjectPtr<UMaterialInstanceDynamic> Look;
            FVector From = FVector::ZeroVector;
            float Age = 100.0f;
            float Size = 300.0f;
        };
        TWeakObjectPtr<AActor> Parts[4];
        TArray<FPuff> Puffs;
        TWeakObjectPtr<UTNWKOpeningSound> Sound;
        /** Moves Amos off the rails if he is standing on them. */
        TFunction<void(const FVector& Aside)> Clear;
        TFunction<FVector()> Whom;
        double At = C4AtGate;
        double StopAt = C4AtGate;
        double Cruise = 900.0;
        double Speed = 0.0;
        double SinceChuff = 0.0;
        float NextPuff = 0.0f;
        int32 Puffed = 0;
        bool bSiding = true;
        /** At Riggs the rails run along +X, and so does the train. */
        bool bAtRiggs = false;
        bool bSteam = true;

        FVector PlaceOf(int32 Part, double Ahead = 0.0) const
        {
            if (bAtRiggs) { return C4Riggs + FVector(At - Back[Part] + Ahead, 1575, 0); }
            const double Y = At + Back[Part] - Ahead;
            return C4Rail + FVector(C4TrackX(Y, bSiding), Y, 0);
        }
        void Put()
        {
            for (int32 Part = 0; Part < 4; ++Part)
            {
                if (!Parts[Part].IsValid()) { continue; }
                // Its two ends are on the rails, so its middle cuts a bend a little.
                const FVector Front = PlaceOf(Part, Half[Part] * 0.7);
                const FVector Rear = PlaceOf(Part, -Half[Part] * 0.7);
                const double Yaw = (Front - Rear).Rotation().Yaw;
                // The engine looks where it goes. The cars' side doors are to the gate, or to the platform.
                Parts[Part]->SetActorLocationAndRotation((Front + Rear) * 0.5, FRotator(0, Part < 2 || bAtRiggs ? Yaw : Yaw + 180.0, 0));
            }
        }
        FVector Stack() const { return Parts[0].IsValid() ? Parts[0]->GetActorTransform().TransformPosition(FVector(262, 0, 420)) : C4Rail; }
        bool Stands() const { return Speed <= 0.0; }
        void Blow() const
        {
            if (!Sound.IsValid()) { return; }
            for (const float Note : { 0.36f, 0.45f, 0.54f }) { Sound->PlayFlat(ETNWKSynthSound::Whistle, 0.24f * Note / 0.45f); }
        }
        void Tick(float DeltaSeconds, const FVector& Eye, float Volume)
        {
            const double Left = bAtRiggs ? StopAt - At : At - StopAt;
            const double Want = Left <= 2.0 ? 0.0 : FMath::Min(Cruise, FMath::Sqrt(2.0 * 95.0 * Left) + 12.0);
            const double Was = Speed;
            Speed = Want < Speed ? Want : FMath::Min(Want, Speed + 130.0 * DeltaSeconds);
            const double Moved = FMath::Min(FMath::Max(Left, 0.0), Speed * DeltaSeconds);
            At += bAtRiggs ? Moved : -Moved;
            if (Moved > 0.0 || Was > 0.0) { Put(); }
            if (Was > 0.0 && Speed <= 0.0 && Sound.IsValid())
            {
                for (int32 Part = 0; Part < 4; ++Part) { Sound->PlayAt(ETNWKSynthSound::Knock, PlaceOf(Part), 1.0f, 0.4f + 0.05f * Part); } // The couplings close up.
            }
            if (Whom && Speed > 40.0 && Parts[0].IsValid())
            {
                const FVector Near = Parts[0]->GetActorTransform().InverseTransformPosition(Whom());
                if (Near.X > -3500.0 && Near.X < 450.0 + Speed * 0.9 && FMath::Abs(Near.Y) < 205.0 && !bAtRiggs)
                {
                    Clear(Parts[0]->GetActorRightVector() * (Near.Y < 0.0 ? -1.0 : 1.0) * FMath::Min(205.0 - FMath::Abs(Near.Y), 500.0 * DeltaSeconds));
                }
            }
            if (Sound.IsValid())
            {
                SinceChuff += Moved;
                if (SinceChuff > 210.0)
                {
                    SinceChuff = 0.0;
                    Sound->PlayAt(ETNWKSynthSound::Scrape, Stack(), 1.4f, 0.42f);
                    Sound->PlayAt(ETNWKSynthSound::StepDirt, Stack(), 1.6f, 0.4f);
                }
                Sound->SetBeds(0.0f, static_cast<float>(FMath::Clamp(Speed / 420.0, 0.0, 1.0)), PlaceOf(1), Volume);
            }
            // Smoke: thick when she pulls, a thread when she stands.
            NextPuff -= DeltaSeconds;
            if (bSteam && NextPuff <= 0.0f && !Puffs.IsEmpty())
            {
                NextPuff = Speed > 60.0 ? 0.32f : 0.85f;
                FPuff& Next = Puffs[Puffed++ % Puffs.Num()];
                Next.From = Stack();
                Next.Age = 0.0f;
                Next.Size = Speed > 60.0 ? 520.0f : 260.0f;
            }
            for (FPuff& Each : Puffs)
            {
                UStaticMeshComponent* Mesh = Each.Mesh.Get();
                if (!Mesh) { continue; }
                Each.Age += DeltaSeconds;
                const float Done = Each.Age / 5.2f;
                Mesh->SetVisibility(Done < 1.0f);
                if (Done >= 1.0f) { continue; }
                const FVector Now = Each.From + FVector(260.0 * Done, 180.0 * Done, 720.0 * FMath::Sqrt(Done));
                Mesh->SetWorldLocationAndRotation(Now, FRotationMatrix::MakeFromZX(Eye - Now, FVector::UpVector).Rotator());
                Mesh->SetWorldScale3D(FVector(Each.Size * FMath::Lerp(0.35f, 1.5f, FMath::Sqrt(Done)) / 100.0f));
                if (UMaterialInstanceDynamic* Look = Each.Look.Get()) { Look->SetScalarParameterValue(TEXT("Fade"), 0.62f * FMath::Min(1.0f, Done * 9.0f) * FMath::Square(1.0f - Done)); }
            }
        }
    };

    TSharedRef<FC4Train> C4TakeTrain(TFunctionRef<ATNWKGreyboxSet*(FName)> Show, UTNWKOpeningSound* Sound, double At, bool bSiding, bool bAtRiggs = false)
    {
        const TSharedRef<FC4Train> Out = MakeShared<FC4Train>();
        for (int32 Part = 0; Part < 4; ++Part) { Out->Parts[Part] = Show(C4Train[Part]); }
        TInlineComponentArray<UStaticMeshComponent*> Cards(Show(TEXT("c4_smoke")));
        for (UStaticMeshComponent* Card : Cards)
        {
            FC4Train::FPuff& Puff = Out->Puffs.AddDefaulted_GetRef();
            Puff.Mesh = Card;
            Puff.Look = Cast<UMaterialInstanceDynamic>(Card->GetMaterial(0));
        }
        Out->Sound = Sound;
        Out->At = Out->StopAt = At;
        Out->bSiding = bSiding;
        Out->bAtRiggs = bAtRiggs;
        Out->Put();
        return Out;
    }

    /** Printed or painted words on a thing. They read from the side their own +X points to. */
    void C4Letters(ATNWKGreyboxSet& Set, const FText& Words, const FVector& At, float Yaw, float Size, const FColor& Colour = FColor(26, 22, 18))
    {
        UTextRenderComponent* Letters = NewObject<UTextRenderComponent>(&Set);
        Letters->SetupAttachment(Set.GetRootComponent());
        Letters->SetText(Words);
        Letters->SetHorizontalAlignment(EHTA_Center);
        Letters->SetVerticalAlignment(EVRTA_TextCenter);
        Letters->SetWorldSize(Size);
        Letters->SetTextRenderColor(Colour);
        Letters->SetRelativeLocationAndRotation(At, FRotator(0, Yaw, 0));
        Letters->RegisterComponent();
    }

    struct FC4Post
    {
        const TCHAR* Who;
        FVector At;
        float Yaw;
        FText Seen;
    };
    /** Nathan's six, where a morning finds them. The fifth walks the fence. */
    TArray<FC4Post> C4Posts()
    {
        return {
            { TEXT("sixmile_guard"), C4Rail + FVector(-90, 7180, 0), 60.0f, LOCTEXT("SeenSwitch", "[One. At the switch, stamping his feet.]") },
            { TEXT("c4_guard_2"), C4Rail + FVector(-700, 7950, 0), 100.0f, LOCTEXT("SeenSignal", "[One under the signal.]") },
            { TEXT("c4_guard_3"), C4Rail + FVector(-1010, 7130, 0), 80.0f, LOCTEXT("SeenShed", "[One by the track shed.]") },
            { TEXT("c4_guard_4"), C4Rail + FVector(420, 2750, 0), -80.0f, LOCTEXT("SeenEnd", "[One down the line, sitting on a crate.]") },
            { TEXT("c4_guard_5"), C4Rail + FVector(630, 3600, 0), 90.0f, LOCTEXT("SeenFence", "[One walking the fence. Up, and back.]") },
            { TEXT("c4_guard_6"), C4Rail + FVector(-120, 3300, 0), -70.0f, LOCTEXT("SeenRails", "[One on the rails, with a shotgun.]") } };
    }
    const TCHAR* const C4Crew[] = { TEXT("section_hand"), TEXT("camp_cook"), TEXT("c4_hand_2"), TEXT("c4_hand_3"), TEXT("c4_hand_4"), TEXT("c4_hand_5") };
}

void ATNWKOpeningDirector::ChapterFourMissions(TArray<FStoryMission>& Out)
{
    FStoryMission& Owed = Out.AddDefaulted_GetRef();
    Owed.Id = TEXT("C4_01");
    Owed.Build = &ATNWKOpeningDirector::BuildC4_01;
    Owed.Number = LOCTEXT("C4Number", "Chapter Four");
    Owed.Chapter = LOCTEXT("C4Chapter", "The Last Payroll");
    Owed.Title = LOCTEXT("C4_01Title", "Money Already Owed");
    Owed.When = LOCTEXT("C4_01When", "Riggs Station, August 1903");
    Owed.Giver = TEXT("bea");
    Owed.Ready = LOCTEXT("C4_01Ready", "Give me the flour sacks. I'll ride to Riggs.");
    Owed.DayLine = LOCTEXT("C4_01Day", "Mercy is out of flour. Talk to Bea when you are ready to ride to the company store");

    FStoryMission& Scout = Out.AddDefaulted_GetRef();
    Scout.Id = TEXT("C4_02");
    Scout.Build = &ATNWKOpeningDirector::BuildC4_02;
    Scout.Title = LOCTEXT("C4_02Title", "Signals and Switches");
    Scout.When = LOCTEXT("C4_02When", "The Price cottage, before dawn, August 1903");
    Scout.Giver = TEXT("silas");
    Scout.Ready = LOCTEXT("C4_02Ready", "Saddle up. We'll look at that line.");
    Scout.DayLine = LOCTEXT("C4_02Day", "Bea wants the railway line looked at before anybody robs it. Find Silas, down by the corral");

    FStoryMission& Payroll = Out.AddDefaulted_GetRef();
    Payroll.Id = TEXT("C4_03");
    Payroll.Build = &ATNWKOpeningDirector::BuildC4_03;
    Payroll.Title = LOCTEXT("C4_03Title", "The Last Payroll");
    Payroll.When = LOCTEXT("C4_03When", "The Sixmile line, September 1903");
    Payroll.Giver = TEXT("bea");
    Payroll.Ready = LOCTEXT("C4_03Ready", "It's the fourteenth. Let's get it done.");
    Payroll.DayLine = LOCTEXT("C4_03Day", "The pay car comes up the line today. Talk to Bea when you are ready to go");
    Payroll.Notice = LOCTEXT("C4_03Notice", "In this mission there is gunfire with unarmed people close by, and somebody you know is shot and dies. It is brief, and no wound is shown. The next mission follows it at once.");

    FStoryMission& Back = Out.AddDefaulted_GetRef();
    Back.Id = TEXT("C4_04");
    Back.Build = &ATNWKOpeningDirector::BuildC4_04;
    Back.Title = LOCTEXT("C4_04Title", "What Came Back");
    Back.When = LOCTEXT("C4_04When", "Mercy, the same evening");
    Back.GiverAt = FVector(0, 760, 100);
    Back.Ready = LOCTEXT("C4_04Ready", "Go and help them");
    Back.DayLine = LOCTEXT("C4_04Day", "The wagon is back in the yard. Go and help them");

    FStoryMission& Copy = Out.AddDefaulted_GetRef();
    Copy.Id = TEXT("C4_05");
    Copy.Build = &ATNWKOpeningDirector::BuildC4_05;
    Copy.Title = LOCTEXT("C4_05Title", "One Copy Goes East");
    Copy.When = LOCTEXT("C4_05When", "The reading room, late, September 1903");
    Copy.Giver = TEXT("nell");
    Copy.Ready = LOCTEXT("C4_05Ready", "Whatever you're printing, I'll ink it.");
    Copy.DayLine = LOCTEXT("C4_05Day", "Nell is going to print what happened at Black Creek, all of it. Talk to her when you are ready to help");
    Copy.Choices = { { TEXT("c4_05.protect"), TEXT("protect") } };
}

// ---------------------------------------------------------------------------------------------------------------
// Sets

void ATNWKOpeningDirector::BuildSetsC4()
{
    using namespace TNWKGreybox;
    const FLinearColor Livery(0.055f, 0.085f, 0.12f);
    const FLinearColor Boxcar(0.20f, 0.10f, 0.075f);

    // ---- People ----
    AddPerson(TEXT("section_hand"), LOCTEXT("SectionHand", "Section hand"), FLinearColor(0.20f, 0.25f, 0.31f), true, false, 1.0f, TEXT("Worker"));
    AddPerson(TEXT("camp_cook"), LOCTEXT("CampCook", "Camp cook"), FLinearColor(0.34f, 0.30f, 0.26f), false, true, 0.95f, TEXT("WorkerWoman"));
    for (int32 Hand = 2; Hand <= 5; ++Hand)
    {
        AddPerson(FName(*FString::Printf(TEXT("c4_hand_%d"), Hand)), LOCTEXT("Hand", "Worker"), FLinearColor(0.20f + 0.03f * (Hand % 3), 0.23f, 0.28f - 0.03f * (Hand % 2)), Hand % 2 == 0, false, 0.96f + 0.02f * Hand, Hand % 2 == 0 ? TEXT("WorkerB") : TEXT("Worker"));
    }
    AddPerson(TEXT("sixmile_guard"), LOCTEXT("Hired", "Hired man"), FLinearColor(0.09f, 0.10f, 0.12f), true, false, 1.02f, TEXT("Hired"));
    for (int32 Man = 2; Man <= 10; ++Man) { AddPerson(FName(*FString::Printf(TEXT("c4_guard_%d"), Man)), LOCTEXT("Hired", "Hired man"), FLinearColor(0.09f, 0.10f, 0.12f), true, false, 0.97f + 0.012f * (Man % 7), TEXT("Hired")); }

    // ---- Sixmile: ground, two tracks, a cut to come out of ----
    MakeGround(TEXT("c4_ground"), C4Rail, 14000.0, 61);
    ATNWKGreyboxSet* Rails = NewSet(C4Rail);
    Rails->SetFixed();
    Things.Add(TEXT("c4_rails"), Rails);
    TArray<FTransform> Pieces;
    TArray<FTransform> Ties;
    const bool bTrack = TNWKArt::Mesh(TEXT("SM_Track")) != nullptr;
    const auto Lay = [&Pieces, &Ties, Rails, bTrack](const FVector& From, const FVector& To)
    {
        const FVector Along = To - From;
        const FRotator Way(0, Along.Rotation().Yaw, 0);
        Pieces.Add(FTransform(Way, (From + To) * 0.5, FVector(Along.Size2D() / 1000.0, 1, 1)));
        if (bTrack) { return; }
        for (const double Side : { -72.0, 72.0 }) { Rails->Add(EShape::Cube, (From + To) * 0.5 + Way.RotateVector(FVector(0, Side, 13)), FVector(Along.Size2D() + 4.0, 8, 12), Iron * 2.2f, Way); }
        for (double At = 30.0; At < Along.Size2D(); At += 62.0) { Ties.Add(FTransform(Way, From + Way.RotateVector(FVector(At, 0, 4)), FVector(0.24, 2.4, 0.1))); }
    };
    for (const TPair<FVector, FVector>& Stub : { TPair<FVector, FVector>(FVector(1300, 5300, 0), FVector(2650, 5300, 0)), TPair<FVector, FVector>(FVector(1500, 5920, 0), FVector(2800, 5920, 0)), TPair<FVector, FVector>(FVector(1250, 16000, 0), FVector(1250, 17600, 0)) }) { Lay(Stub.Key, Stub.Value); }
    for (double Y = -5000.0; Y < 21000.0; Y += 1000.0) { Lay(FVector(C4MainX, Y, 0), FVector(C4MainX, Y + 1000.0, 0)); }
    for (double Y = 500.0; Y < C4StraightY; Y += 900.0) { Lay(FVector(C4SideX, Y, 0), FVector(C4SideX, Y + 900.0, 0)); }
    for (double Y = C4StraightY; Y < C4PointsY; Y += 400.0) { Lay(FVector(C4TrackX(Y, true), Y, 0), FVector(C4TrackX(Y + 400.0, true), Y + 400.0, 0)); }
    if (bTrack) { TNWKArt::Scatter(*Rails, Rails->GetRootComponent(), TEXT("SM_Track"), Pieces, false); }
    else { Rails->Scatter(EShape::Cube, DarkWood, Ties); }
    Rails->Add(EShape::Cube, FVector(C4SideX, 470, 60), FVector(260, 60, 70), DarkWood, FRotator::ZeroRotator, true); // The end of the siding.
    for (const double Side : { -70.0, 70.0 }) { Rails->Add(EShape::Cube, FVector(C4SideX + Side, 440, 50), FVector(26, 80, 120), DarkWood); }

    // The company's fence, with one gate in it. Taller than a corral, and not to be climbed.
    const auto Fence = [Rails](double FromY, int32 Bays)
    {
        const int32 Before = Rails->Mark();
        const double Long = 300.0 * Bays;
        for (const double High : { 60.0, 115.0, 170.0 }) { Rails->Add(EShape::Cube, FVector(C4FenceX, FromY + Long * 0.5, High), FVector(8, Long, 13), DarkWood); }
        for (int32 Bay = 0; Bay <= Bays; ++Bay) { Rails->Add(EShape::Cube, FVector(C4FenceX, FromY + 300.0 * Bay, 92), FVector(16, 16, 190), DarkWood); }
        if (TNWKArt::Mesh(TEXT("SM_FenceRail"))) { for (int32 Bay = 0; Bay < Bays; ++Bay) { Rails->Cover(Before, TEXT("SM_FenceRail"), FVector(C4FenceX, FromY + 300.0 * Bay, 0), FRotator(0, 90, 0), FVector(1, 1, 1.45)); } }
        TNWKSolid::Box(Rails->GetRootComponent(), FVector(C4FenceX, FromY + Long * 0.5, 95), FVector(24, Long, 190));
    };
    Fence(C4GateY + 285.0, 15);
    Fence(C4GateY - 285.0 - 3600.0, 12);
    const int32 GatePosts = Rails->Mark();
    for (const double Side : { -248.0, 248.0 })
    {
        Rails->Add(EShape::Cube, FVector(C4FenceX, C4GateY + Side, 115), FVector(24, 76, 230), DarkWood);
        TNWKSolid::Box(Rails->GetRootComponent(), FVector(C4FenceX, C4GateY + Side, 115), FVector(26, 78, 230));
    }
    Rails->Cover(GatePosts, TEXT("SM_ServiceGatePosts"), FVector(C4FenceX, C4GateY, 0), FRotator(0, 90, 0));
    ATNWKGreyboxSet* Leaf = NewSet(C4Hinge, 90.0f); // Along its own +x, from the hinge.
    Leaf->Add(EShape::Cube, FVector(210, 0, 180), FVector(416, 9, 16), PaleWood);
    Leaf->Add(EShape::Cube, FVector(210, 0, 40), FVector(416, 9, 16), PaleWood);
    for (int32 Bar_ = -3; Bar_ <= 3; ++Bar_) { Leaf->Add(EShape::Cube, FVector(210 + Bar_ * 67.0, 0, 108), FVector(12, 7, 160), PaleWood); }
    Leaf->Add(EShape::Cube, FVector(210, 0, 108), FVector(425, 6, 14), PaleWood, FRotator(17, 0, 0));
    Leaf->Cover(0, TEXT("SM_ServiceGateLeaf"));
    TNWKSolid::Box(Leaf->GetRootComponent(), FVector(210, 0, 95), FVector(410, 14, 190));
    Things.Add(TEXT("c4_gate"), Leaf);
    ATNWKGreyboxSet* Cross = NewSet(C4Cross);
    for (const float Lean : { 45.0f, -45.0f }) { Cross->Add(EShape::Cube, FVector::ZeroVector, FVector(1.2, 5, 34), Paper * 1.2f, FRotator(0, 0, Lean)); }
    for (const float Lean : { 45.0f, -45.0f }) { Cross->Add(EShape::Cube, FVector(28, 0, 0), FVector(1.2, 5, 34), Paper * 1.2f, FRotator(0, 0, Lean)); } // And on the far side.
    Things.Add(TEXT("c4_cross"), Cross);

    // Stacks of ties and crates: high enough to get down behind.
    const auto Stack = [this](const TCHAR* Id, const FVector& At, float Yaw)
    {
        ATNWKGreyboxSet* Set = NewSet(At, Yaw);
        for (int32 Layer = 0; Layer < 4; ++Layer)
        {
            for (int32 Row = -2; Row <= 2; ++Row)
            {
                const bool bLong = Layer % 2 == 0;
                Set->Add(EShape::Cube, bLong ? FVector(0, Row * 25.0, 14.0 + 27.0 * Layer) : FVector(Row * 46.0, 0, 14.0 + 27.0 * Layer), bLong ? FVector(236, 22, 25) : FVector(24, 124, 25), DarkWood * (1.0f + 0.12f * ((Layer + Row + 6) % 3)));
            }
        }
        TNWKSolid::Box(Set->GetRootComponent(), FVector(0, 0, 56), FVector(232, 122, 112));
        Things.Add(Id, Set);
    };
    Stack(TEXT("c4_stack_a"), C4StackA, 90.0f);
    Stack(TEXT("c4_stack_b"), C4StackB, 90.0f);
    Stack(TEXT("c4_stack_c"), C4StackC, 12.0f);
    Stack(TEXT("c4_stack_e"), C4StackE, 8.0f);
    Stack(TEXT("c4_stack_f"), C4StackF, 90.0f);
    ATNWKGreyboxSet* Boxes = NewSet(C4StackD);
    for (const FVector& Each : { FVector(-48, 0, 0), FVector(26, 12, 0), FVector(-14, 4, 41.4), FVector(92, -8, 0) })
    {
        const int32 Before = Boxes->Mark();
        Boxes->Add(EShape::Cube, Each + FVector(0, 0, 20), FVector(62, 47, 41), Wood);
        Boxes->Cover(Before, TEXT("SM_Crate"), Each, FRotator(0, Each.X * 0.4, 0));
    }
    TNWKSolid::Box(Boxes->GetRootComponent(), FVector(20, 0, 40), FVector(200, 60, 80));

    // The rocks the line is watched from.
    ATNWKGreyboxSet* Rocks = NewSet(C4Lookout);
    Rocks->SetFixed();
    for (const FVector& Each : { FVector(150, -250, 0), FVector(170, -40, 0), FVector(150, 200, 0), FVector(60, 400, 0), FVector(40, -440, 0) })
    {
        const int32 Before = Rocks->Mark();
        Rocks->Add(EShape::Sphere, Each + FVector(0, 0, 25), FVector(210, 230, 130), Rock, FRotator(0, Each.Y, 0));
        Rocks->Cover(Before, FMath::Abs(Each.Y) > 220.0 ? TEXT("SM_RockA") : TEXT("SM_RockB"), Each - FVector(0, 0, 12), FRotator(0, Each.Y * 0.8, 0), FVector(1.35, 1.35, 1.25));
        TNWKSolid::Box(Rocks->GetRootComponent(), Each + FVector(0, 0, 45), FVector(150, 200, 90));
    }

    // The cut: rock either side of the main, and a second siding beyond it that nobody has told them about.
    ATNWKGreyboxSet* Cut = NewSet(C4Rail);
    Cut->SetFixed();
    FRandomStream Random(66);
    TArray<FTransform> Crags[2];
    for (double Y = 10900.0; Y < 15200.0; Y += 700.0)
    {
        for (const double Side : { -1.0, 1.0 })
        {
            const double High = Random.FRandRange(700.0f, 1150.0f);
            UStaticMeshComponent* Wall = Cut->Add(EShape::Cube, FVector(C4MainX + Side * 1120.0, Y, High * 0.42), FVector(900, 760, High * 0.84), Rock * Random.FRandRange(0.85f, 1.1f), FRotator(0, Random.FRandRange(-14.0f, 14.0f), 0), true);
            if (!TNWKArt::Mesh(TEXT("SM_CragA"))) { continue; }
            Wall->SetVisibility(false);
            for (const double Out : { 0.0, 1100.0, 2300.0 }) { Crags[Random.RandRange(0, 1)].Add(FTransform(FRotator(Random.FRandRange(-6.0f, 6.0f), Random.FRandRange(0.0f, 360.0f), 0), FVector(C4MainX + Side * (1180.0 + Out), Y, -90), FVector(1.45, 1.45, High / 480.0 * (1.0 + Out / 3600.0)))); }
        }
    }
    TNWKArt::Scatter(*Cut, Cut->GetRootComponent(), TEXT("SM_CragA"), Crags[0], true);
    TNWKArt::Scatter(*Cut, Cut->GetRootComponent(), TEXT("SM_CragB"), Crags[1], true);

    // The switch and its target; the signal and its arm; the shed.
    for (const bool bRed : { false, true })
    {
        ATNWKGreyboxSet* Stand = NewSet(C4Switch, -90.0f); // The line is to its +y.
        Stand->Add(EShape::Cube, FVector(0, 0, 16), FVector(44, 70, 32), Iron * 2.0f);
        Stand->Add(EShape::Cylinder, FVector(0, 0, 95), FVector(9, 9, 190), Iron * 2.0f);
        Stand->Add(EShape::Cube, FVector(0, 40, 62), FVector(7, 86, 7), Iron * 2.4f, FRotator(0, 0, bRed ? -24 : 24));
        Stand->Add(EShape::Cylinder, FVector(0, 0, 176), FVector(50, 50, 2.6), bRed ? FLinearColor(0.42f, 0.03f, 0.03f) : Paper * 1.15f, FRotator(90, 0, 0)); // Its face is along the line.
        Stand->Cover(0, bRed ? TEXT("SM_SwitchStandThrown") : TEXT("SM_SwitchStand"));
        TNWKSolid::Box(Stand->GetRootComponent(), FVector(0, 0, 70), FVector(40, 40, 140));
        Things.Add(bRed ? TEXT("c4_switch_red") : TEXT("c4_switch"), Stand);
    }
    ATNWKGreyboxSet* Post = NewSet(C4Signal);
    Post->Add(EShape::Cylinder, FVector(0, 0, 225), FVector(20, 20, 450), DarkWood);
    Post->Add(EShape::Cone, FVector(0, 0, 462), FVector(30, 30, 26), Iron);
    for (int32 Rung = 1; Rung < 10; ++Rung) { Post->Add(EShape::Cube, FVector(0, -12, 40.0 * Rung), FVector(40, 4, 4), Iron); }
    Post->Cover(0, TEXT("SM_SignalPostBare"), FVector::ZeroVector, FRotator(0, 180, 0)); // Asked for: the made one has its arm fixed.
    TNWKSolid::Box(Post->GetRootComponent(), FVector(0, 0, 120), FVector(26, 26, 240));
    ATNWKGreyboxSet* Arm = NewSet(C4Arm);
    Arm->Add(EShape::Cube, FVector(74, 0, 0), FVector(150, 5, 24), FLinearColor(0.42f, 0.03f, 0.03f));
    Arm->Add(EShape::Cube, FVector(122, 1, 0), FVector(16, 6, 25), Paper);
    Arm->Cover(0, TEXT("SM_SignalArm"));
    Things.Add(TEXT("c4_arm"), Arm);
    ATNWKGreyboxSet* Shed = NewSet(C4Shed, 90.0f);
    Shed->SetFixed();
    Shed->Add(EShape::Cube, FVector(0, 0, 130), FVector(480, 380, 260), Wood, FRotator::ZeroRotator, true);
    Shed->Add(EShape::Cube, FVector(0, -105, 290), FVector(530, 240, 10), DarkWood, FRotator(0, 0, -28));
    Shed->Add(EShape::Cube, FVector(0, 105, 290), FVector(530, 240, 10), DarkWood, FRotator(0, 0, 28));
    Shed->Add(EShape::Cube, FVector(-60, -192, 100), FVector(100, 6, 200), DarkWood);
    Shed->Cover(0, TEXT("SM_TrackShed"));
    ATNWKGreyboxSet* Red = NewSet(C4Shed + FVector(236, 150, 138)); // On a nail by the shed's door.
    int32 Before = Red->Mark();
    Red->Add(EShape::Cylinder, FVector::ZeroVector, FVector(15, 15, 32), Iron);
    Red->Cover(Before, TEXT("SM_Lantern"));
    Red->Add(EShape::Cylinder, FVector::ZeroVector, FVector(13, 13, 15), Paper)->SetMaterial(0, GlowMaterial(FLinearColor(0.55f, 0.01f, 0.02f), 0.7f)); // Railway red, and no light of its own.
    Things.Add(TEXT("c4_red_lamp"), Red);

    // The crew's bunk cars, on the far side of the fence, and what waits behind the cut.
    const auto Wagonette = [this, Boxcar, Livery](const TCHAR* Id, const FVector& At, float Yaw, const TCHAR* Mesh, const FVector& Size, bool bCompany)
    {
        ATNWKGreyboxSet* Set = NewSet(At, Yaw);
        const FLinearColor Paint = bCompany ? Livery : Boxcar;
        Set->Add(EShape::Cube, FVector(0, 0, 108), FVector(Size.X, Size.Y - 30, 26), Iron * 1.6f);
        Set->Add(EShape::Cube, FVector(0, 0, 118 + (Size.Z - 150) * 0.5), FVector(Size.X - 30, Size.Y - 40, Size.Z - 150), Paint);
        Set->Add(EShape::Cube, FVector(0, 0, Size.Z - 26), FVector(Size.X + 10, Size.Y, 14), DarkWood);
        Set->Add(EShape::Cube, FVector(0, 0, Size.Z - 12), FVector(Size.X - 20, Size.Y * 0.55, 18), DarkWood);
        Set->Add(EShape::Cube, FVector(0, -(Size.Y * 0.5 - 18), 212), FVector(150, 8, 186), DarkWood * 0.7f);
        Set->Add(EShape::Cube, FVector(150, -(Size.Y * 0.5 - 14), 212), FVector(140, 6, 190), Paint * 1.35f); // Its door, slid back.
        for (const double End : { -0.33, 0.33 }) { for (const double Off : { -48.0, 48.0 }) { for (const double Side : { -72.0, 72.0 }) { Set->Add(EShape::Cylinder, FVector(Size.X * End + Off, Side, 48), FVector(84, 84, 12), Iron * 1.5f, FRotator(0, 0, 90)); } } }
        if (bCompany) { for (const double Off : { -380.0, -290.0, 300.0, 390.0 }) { Set->Add(EShape::Cube, FVector(Off, -(Size.Y * 0.5 - 19), 252), FVector(56, 6, 64), Paper * 0.5f); } }
        Set->Cover(0, Mesh);
        TNWKSolid::Box(Set->GetRootComponent(), FVector(0, 0, Size.Z * 0.5), FVector(Size.X, Size.Y - 20, Size.Z));
        Things.Add(Id, Set);
        return Set;
    };
    Wagonette(TEXT("c4_bunk_a"), C4BunkCars, 0.0f, TEXT("SM_WorkersCar"), FVector(1200, 280, 380), false);
    Wagonette(TEXT("c4_bunk_b"), C4BunkCars + FVector(180, 620, 0), 0.0f, TEXT("SM_BoxCar"), FVector(1000, 280, 370), false);
    Wagonette(TEXT("c4_hidden_car"), C4Rail + FVector(1250, 16800, 0), 90.0f, TEXT("SM_BoxCar"), FVector(1000, 280, 370), false);

    // ---- The pay train ----
    ATNWKGreyboxSet* Engine = NewSet(C4Rail + FVector(C4MainX, 20000, 0), -90.0f);
    Engine->Add(EShape::Cube, FVector(-20, 0, 108), FVector(860, 210, 26), Iron * 1.6f);
    Engine->Add(EShape::Cylinder, FVector(110, 0, 215), FVector(176, 176, 560), Iron * 1.3f, FRotator(90, 0, 0));
    Engine->Add(EShape::Cylinder, FVector(396, 0, 215), FVector(166, 166, 16), Iron * 2.6f, FRotator(90, 0, 0));
    Engine->Add(EShape::Cylinder, FVector(330, 0, 345), FVector(46, 46, 110), Iron * 1.3f);
    Engine->Add(EShape::Cylinder, FVector(330, 0, 404), FVector(74, 74, 24), Iron * 1.3f);
    Engine->Add(EShape::Sphere, FVector(170, 0, 306), FVector(78, 78, 74), FLinearColor(0.30f, 0.22f, 0.09f));
    Engine->Add(EShape::Cylinder, FVector(40, 0, 312), FVector(52, 52, 60), Iron * 1.3f);
    Engine->Add(EShape::Cube, FVector(-280, 0, 236), FVector(250, 264, 220), Livery);
    Engine->Add(EShape::Cube, FVector(-280, 0, 352), FVector(320, 292, 14), DarkWood);
    for (const double Side : { -1.0, 1.0 })
    {
        Engine->Add(EShape::Cube, FVector(-270, Side * 133, 276), FVector(96, 6, 84), Iron * 0.6f);
        for (const double Along : { -210.0, -40.0 }) { Engine->Add(EShape::Cylinder, FVector(Along, Side * 80, 78), FVector(150, 150, 14), Iron * 2.0f, FRotator(0, 0, 90)); }
        for (const double Along : { 190.0, 300.0 }) { Engine->Add(EShape::Cylinder, FVector(Along, Side * 80, 44), FVector(78, 78, 12), Iron * 2.0f, FRotator(0, 0, 90)); }
        Engine->Add(EShape::Cube, FVector(-30, Side * 94, 78), FVector(330, 7, 14), Iron * 3.4f);
        Engine->Add(EShape::Cube, FVector(432, Side * 48, 48), FVector(74, 12, 66), Iron * 1.8f, FRotator(-32, Side * -24, 0));
    }
    Engine->Add(EShape::Cylinder, FVector(412, 0, 330), FVector(38, 38, 30), Paper * 0.7f, FRotator(90, 0, 0));
    Engine->Cover(0, TEXT("SM_Locomotive"));
    TNWKSolid::Box(Engine->GetRootComponent(), FVector(0, 0, 190), FVector(890, 270, 380));
    Things.Add(TEXT("c4_engine"), Engine);
    ATNWKGreyboxSet* Tender = NewSet(C4Rail + FVector(C4MainX, 20000, 0), -90.0f);
    Tender->Add(EShape::Cube, FVector(0, 0, 108), FVector(550, 230, 26), Iron * 1.6f);
    Tender->Add(EShape::Cube, FVector(0, 0, 190), FVector(530, 262, 140), Livery);
    Tender->Add(EShape::Sphere, FVector(20, 0, 262), FVector(420, 220, 90), Iron * 0.7f);
    for (const double Along : { -190.0, -100.0, 100.0, 190.0 }) { for (const double Side : { -72.0, 72.0 }) { Tender->Add(EShape::Cylinder, FVector(Along, Side, 46), FVector(82, 82, 12), Iron * 1.6f, FRotator(0, 0, 90)); } }
    Tender->Cover(0, TEXT("SM_Tender"));
    TNWKSolid::Box(Tender->GetRootComponent(), FVector(0, 0, 140), FVector(550, 260, 280));
    Things.Add(TEXT("c4_tender"), Tender);
    Wagonette(TEXT("c4_pay_car"), C4Rail + FVector(C4MainX, 20000, 0), 90.0f, TEXT("SM_PayrollCar"), FVector(1100, 280, 380), true);
    Wagonette(TEXT("c4_pay_open"), C4Rail + FVector(C4SideX, C4PayY, 0), 90.0f, TEXT("SM_PayrollCarOpen"), FVector(1100, 280, 380), true);
    Wagonette(TEXT("c4_crew_car"), C4Rail + FVector(C4MainX, 20000, 0), 90.0f, TEXT("SM_WorkersCar"), FVector(1200, 280, 380), false);
    ATNWKGreyboxSet* Smoke = NewSet(C4Rail);
    if (UMaterialInterface* const Coal = TNWKArt::Material(TEXT("M_Smoke")))
    {
        UStaticMesh* const Card = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        for (int32 Index = 0; Index < 16 && Card; ++Index)
        {
            UStaticMeshComponent* Puff = Smoke->Add(EShape::Cube, FVector::ZeroVector, FVector(100), Rock);
            Puff->SetStaticMesh(Card);
            Puff->SetMaterial(0, Coal);
            if (UMaterialInstanceDynamic* Look = Puff->CreateDynamicMaterialInstance(0)) { Look->SetScalarParameterValue(TEXT("Own"), 0.37f * Index); }
            Puff->SetCastShadow(false);
            Puff->SetVisibility(false);
        }
    }
    Things.Add(TEXT("c4_smoke"), Smoke);

    // The safe, stood open in the pay car's door, and what falls out of it.
    ATNWKGreyboxSet* Safe = NewSet(C4Rail);
    Before = Safe->Mark();
    Safe->Add(EShape::Cube, FVector(0, 0, 30), FVector(64, 52, 60), Iron * 1.4f);
    Safe->Cover(Before, TEXT("SM_StrongboxOpen"), FVector::ZeroVector, FRotator::ZeroRotator, FVector(1.25));
    for (const FVector& Each : { FVector(-30, 62, 0), FVector(20, 66, 0), FVector(-6, 64, 24.3) })
    {
        Before = Safe->Mark();
        Safe->Add(EShape::Cube, Each + FVector(0, 0, 12), FVector(42, 28, 24), Iron * 1.6f);
        Safe->Cover(Before, TEXT("SM_CashBox"), Each, FRotator(0, Each.X * 0.3, 0));
    }
    Things.Add(TEXT("c4_safe"), Safe);
    ATNWKGreyboxSet* Spilled = MakeThing(TEXT("c4_sack"), C4Rail, 0.0f, EShape::Sphere, FVector(46, 60, 40), Cloth, TEXT("SM_FlourSack"));
    for (int32 Each = 0; Each < 7; ++Each) { Spilled->Add(EShape::Cube, FVector(38.0 + 13.0 * (Each % 4), -30.0 + 15.0 * (Each % 5), 1.0), FVector(17, 9, 1.4), Paper, FRotator(0, 47.0 * Each, 0)); }
    MakeThing(TEXT("c4_lap"), C4Rail, 0.0f, EShape::Cube, FVector(1, 1, 1), Earth, nullptr); // Where nobody is looking any more.

    // ---- The company store at Riggs ----
    ATNWKGreyboxSet* Store = NewSet(C4Store, -90.0f);
    Store->Add(EShape::Cube, FVector(0, 0, 200), FVector(700, 560, 400), Wood, FRotator::ZeroRotator, true);
    Store->Cover(0, TEXT("SM_SeatShopA"));
    for (const double Window : { -190.0, 190.0 })
    {
        Before = Store->Mark();
        Store->Add(EShape::Cube, FVector(Window, -309, 150), FVector(140, 8, 150), PaleWood);
        Store->Cover(Before, TEXT("SM_WindowBoards"), FVector(Window, -312, 158), FRotator::ZeroRotator, FVector(1.3, 1.0, 1.35));
    }
    Before = Store->Mark();
    Store->Add(EShape::Cube, FVector(0, -330, 318), FVector(420, 6, 48), PaleWood);
    C4Letters(*Store, LOCTEXT("StoreSign", "MERIDIAN COMPANY STORE"), FVector(0, -334, 318), -90.0f, 26.0f);
    Store->Add(EShape::Cube, FVector(0, -316, 156), FVector(52, 2, 66), Paper * 1.15f);
    C4Letters(*Store, LOCTEXT("StoreNotice", "CLOSED"), FVector(0, -318, 176), -90.0f, 13.0f);
    C4Letters(*Store, LOCTEXT("StoreNotice2", "UNTIL ACCOUNTS\nARE SETTLED"), FVector(0, -318, 154), -90.0f, 6.0f);
    C4Letters(*Store, LOCTEXT("StoreNotice3", "By order\nMERIDIAN"), FVector(0, -318, 134), -90.0f, 5.0f);
    Things.Add(TEXT("c4_store"), Store);

    // Nathan's drawing, on a crate by the cottage's step.
    ATNWKGreyboxSet* Receipt = NewSet(FTNWKOpeningPlaces::Cottage + FVector(560, 60, 0), 12.0f);
    Before = Receipt->Mark();
    Receipt->Add(EShape::Cube, FVector(0, 0, 20), FVector(62, 47, 41), Wood);
    Receipt->Cover(Before, TEXT("SM_Crate"));
    Receipt->Add(EShape::Cube, FVector(0, 0, 41.8), FVector(24, 34, 0.5), Paper * 1.15f);
    for (const double Line : { -4.0, 3.0 }) { Receipt->Add(EShape::Cube, FVector(Line, 0, 42.2), FVector(0.8, 28, 0.3), Iron); }
    Receipt->Add(EShape::Cube, FVector(9, 0, 42.2), FVector(0.6, 26, 0.3), Iron);
    Things.Add(TEXT("c4_receipt"), Receipt);

    // ---- Mercy's things ----
    ATNWKGreyboxSet* Slate = NewSet(C4Slate);
    Slate->Add(EShape::Cube, FVector::ZeroVector, FVector(92, 4, 62), PaleWood);
    Slate->Add(EShape::Cube, FVector(0, -2, 0), FVector(82, 3, 52), FLinearColor(0.025f, 0.03f, 0.032f));
    C4Letters(*Slate, LOCTEXT("SlateWords", "BEANS     a while\nFLOUR     less\nCOFFEE  half cups"), FVector(0, -4.2, 0), -90.0f, 9.5f, FColor(205, 205, 196));
    Things.Add(TEXT("c4_slate"), Slate);
    ATNWKGreyboxSet* Plan = NewSet(C4Plan);
    Plan->Add(EShape::Cube, FVector::ZeroVector, FVector(74, 1.2, 50), Paper);
    Plan->Add(EShape::Cube, FVector(-9, -1, 0), FVector(1.4, 1, 44), Iron);
    Plan->Add(EShape::Cube, FVector(6, -1, -6), FVector(1.4, 1, 30), Iron);
    Plan->Add(EShape::Cube, FVector(-1.5, -1, 13), FVector(1.4, 1, 17), Iron, FRotator(62, 0, 0));
    Plan->Add(EShape::Cube, FVector(24, -1, 0), FVector(1.0, 1, 44), Iron);
    for (const FVector& Pin : { FVector(-9, -2, 12), FVector(24, -2, -5), FVector(6, -2, -9) }) { Plan->Add(EShape::Sphere, Pin, FVector(3, 3, 3), FLinearColor(0.42f, 0.03f, 0.03f)); }
    C4Letters(*Plan, LOCTEXT("PlanSwitch", "switch"), FVector(-22, -2, 13), -90.0f, 4.5f);
    C4Letters(*Plan, LOCTEXT("PlanGate", "gate"), FVector(31, -2, -5), -90.0f, 4.5f);
    Things.Add(TEXT("c4_plan"), Plan);
    MakeThing(TEXT("c4_timetable"), FVector(-215, 1190, C4TableTop), 84.0f, EShape::Cube, FVector(62, 44, 0.6), Paper, TEXT("SM_RolledPlan"));
    Things[TEXT("c4_timetable")]->Add(EShape::Cube, FVector(0, 0, 0.8), FVector(58, 40, 0.4), Paper * 1.05f);
    ATNWKGreyboxSet* Sacks = NewSet(FVector(-200, 1125, C4TableTop), 90.0f);
    for (int32 Fold = 0; Fold < 3; ++Fold) { Sacks->Add(EShape::Cube, FVector(0, 0, 2.0 + 3.6 * Fold), FVector(48 - 3 * Fold, 34, 3.4), Cloth * (0.9f + 0.06f * Fold), FRotator(0, 5.0 * Fold, 0)); }
    Things.Add(TEXT("c4_sacks"), Sacks);

    ATNWKGreyboxSet* Bier = NewSet(C4BierAt, 90.0f); // Boards along x, and a blanket over all of it.
    Bier->Add(EShape::Cube, FVector(0, 0, 4), FVector(206, 62, 7), PaleWood);
    Bier->Add(EShape::Sphere, FVector(-10, 0, 20), FVector(176, 50, 36), Cloth * 0.62f);
    Bier->Add(EShape::Sphere, FVector(74, 0, 21), FVector(34, 32, 30), Cloth * 0.62f);
    Bier->Add(EShape::Sphere, FVector(-84, 0, 20), FVector(30, 40, 34), Cloth * 0.62f);
    Bier->Add(EShape::Cube, FVector(-4, 0, 8.5), FVector(196, 58, 4), Cloth * 0.62f);
    Bier->Cover(0, TEXT("SM_Bier"));
    Things.Add(TEXT("c4_bier"), Bier);
    const FVector Cots[] = { FVector(-352, 1075, 0), FVector(-352, 1285, 0), FVector(140, 1452, 0) };
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Cots); ++Index)
    {
        ATNWKGreyboxSet* Cot = NewSet(Cots[Index], Index == 2 ? 0.0f : 90.0f);
        Cot->Add(EShape::Cube, FVector(0, 0, 34), FVector(186, 74, 9), Cloth);
        Cot->Add(EShape::Cube, FVector(20, 0, 42), FVector(140, 78, 8), Cloth * 0.7f);
        Cot->Add(EShape::Cube, FVector(-74, 0, 44), FVector(34, 56, 12), Paper * 0.9f);
        for (const double X : { -86.0, 86.0 }) { for (const double Y : { -32.0, 32.0 }) { Cot->Add(EShape::Cube, FVector(X, Y, 18), FVector(7, 7, 36), Wood); } }
        Cot->Cover(0, TEXT("SM_Cot"));
        Things.Add(FName(*FString::Printf(TEXT("c4_cot_%d"), Index + 1)), Cot);
    }
    ATNWKGreyboxSet* Hat = NewSet(C4HatPeg);
    Hat->Add(EShape::Cylinder, FVector(-2, 0, 14), FVector(3, 3, 14), DarkWood, FRotator(80, 0, 0));
    Hat->Add(EShape::Cylinder, FVector(6, 0, 0), FVector(42, 42, 2.4), FLinearColor(0.11f, 0.10f, 0.055f), FRotator(78, 0, 0));
    Hat->Add(EShape::Cylinder, FVector(12, 0, 1), FVector(20, 22, 15), FLinearColor(0.12f, 0.11f, 0.06f), FRotator(78, 0, 0));
    Things.Add(TEXT("c4_hat"), Hat);
    ATNWKGreyboxSet* Cup = NewSet(C4CupAt);
    Cup->Add(EShape::Cylinder, FVector(0, 0, 4.5), FVector(8, 8, 9), Iron * 3.0f);
    Cup->Cover(0, TEXT("SM_Cup"));
    Cup->Add(EShape::Cube, FVector(0, 10, 0.8), FVector(15, 1.4, 0.8), FLinearColor(0.35f, 0.33f, 0.29f));
    Cup->Add(EShape::Sphere, FVector(9, 10, 1.0), FVector(6, 4, 1.4), FLinearColor(0.35f, 0.33f, 0.29f));
    Things.Add(TEXT("c4_cup"), Cup);
    ATNWKGreyboxSet* Book = NewSet(FVector(-200, 1240, C4TableTop), 70.0f);
    Book->Add(EShape::Cube, FVector(0, 0, 1.6), FVector(21, 15, 3.2), FLinearColor(0.10f, 0.05f, 0.03f));
    Book->Add(EShape::Cube, FVector(0, 0.4, 1.6), FVector(20, 14.6, 2.4), Paper);
    Book->Add(EShape::Cube, FVector(-13, 2, 0.6), FVector(16, 0.8, 0.8), FLinearColor(0.30f, 0.22f, 0.09f), FRotator(0, 30, 0));
    Things.Add(TEXT("c4_tally"), Book);
    ATNWKGreyboxSet* Glasses = NewSet(FVector(-190, 1140, C4TableTop), 50.0f);
    for (const double Side : { -3.6, 3.6 }) { Glasses->Add(EShape::Cylinder, FVector(Side, 0, 0.7), FVector(6, 6, 0.8), Iron * 2.0f); }
    Glasses->Add(EShape::Cube, FVector(0, -7, 0.4), FVector(0.7, 13, 0.5), DarkWood, FRotator(0, 24, 0));
    Things.Add(TEXT("c4_glasses"), Glasses);
    ATNWKGreyboxSet* Envelope = NewSet(FVector(-230, 1190, C4TableTop), 80.0f);
    Envelope->Add(EShape::Cube, FVector(0, 0, 0.7), FVector(19, 11, 1.4), Paper * 1.1f);
    Envelope->Add(EShape::Cube, FVector(0, 0, 1.5), FVector(12, 0.8, 0.2), Iron);
    Things.Add(TEXT("c4_envelope"), Envelope);

    // What they borrowed to go, and has to go back clean.
    ATNWKGreyboxSet* Blanket = NewSet(C4Tack);
    Blanket->Add(EShape::Cube, FVector(0, 0, 9), FVector(74, 58, 16), FLinearColor(0.20f, 0.12f, 0.10f));
    Blanket->Add(EShape::Cube, FVector(0, 0, 17.4), FVector(74, 12, 1), Cloth);
    Things.Add(TEXT("c4_tack_1"), Blanket);
    ATNWKGreyboxSet* Collar = NewSet(C4Tack + FVector(20, 95, 0));
    for (int32 Bend = 0; Bend < 12; ++Bend) { const double A = Bend * PI / 6.0; Collar->Add(EShape::Sphere, FVector(24.0 * FMath::Cos(A), 33.0 * FMath::Sin(A), 9), FVector(21, 21, 17), FLinearColor(0.11f, 0.06f, 0.035f)); }
    Things.Add(TEXT("c4_tack_2"), Collar);
    ATNWKGreyboxSet* Canvas = NewSet(C4Tack + FVector(-15, 190, 0));
    Canvas->Add(EShape::Cube, FVector(0, 0, 7), FVector(80, 54, 13), Cloth * 1.05f, FRotator(0, 8, 0));
    Things.Add(TEXT("c4_tack_3"), Canvas);
    ATNWKGreyboxSet* Wash = NewSet(C4Line);
    for (const double End : { -200.0, 200.0 }) { Wash->Add(EShape::Cube, FVector(End, 0, 95), FVector(10, 10, 190), DarkWood); }
    Wash->Add(EShape::Cube, FVector(0, 0, 184), FVector(400, 1.6, 1.6), Cloth);
    Things.Add(TEXT("c4_wash"), Wash);

    ATNWKGreyboxSet* Handbill = NewSet(C4Bill, 2.0f);
    Handbill->Add(EShape::Cube, FVector::ZeroVector, FVector(50, 1.2, 68), Paper * 1.2f);
    C4Letters(*Handbill, LOCTEXT("Bill1", "MERCY ROBBERS"), FVector(0, -1.2, 22), -90.0f, 7.0f);
    C4Letters(*Handbill, LOCTEXT("Bill2", "ATTACK PAYROLL\nENDANGER WORKERS"), FVector(0, -1.2, 6), -90.0f, 5.2f);
    C4Letters(*Handbill, LOCTEXT("Bill3", "MERIDIAN"), FVector(0, -1.2, -24), -90.0f, 4.6f);
    Things.Add(TEXT("c4_bill"), Handbill);
    ATNWKGreyboxSet* Bundles = NewSet(FVector(-215, 1180, C4TableTop), 90.0f);
    for (int32 Index = 0; Index < 5; ++Index)
    {
        Before = Bundles->Mark();
        const FVector At(-64.0 + 31.0 * Index, (Index % 2) * 7.0 - 3.0, 0);
        Bundles->Add(EShape::Cube, At + FVector(0, 0, 3), FVector(24, 33, 6), Paper);
        Bundles->Add(EShape::Cube, At + FVector(0, 0, 3.2), FVector(25, 1.6, 6.4), DarkWood);
        Bundles->Cover(Before, TEXT("SM_PaperBundle"), At, FRotator(0, 90.0 + 6.0 * Index, 0));
    }
    Things.Add(TEXT("c4_bundles"), Bundles);
    MakeThing(TEXT("c4_pile"), FVector(-200, 1240, C4TableTop), 82.0f, EShape::Cube, FVector(32, 44, 9), Paper, TEXT("SM_NewspaperStack"));

    MakeWagon(TEXT("c4_cart"), C4Riggs + FVector(0, -90000, 0), 0.0f);
    for (const TPair<FName, TObjectPtr<ATNWKGreyboxSet>>& Each : Things) { if (Each.Key.ToString().StartsWith(TEXT("c4_"))) { ShowThing(Each.Key, false); } }
    DressC4();
}

void ATNWKOpeningDirector::DressC4()
{
    if (!Things.Contains(TEXT("c4_pile"))) { return; }
    // Sixmile is a place of its own: what stands there always stands there.
    for (const TCHAR* Fixed : { TEXT("c4_ground"), TEXT("c4_rails"), TEXT("c4_gate"), TEXT("c4_stack_a"), TEXT("c4_stack_b"), TEXT("c4_stack_c"), TEXT("c4_stack_e"), TEXT("c4_stack_f"), TEXT("c4_switch"), TEXT("c4_arm"), TEXT("c4_bunk_a"), TEXT("c4_bunk_b"), TEXT("c4_hidden_car") }) { ShowThing(Fixed, true); }
    PlaceThing(TEXT("c4_gate"), C4Hinge, 90.0f);
    ShowThing(TEXT("c4_switch_red"), false);
    Thing(TEXT("c4_arm"))->SetActorLocationAndRotation(C4Arm, C4ArmStop);
    ShowThing(TEXT("c4_cross"), IsDone(TEXT("C4_02")));
    ShowThing(TEXT("c4_red_lamp"), !IsDone(TEXT("C4_02")));
    PlaceThing(TEXT("c4_red_lamp"), C4Shed + FVector(236, 150, 138));
    ShowThing(TEXT("c4_red_lamp"), !IsDone(TEXT("C4_02")));
    for (const TCHAR* Each : C4Train) { ShowThing(Each, false); }
    ShowThing(TEXT("c4_pay_open"), false);
    for (const TCHAR* Each : { TEXT("c4_receipt"), TEXT("c4_smoke"), TEXT("c4_safe"), TEXT("c4_sack"), TEXT("c4_lap"), TEXT("c4_timetable"), TEXT("c4_sacks"), TEXT("c4_bier"), TEXT("c4_tally"), TEXT("c4_glasses"), TEXT("c4_envelope"), TEXT("c4_tack_1"), TEXT("c4_tack_2"), TEXT("c4_tack_3"), TEXT("c4_wash"), TEXT("c4_bundles"), TEXT("c4_pile") })
    {
        Thing(Each)->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
        ShowThing(Each, false);
    }
    const bool bMoved = IsDone(TEXT("C5_02")); // Mercy's people have gone north, with what was on the walls.
    ShowThing(TEXT("c4_store"), IsDone(TEXT("C3_05")) && !IsDone(TEXT("C4_05")));
    ShowThing(TEXT("c4_slate"), IsDone(TEXT("C4_01")) && !bMoved);
    ShowThing(TEXT("c4_plan"), IsDone(TEXT("C4_02")) && !bMoved);
    ShowThing(TEXT("c4_hat"), IsDone(TEXT("C4_04")) && !bMoved);
    ShowThing(TEXT("c4_cup"), IsDone(TEXT("C4_04")) && !bMoved);
    PlaceThing(TEXT("c4_cup"), C4CupAt);
    ShowThing(TEXT("c4_cup"), IsDone(TEXT("C4_04")) && !bMoved);
    ShowThing(TEXT("c4_bill"), IsDone(TEXT("C4_05")) && !bMoved);
    const FString Hurt = FlagOf(TEXT("c4_03.injuries"));
    const int32 Cots = !IsDone(TEXT("C4_03")) || bMoved ? 0 : Hurt == TEXT("few") ? 1 : Hurt == TEXT("some") ? 2 : 3;
    for (int32 Index = 1; Index <= 3; ++Index) { ShowThing(FName(*FString::Printf(TEXT("c4_cot_%d"), Index)), Index <= Cots); }
    if (ATNWKGreyboxWagon* Cart = OtherWagon(TEXT("c4_cart")))
    {
        Cart->StopNow();
        Cart->SetActorHiddenInGame(true);
        Cart->SetActorLocationAndRotation(C4Riggs + FVector(0, -90000, 0), FRotator::ZeroRotator);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C4_01 Money Already Owed

void ATNWKOpeningDirector::BuildC4_01(FName Stage)
{
    ATNWKGreyboxPerson* Nell = Person(TEXT("nell"));
    ATNWKGreyboxPerson* Cook = Person(TEXT("camp_cook"));
    const FVector OnTable(-205, 1190, 92);
    const auto Evening = [this](bool bCounted, bool bNathan)
    {
        if (Player()->IsMounted()) { GetOffAtOnce(); }
        StageMercy(true, true);
        SetSky(18, 40, ETNWKAtmosphereWeather::Overcast, 0.1f);
        ShowThing(TEXT("c4_sacks"), true);
        ShowThing(TEXT("c4_slate"), bCounted);
        ShowThing(TEXT("c4_timetable"), bNathan);
        ShowPerson(TEXT("bea"), FVector(-335, 1185, 0), 0.0f)->LookAt(Player());
        ShowPerson(TEXT("nell"), FVector(-215, 1345, 0), -80.0f)->LookAt(Player());
        ShowPerson(TEXT("rosa"), FVector(-345, 1290, 0), -20.0f);
        ShowPerson(TEXT("silas"), FVector(-330, 1060, 0), 40.0f);
        ShowPerson(TEXT("tom"), FVector(-160, 1405, 0), -40.0f)->LookAt(Player());
        PlacePlayer(FVector(20, 1060, 0), 140.0f);
        if (bNathan)
        {
            ShowPerson(TEXT("nathan"), FVector(-215, 1040, 0), 90.0f);
            ShowPerson(TEXT("june"), FVector(75, 955, 0), 130.0f);
            PlacePlayer(FVector(-95, 1175, 0), 170.0f);
        }
    };

    if (Stage == TEXT("shortage"))
    {
        StageMercy(true, true);
        SetSky(10, 0, ETNWKAtmosphereWeather::Overcast, 0.1f);
        PlaceHorse(C4Store + FVector(-1080, -640, 0), 80.0f);
        PlacePlayer(C4Store + FVector(-980, -430, 0), 38.0f);
        ShowPerson(TEXT("nell"), C4Store + FVector(-545, 95, 0), 10.0f);
        ShowPerson(TEXT("section_hand"), C4Store + FVector(-590, -190, 0), 20.0f);
        ShowPerson(TEXT("camp_cook"), C4Store + FVector(-660, -330, 0), 40.0f);
        Add(Do([this]() { Caption(LOCTEXT("StoreShut", "[Riggs Station. Mercy is out of flour, and the company store has its shutters up.]"), 5.0f); }));
        Add(Use(LOCTEXT("WhyShut", "See why the store is shut"), C4StoreDoor + FVector(0, 0, 150), LOCTEXT("ReadShut", "Read the notice"), 0.8f, 280.0f));
        Add(Do([Nell]() { Nell->LookAt(nullptr); }));
        Add(Say({ TEXT("c4_01_nell_0010") }));
        Add(Use(LOCTEXT("PastShutter", "Look in past the shutter"), C4StoreDoor + FVector(0, -190, 150), LOCTEXT("EyeShutter", "Put your eye to the gap"), 0.8f, 280.0f));
        Add(Do([this]() { Caption(LOCTEXT("FullShelves", "[Flour to the ceiling. Coffee. Lamp oil. Nobody behind the counter.]"), 4.5f); }));
        Add(Say({ TEXT("c4_01_amos_0010"), TEXT("c4_01_section_hand_0010"), TEXT("c4_01_nell_0020"), TEXT("c4_01_section_hand_0020"), TEXT("c4_01_nell_0030"), TEXT("c4_01_camp_cook_0010") }));
        Add(UseOn(LOCTEXT("FindSomething", "See what you have in your saddlebag"), Horse, FVector(-30, 0, 30), LOCTEXT("TakeBiscuit", "Take out Tom's biscuit"), 250.0f, 95.0));
        Add(Do([this]() { bCarrying = true; Caption(LOCTEXT("ThreeDays", "[Three days' worth, in a clean cloth. It was for the ride.]"), 4.0f); }));
        Add(UseOn(LOCTEXT("GiveCook", "Give it to the camp's cook"), Cook, FVector(0, 0, 100), LOCTEXT("GiveIt", "Give her all of it"), 220.0f, 125.0));
        Add(Do([this]() { bCarrying = false; }));
        Add(Say({ TEXT("c4_01_amos_0020"), TEXT("c4_01_camp_cook_0020") }));
        Add(Do([this]() { ShowPerson(TEXT("nathan"), C4Store + FVector(-1040, 420, 0), -60.0f); }));
        Add(WaitFor(TEXT("nathan"), C4Store + FVector(-850, 10, 0), 190.0f));
        Add(TurnToPerson(TEXT("nathan")));
        Add(Say({ TEXT("c4_01_nathan_0010") }));
        Add(MountUp(LOCTEXT("EmptyHome", "Mount up. Take the empty sacks home")));
        Add(Wait(0.8f));
    }
    else if (Stage == TEXT("plan"))
    {
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("PlanTitle", "The Reading Room");
        Card.Line = LOCTEXT("PlanLine", "Mercy, that evening");
        Add(Cover(Card, [Evening]() { Evening(false, false); }));
        Add(Use(LOCTEXT("WhatsLeft", "See what Mercy has left to eat"), FVector(-250, 1455, 150), LOCTEXT("CountShelf", "Count what's on the shelf"), 1.0f, 190.0f));
        Add(Say({ TEXT("c4_01_tom_0010"), TEXT("c4_01_bea_0010") }));
        Add(Use(LOCTEXT("ChalkIt", "Chalk it on the slate"), C4Slate + FVector(0, -20, -30), LOCTEXT("ChalkVerb", "Write it up"), 1.6f, 190.0f));
        Add(Do([this]() { ShowThing(TEXT("c4_slate"), true); Sound->PlayAt(ETNWKSynthSound::Scrape, C4Slate, 0.25f, 1.6f); }));
        Add(Say({ TEXT("c4_01_amos_0030"), TEXT("c4_01_tom_0020") }));
        Add(Do([this]()
        {
            ShowPerson(TEXT("nathan"), FVector(0, 640, 0), 90.0f)->WalkTo(FVector(-215, 1040, 0), 170.0f);
            ShowPerson(TEXT("june"), FVector(60, 480, 0), 90.0f)->WalkTo(FVector(75, 955, 0), 150.0f);
            Caption(LOCTEXT("NathanComes", "[Nathan, with something rolled up under his arm. June has come to see that he goes home again.]"), 5.0f);
        }));
        Add(GoTo(LOCTEXT("ToTable", "Go to the table"), FVector(-100, 1175, 0), 85.0f));
        Add(Until(FText(), [this, Waited = MakeShared<float>(0.0f)](float DeltaSeconds) { return !Person(TEXT("nathan"))->IsWalking() || (*Waited += DeltaSeconds) > 12.0f; }));
        Add(Do([this]() { ShowThing(TEXT("c4_timetable"), true); Sound->PlayFlat(ETNWKSynthSound::Paper, 0.5f); }));
        Add(Use(LOCTEXT("HoldSheet", "It rolls itself up again. Hold it flat for him"), OnTable, LOCTEXT("HoldFlat", "Hold the corner down"), 1.0f, 190.0f));
        Add(Say({ TEXT("c4_01_nathan_0020") }));
    }
    else if (Stage == TEXT("decide"))
    {
        if (CoverApi->IsCovered()) { Evening(true, true); }
        Add(Say({ TEXT("c4_01_bea_0020"), TEXT("c4_01_nell_0040"), TEXT("c4_01_bea_0030"), TEXT("c4_01_nell_0050") }));
        Add(UseOn(LOCTEXT("NellPencil", "Nell wants it in writing"), Nell, FVector(0, 0, 100), LOCTEXT("GivePencil", "Give her your pencil"), 250.0f, 125.0));
        Add(Do([this]() { Sound->PlayFlat(ETNWKSynthSound::Paper, 0.4f); Caption(LOCTEXT("SheWrites", "[She writes it on a flour sack, dates it, and signs it.]"), 4.0f); }));
        Add(Say({ TEXT("c4_01_bea_0040"), TEXT("c4_01_nathan_0030"), TEXT("c4_01_june_0010") }));
        Add(Wait(0.6f));
        Add(Say({ TEXT("c4_01_bea_0050"), TEXT("c4_01_nell_0060"), TEXT("c4_01_amos_0040") }));
        Add(Use(LOCTEXT("TakeSheet", "Take the timetable"), OnTable, LOCTEXT("RollSheet", "Roll it up and take it"), 1.2f, 190.0f));
        Add(Do([this]() { ShowThing(TEXT("c4_timetable"), false); Sound->PlayFlat(ETNWKSynthSound::Paper, 0.5f); Caption(LOCTEXT("NobodyElse", "[Nobody else says no.]"), 4.0f); }));
        Add(Wait(3.5f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C4_02 Signals and Switches

void ATNWKOpeningDirector::BuildC4_02(FName Stage)
{
    ATNWKGreyboxPerson* Silas = Person(TEXT("silas"));
    ATNWKGreyboxPerson* Walker = Person(TEXT("c4_guard_5"));
    const FVector BehindA = C4StackA + FVector(-125, 0, 0);
    const FVector BehindB = C4StackB + FVector(118, 0, 0);
    const FVector Rail = C4Rail + FVector(C4FenceX, 4700, 0);
    /** The fifth man, up and down the fence. */
    const auto Walk = [this, Walker]()
    {
        Escort = [Walker, bUp = MakeShared<bool>(true)](float)
        {
            if (Walker->IsWalking()) { return; }
            *bUp = !*bUp;
            Walker->WalkTo(C4Rail + FVector(500, *bUp ? 6300 : 3300, 0), 135.0f);
        };
    };
    const auto Line = [this, Walk](const FVector& Feet, float Yaw)
    {
        StageMercy(true, true);
        SetSky(6, 10, ETNWKAtmosphereWeather::Mist, 0.2f);
        for (const FC4Post& Post : C4Posts()) { ShowPerson(Post.Who, Post.At, Post.Yaw); }
        PlaceHorse(C4Rail + FVector(-2300, 4300, 0), 40.0f);
        PlacePlayer(Feet, Yaw);
        Walk();
    };

    if (Stage == TEXT("scout"))
    {
        const FVector Step = FTNWKOpeningPlaces::Cottage + FVector(560, 60, 0);
        StageMercy(true, true);
        SetSky(5, 50, ETNWKAtmosphereWeather::Mist, 0.1f);
        ShowThing(TEXT("c4_receipt"), true);
        PlaceHorse(Step + FVector(420, -520, 0), 90.0f);
        PlacePlayer(Step + FVector(190, -150, 0), 150.0f);
        ShowPerson(TEXT("nathan"), Step + FVector(-80, 60, 0), -20.0f)->LookAt(Player());
        ShowPerson(TEXT("june"), Step + FVector(-90, -95, 0), 10.0f)->LookAt(Player());
        Add(Do([this]() { Caption(LOCTEXT("PriceDawn", "[The Prices' cottage at Riggs. Archie is asleep. Everybody is keeping their voice down.]"), 5.0f); }));
        Add(UseOn(LOCTEXT("JuneCup", "June is holding out a cup of coffee"), Person(TEXT("june")), FVector(20, 0, 100), LOCTEXT("TakeCup", "Take it"), 210.0f, 125.0));
        Add(Use(LOCTEXT("SeeDrawing", "Look at what Nathan has drawn"), Step + FVector(0, 0, 60), LOCTEXT("StillReceipt", "Hold the paper still"), 1.0f, 190.0f));
        Add(Say({ TEXT("c4_02_nathan_0010"), TEXT("c4_02_amos_0010"), TEXT("c4_02_nathan_0020"), TEXT("c4_02_june_0010"), TEXT("c4_02_nathan_0030"), TEXT("c4_02_june_0020") }));
        Add(Do([this]() { Sound->PlayFlat(ETNWKSynthSound::Paper, 0.5f); Caption(LOCTEXT("OnRent", "[Two tracks, a gate and four boxes, on the back of one month's rent.]"), 4.0f); }));
        Add(Wait(2.0f));

        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("SixmileTitle", "Sixmile");
        Card.Line = LOCTEXT("SixmileLine", "The company's line into the timber, an hour later");
        Add(Cover(Card, [this, Line]()
        {
            Line(C4Lookout + FVector(-640, -520, 0), 42.0f);
            ShowPerson(TEXT("silas"), C4Lookout + FVector(-430, -330, 0), 42.0f)->WalkTo(C4Lookout + FVector(-20, 150, 0), 210.0f);
        }));
        Add(GoTo(LOCTEXT("ToRocks", "Follow Silas to the rocks above the line"), C4Lookout, 130.0f));
        Add(Say({ TEXT("c4_02_silas_0010"), TEXT("c4_02_amos_0020") }));

        // Counting: each man is found by looking at him, from cover. Whoever is stuck is shown the next one.
        FTNWKOpeningStep Count;
        Count.Objective = LOCTEXT("CountMen", "Nathan counted six. Look along the line and find them");
        Count.Tick = [this, Posts = C4Posts(), Found = MakeShared<TSet<int32>>(), On = MakeShared<int32>(INDEX_NONE), Held = MakeShared<float>(0.0f), Since = MakeShared<float>(0.0f)](float DeltaSeconds)
        {
            const APlayerController* PC = Controller();
            if (!PC || !PC->PlayerCameraManager) { return false; }
            const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
            const FVector Look = PC->PlayerCameraManager->GetCameraRotation().Vector();
            int32 Best = INDEX_NONE;
            double Least = 5.5;
            int32 Next = INDEX_NONE;
            for (int32 Index = 0; Index < Posts.Num(); ++Index)
            {
                if (Found->Contains(Index)) { continue; }
                if (Next == INDEX_NONE) { Next = Index; }
                const FVector Chest = Person(Posts[Index].Who)->GetActorLocation() + FVector(0, 0, 130);
                const double Off = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(Look, (Chest - Eye).GetSafeNormal())));
                FCollisionQueryParams Params(SCENE_QUERY_STAT(TNWKCountMen), false, Player());
                if (Off < Least && !GetWorld()->LineTraceTestByChannel(Eye, Chest, ECC_Visibility, Params)) { Least = Off; Best = Index; }
            }
            if (Next == INDEX_NONE) { HideMarkers(); return *Since > 2.0f || (*Since += DeltaSeconds) > 2.0f; }
            *Held = Best == *On && Best != INDEX_NONE ? *Held + DeltaSeconds : 0.0f;
            *On = Best;
            *Since += DeltaSeconds;
            Goal.LookAt = Person(Posts[Next].Who)->GetActorLocation() + FVector(0, 0, 130);
            if (*Since > 14.0f) { ShowMarker(0, Person(Posts[Next].Who)->GetNameLocation() + FVector(0, 0, 60)); }
            if (*Held > 0.55f)
            {
                Found->Add(Best);
                *Held = 0.0f;
                *Since = 0.0f;
                HideMarkers();
                Sound->PlayFlat(ETNWKSynthSound::Click, 0.35f);
                Caption(Posts[Best].Seen, 3.0f);
            }
            return false;
        };
        Add(MoveTemp(Count));
        Add(Do([this]() { Caption(LOCTEXT("AllSix", "[Six. The way Nathan said.]"), 3.0f); }));
        Add(TurnTo(C4Rail + FVector(C4MainX, 11000, 0)));
        Add(Say({ TEXT("c4_02_silas_0020"), TEXT("c4_02_amos_0030") }));
        Add(TurnToPerson(TEXT("silas")));
        Add(Say({ TEXT("c4_02_silas_0030"), TEXT("c4_02_amos_0040") }));
        Add(Choose({ LOCTEXT("GoQuiet", "Take it quietly, at the switch"), LOCTEXT("GoArmed", "Take it fast, on the grade") }, [this](int32 Option)
        {
            Missions->ChooseApproach(Option == 0 ? TEXT("quiet") : TEXT("armed"));
            Add(Say({ Option == 0 ? TEXT("c4_02_amos_0050") : TEXT("c4_02_amos_0060") }));
        }));
    }
    else if (Stage == TEXT("evac_plan"))
    {
        if (CoverApi->IsCovered())
        {
            Line(C4Lookout, 20.0f);
            ShowPerson(TEXT("silas"), C4Lookout + FVector(-20, 150, 0), 0.0f);
        }
        else { Walk(); }
        ShowPerson(TEXT("section_hand"), C4Rail + FVector(1420, 4640, 0), 180.0f);
        Add(Say({ TEXT("c4_02_amos_0070"), TEXT("c4_02_silas_0040"), TEXT("c4_02_amos_0080") }));

        // From one stack to the next while the walking man's back is turned. Seen for a second, and it is back behind the last one.
        const auto Cross = [this, Walker](const auto& Self, const FText& Objective, const FVector& From, const FVector& To) -> FTNWKOpeningStep
        {
            FTNWKOpeningStep Out;
            Out.Objective = Objective;
            Out.Begin = [this, To]() { ShowMarker(0, To + FVector(0, 0, 190)); };
            Out.Tick = [this, Walker, Self, Objective, From, To, Seen = MakeShared<float>(0.0f), bGo = MakeShared<bool>(false)](float DeltaSeconds)
            {
                const FVector Me = PlayerLocation();
                if (FVector::Dist2D(Me, To) < 95.0)
                {
                    HideMarkers();
                    return true;
                }
                const FVector Him = Walker->GetActorLocation();
                const FVector Apart = (Me - Him) * FVector(1, 1, 0);
                const bool bFacing = FVector::DotProduct(Walker->GetActorForwardVector(), Apart.GetSafeNormal()) > 0.55;
                const bool bDown = FVector::Dist2D(Me, From) < 130.0 || Me.X < C4Rail.X - 900.0;
                *Seen = bFacing && !bDown && Apart.Size() < 1700.0 ? *Seen + DeltaSeconds : FMath::Max(0.0f, *Seen - DeltaSeconds);
                *bGo |= FVector::DotProduct(Walker->GetActorForwardVector(), ((To - Him) * FVector(1, 1, 0)).GetSafeNormal()) < 0.0 && FVector::Dist2D(To, Him) > 350.0;
                if (*bGo) { SetGoal(To, 30.0f); }
                if (*Seen < 1.0f) { return false; }
                HideMarkers();
                Sound->PlayAt(ETNWKSynthSound::Whistle, Him + FVector(0, 0, 150), 0.4f);
                Steps.Insert(Self(Self, Objective, From, To), StepIndex + 1);
                Steps.Insert(Cover(FTNWKCoverCard(), [this, From, To]()
                {
                    PlacePlayer(From, static_cast<float>((To - From).Rotation().Yaw));
                    Caption(LOCTEXT("SeenHim", "[He looked round. Down again, and wait for his back.]"), 4.0f);
                }), StepIndex + 1);
                return true;
            };
            return Out;
        };
        Add(Cross(Cross, LOCTEXT("CrossOne", "Cross to the stacked ties while the walking man's back is turned"), C4Lookout, BehindA));
        Add(Do([Silas, BehindA]() { Silas->WalkTo(BehindA + FVector(-20, 105, 0), 330.0f); }));
        Add(Cross(Cross, LOCTEXT("CrossTwo", "Wait for him to turn. Then get to the stack by the fence"), BehindA, BehindB));
        Add(Do([this, Silas, Walker, BehindB]()
        {
            Escort = nullptr;
            Walker->WalkTo(C4Rail + FVector(300, 2850, 0), 135.0f);
            Silas->WalkTo(BehindB + FVector(-6, -130, 0), 330.0f);
            Caption(LOCTEXT("OffHeGoes", "[He goes off down the line to talk to the man on the crate.]"), 4.0f);
        }));
        Add(Use(LOCTEXT("SeeGate", "Look at the service gate"), C4Gate + FVector(-20, 130, 105), LOCTEXT("SeeChain", "Try the chain"), 0.8f, 200.0f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Knock, C4Gate, 0.5f, 1.5f); Caption(LOCTEXT("ChainNew", "[A new chain on an old gate. It opens outward, and the ground beyond it is clear.]"), 4.5f); }));
        Add(TurnToPerson(TEXT("silas")));
        Add(Say({ TEXT("c4_02_silas_0050"), TEXT("c4_02_amos_0090") }));
        Add(Use(LOCTEXT("ToBunks", "Somebody is up, over by the crew's bunk cars. Go and see who"), Rail + FVector(-20, 0, 100), LOCTEXT("DuckRails", "Duck through the rails"), 0.6f, 190.0f));
        Add(Do([this, Rail]() { StandPlayer(Rail + FVector(95, 0, 0), 0.0f); Person(TEXT("section_hand"))->LookAt(Player()); }));
        Add(GoTo(FText(), C4Rail + FVector(1265, 4640, 0), 110.0f));
        Add(TurnToPerson(TEXT("section_hand")));
        Add(Say({ TEXT("c4_02_section_hand_0010"), TEXT("c4_02_amos_0100"), TEXT("c4_02_section_hand_0020") }));
        Add(Say({ TEXT("c4_02_amos_0110"), TEXT("c4_02_section_hand_0030"), TEXT("c4_02_amos_0120"), TEXT("c4_02_section_hand_0040"), TEXT("c4_02_amos_0130") }));
        Add(Use(LOCTEXT("MarkGate", "Mark the gate so the crew will know it"), C4Cross + FVector(45, 0, -10), LOCTEXT("ChalkCross", "Chalk a cross on the post"), 1.2f, 190.0f));
        Add(Do([this]() { ShowThing(TEXT("c4_cross"), true); Sound->PlayAt(ETNWKSynthSound::Scrape, C4Gate, 0.3f, 1.6f); }));
        Add(Wait(1.6f));
    }
    else if (Stage == TEXT("signals"))
    {
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("WatchTitle", "Half Past Six");
        Card.Line = LOCTEXT("WatchLine", "The hired men go down the line for their coffee");
        const auto Shed = [this]()
        {
            StageMercy(true, true);
            SetSky(6, 40, ETNWKAtmosphereWeather::Mist, 0.2f);
            ShowThing(TEXT("c4_cross"), true);
            for (int32 Man = 2; Man <= 6; ++Man) { ShowPerson(FName(*FString::Printf(TEXT("c4_guard_%d"), Man)), C4Rail + FVector(-60 + 110 * Man, 4200 - 130 * (Man % 3), 0), -90.0f)->WalkTo(C4Rail + FVector(60 + 90 * Man, 2300 - 90 * (Man % 2), 0), 150.0f); }
            ShowPerson(TEXT("sixmile_guard"), C4Rail + FVector(-520, 10300, 0), 90.0f);
            PlaceHorse(C4Rail + FVector(-1750, 6500, 0), 200.0f);
            ShowPerson(TEXT("silas"), C4Shed + FVector(230, -330, 0), 30.0f)->LookAt(Player());
            PlacePlayer(C4Shed + FVector(420, -480, 0), 118.0f);
        };
        if (CoverApi->IsCovered()) { Shed(); }
        else { Add(Cover(Card, Shed)); }
        const FVector Nail = C4Shed + FVector(262, 150, 130);
        Add(Use(LOCTEXT("GetLamp", "Get what the switch needs from the track shed"), Nail, LOCTEXT("TakeLamp", "Take the red lamp"), 0.6f, 200.0f));
        Add(Do([this]() { ShowThing(TEXT("c4_red_lamp"), false); }));
        Add(Use(FText(), Nail - FVector(0, 0, 20), LOCTEXT("TakeKey", "Take the switch key off the nail"), 0.6f, 200.0f));
        Add(Do([this, Silas]() { Silas->WalkTo(C4Switch + FVector(-190, -120, 0), 240.0f); }));
        const FText Learn = LOCTEXT("LearnSwitch", "Learn the switch. The hired men won't be long");
        Add(Use(Learn, C4Switch + FVector(-40, 0, 90), LOCTEXT("ThrowIt", "Unlock it and throw it over"), 1.6f, 190.0f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Scrape, C4Switch, 0.8f, 0.8f); Sound->PlayAt(ETNWKSynthSound::Knock, C4Switch, 0.8f, 0.6f); }));
        Add(Do([this]() { ShowThing(TEXT("c4_switch"), false); ShowThing(TEXT("c4_switch_red"), true); }));
        Add(Do([this]() { Caption(LOCTEXT("GoesRed", "[The target swings round to red. The rails move under it, a hand's width.]"), 4.0f); }));
        Add(Say({ TEXT("c4_02_silas_0060"), TEXT("c4_02_amos_0140") }));
        Add(Use(LOCTEXT("PutBack", "Leave it the way they had it"), C4Switch + FVector(-40, 0, 90), LOCTEXT("ThrowBack", "Throw it back to white"), 1.2f, 190.0f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Scrape, C4Switch, 0.8f, 0.8f); }));
        Add(Do([this]() { ShowThing(TEXT("c4_switch"), true); ShowThing(TEXT("c4_switch_red"), false); }));
        Add(Use(LOCTEXT("TrySignal", "Now the signal"), C4Signal + FVector(-20, -20, 100), LOCTEXT("PullWire", "Work the lever"), 1.2f, 190.0f));
        Add(Slide(Thing(TEXT("c4_arm")), FTransform(C4ArmClear, C4Arm), 0.35f));
        Add(Do([this]()
        {
            Sound->PlayAt(ETNWKSynthSound::Knock, C4Arm, 1.3f, 0.45f);
            Sound->PlayAt(ETNWKSynthSound::Bell, C4Arm, 0.6f, 0.4f);
            Person(TEXT("sixmile_guard"))->WalkTo(C4Signal + FVector(-60, 330, 0), 165.0f);
            Person(TEXT("silas"))->WalkTo(C4Shed + FVector(-330, -160, 0), 330.0f);
            Caption(LOCTEXT("ArmDrops", "[The arm drops with a clank they can hear in the next county. The man by the cut turns round.]"), 5.0f);
        }));
        FTNWKOpeningTarget Hide;
        Hide.Location = C4Shed + FVector(-40, -290, 90);
        Hide.Verb = LOCTEXT("GetBehind", "Get down behind the shed");
        FTNWKOpeningTarget Meet;
        Meet.On = Person(TEXT("sixmile_guard"));
        Meet.Location = FVector(0, 0, 100);
        Meet.Verb = LOCTEXT("MeetHim", "Go and meet him");
        Meet.Range = 260.0f;
        Meet.ArrowAbove = 125.0;
        Add(UseOneOf(LOCTEXT("HeComes", "He is coming to look. Get behind the shed, or go and talk to him"), { Hide, Meet }, [this](int32 Option)
        {
            ATNWKGreyboxPerson* Man = Person(TEXT("sixmile_guard"));
            if (Option == 0)
            {
                Man->WalkTo(C4Signal + FVector(-50, 120, 0), 165.0f);
                Add(TurnTo(C4Signal));
                Add(WaitFor(TEXT("sixmile_guard"), C4Signal + FVector(-50, 120, 0), 165.0f));
                Add(Do([this]() { Caption(LOCTEXT("BlamesWind", "[He looks up at the arm, and at the sky. He decides it was the wind.]"), 5.0f); }));
                Add(Wait(3.0f));
                Add(Do([this]() { Person(TEXT("sixmile_guard"))->WalkTo(C4Rail + FVector(-520, 10300, 0), 150.0f); }));
                Add(Wait(1.5f));
            }
            else
            {
                Man->StandStill();
                Man->LookAt(Player());
                Add(Say({ TEXT("c4_02_sixmile_guard_0010"), TEXT("c4_02_amos_0150"), TEXT("c4_02_sixmile_guard_0020") }));
                Add(Do([this]()
                {
                    Person(TEXT("sixmile_guard"))->WalkTo(C4Rail + FVector(-520, 10300, 0), 150.0f);
                    Person(TEXT("silas"))->WalkTo(C4Rail + FVector(-1500, 6640, 0), 300.0f);
                }));
                Add(GoTo(LOCTEXT("WalkOff", "Walk away. Don't hurry"), C4Rail + FVector(-1360, 6780, 0), 170.0f));
                Add(TurnToPerson(TEXT("silas")));
                Add(Say({ TEXT("c4_02_silas_0070"), TEXT("c4_02_amos_0160") }));
            }
            Add(MountUp(LOCTEXT("HomeLamp", "Take the lamp and the key home to Mercy")));
            Add(Wait(0.8f));
        }));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C4_03 The Last Payroll

void ATNWKOpeningDirector::BuildC4_03(FName Stage)
{
    ATNWKGreyboxPerson* Bea = Person(TEXT("bea"));
    ATNWKGreyboxPerson* Silas = Person(TEXT("silas"));
    ATNWKGreyboxPerson* Rosa = Person(TEXT("rosa"));
    const bool bQuiet = FlagOf(TEXT("c4_02.approach")) != TEXT("armed");
    const FVector Ditch = C4Rail + FVector(-880, 6700, 0);
    const FVector AtPost = C4Rail + FVector(C4FenceX - 44.0, C4GateY - 186.0, 0);
    /** At the open leaf, where the wind would have it. */
    const FVector AtLeaf = C4Hinge + FVector(190, 40, 105);
    const FTransform GateOpen(FRotator::ZeroRotator, C4Hinge);
    const auto Show = [this](FName Id) { ShowThing(Id, true); return Thing(Id); };
    /** The train's own work each frame, and whatever else the stage needs. */
    const auto Drive = [this](const TSharedRef<FC4Train>& Train, TFunction<void(float)> More = nullptr)
    {
        if (ATNWKGreyboxPerson* Driver = ShowPerson(TEXT("driver"), C4Rail, 0.0f))
        {
            Driver->AttachToActor(Thing(TEXT("c4_engine")), FAttachmentTransformRules::KeepRelativeTransform);
            Driver->SetActorRelativeLocation(FVector(-330, -48, 150));
            Driver->SetActorRelativeRotation(FRotator::ZeroRotator);
        }
        Train->Whom = [this]() { return PlayerLocation(); };
        Train->Clear = [this](const FVector& Aside) { if (Player() && !Player()->IsMounted()) { Player()->AddActorWorldOffset(Aside, false, nullptr, ETeleportType::TeleportPhysics); } };
        Escort = [this, Train, More = MoveTemp(More)](float DeltaSeconds)
        {
            const APlayerController* PC = Controller();
            Train->Tick(DeltaSeconds, PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : PlayerLocation(), TNWKPlayerOptions::WorldVolume(FrontEnd->GetSettings()));
            if (More) { More(DeltaSeconds); }
        };
    };
    const auto Storm = [this, Rosa]()
    {
        if (Player()->IsMounted()) { GetOffAtOnce(); }
        StageMercy(true, true);
        SetSky(16, 10, ETNWKAtmosphereWeather::Thunderstorm, 0.75f);
        ShowThing(TEXT("c4_cross"), true);
        Thing(TEXT("c4_arm"))->SetActorRotation(C4ArmClear);
        Wagon->SetActorLocationAndRotation(C4Waiting, FRotator(0, -6, 0));
        PlaceHorse(C4Waiting + FVector(260, 620, 0), 20.0f);
        ShowPerson(TEXT("rosa"), C4Waiting + FVector(-210, 150, 0), 150.0f)->LookAt(Player());
    };
    const auto Watch = [this]()
    {
        ShowPerson(TEXT("sixmile_guard"), C4Rail + FVector(800, 3560, 0), 100.0f);
        ShowPerson(TEXT("c4_guard_4"), C4Rail + FVector(585, 3130, 0), 80.0f);
        ShowPerson(TEXT("c4_guard_6"), C4Rail + FVector(900, 2600, 0), 95.0f);
    };
    /** Her strong door slid back, and the safe inside it stood open. */
    const auto OpenPayCar = [this]()
    {
        ShowThing(TEXT("c4_pay_car"), false);
        ShowThing(TEXT("c4_pay_open"), true);
        PlaceThing(TEXT("c4_safe"), C4Rail + FVector(C4SideX + 62.0, C4PayY, 130), 90.0f);
        Thing(TEXT("c4_safe"))->SetActorEnableCollision(false);
    };
    /** Everyone where the gate stands open and the train is in the siding. */
    const auto Opened = [this, Storm, Show, GateOpen]()
    {
        Storm();
        ShowThing(TEXT("c4_switch"), false);
        ShowThing(TEXT("c4_switch_red"), true);
        Thing(TEXT("c4_gate"))->SetActorTransform(GateOpen);
        ShowPerson(TEXT("bea"), C4Rail + FVector(885, 4110, 0), 175.0f)->LookAt(Player());
        ShowPerson(TEXT("silas"), C4Rail + FVector(860, 4395, 0), 180.0f)->LookAt(Player());
    };

    if (Stage == TEXT("reroute"))
    {
        Storm();
        Watch();
        PlacePlayer(Ditch, 42.0f);
        ShowPerson(TEXT("bea"), Ditch + FVector(140, 110, 0), -140.0f)->LookAt(Player());
        ShowPerson(TEXT("silas"), Ditch + FVector(20, 215, 0), -90.0f)->LookAt(Bea);
        const TSharedRef<FC4Train> Train = C4TakeTrain(Show, Sound, 20500.0, bQuiet);
        Train->Cruise = 1250.0;
        Drive(Train);
        const auto Throw = [this](const FText& Objective)
        {
            Add(Use(Objective, C4Switch + FVector(-40, 0, 90), LOCTEXT("ThrowRed", "Throw it over to red"), 1.4f, 190.0f));
            Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Scrape, C4Switch, 0.9f, 0.8f); Sound->PlayAt(ETNWKSynthSound::Knock, C4Switch, 0.9f, 0.6f); }));
            Add(Do([this]() { ShowThing(TEXT("c4_switch"), false); ShowThing(TEXT("c4_switch_red"), true); }));
        };
        Add(Do([this]() { Caption(LOCTEXT("TheFourteenth", "[Sixmile, the fourteenth. The storm has been walking down the valley since noon.]"), 5.0f); }));
        Add(Say({ TEXT("c4_03_bea_0010"), TEXT("c4_03_silas_0010"), TEXT("c4_03_bea_0020"), TEXT("c4_03_silas_0020"), TEXT("c4_03_bea_0030") }));
        if (bQuiet)
        {
            Throw(LOCTEXT("SwitchFirst", "Turn the switch, so the train runs into the siding"));
            Add(Use(LOCTEXT("HangLamp", "Hang the red lamp where the driver will see it"), C4Switch + FVector(-30, 0, 130), LOCTEXT("HangIt", "Hang the lamp"), 0.6f, 190.0f));
            Add(Do([this]() { PlaceThing(TEXT("c4_red_lamp"), C4Switch + FVector(0, 26, 150)); }));
            Add(Say({ TEXT("c4_03_amos_0010") }));
            Add(Do([this, Train]() { Train->StopAt = C4AtGate; Train->Blow(); Caption(LOCTEXT("InRails", "[It is in the rails before it is in the air.]"), 4.0f); }));
            Add(GoTo(LOCTEXT("Down", "Get back down in the ditch"), Ditch, 170.0f));
            Add(TurnTo(C4Rail + FVector(C4MainX, 9300, 0)));
            Add(Until(LOCTEXT("LetItCome", "Let it come"), [Train](float) { return Train->At < 9500.0; }));
            Add(Do([this, Train]() { Train->Blow(); Caption(LOCTEXT("TakesPoints", "[She takes the points, and leans, and rolls down into the siding.]"), 5.0f); }));
            Add(Until(FText(), [Train](float) { return Train->At < 4400.0; }));
        }
        else
        {
            Add(Use(LOCTEXT("SignalFirst", "Set the signal against the train"), C4Signal + FVector(-20, -20, 100), LOCTEXT("SetStop", "Haul the arm up to stop"), 1.4f, 190.0f));
            Add(Slide(Thing(TEXT("c4_arm")), FTransform(C4ArmStop, C4Arm), 0.6f));
            Add(Do([this, Train]() { Train->StopAt = C4AtSignal; Train->Blow(); Caption(LOCTEXT("InRails", "[It is in the rails before it is in the air.]"), 4.0f); }));
            Add(GoTo(LOCTEXT("Down", "Get back down in the ditch"), Ditch, 170.0f));
            Add(TurnTo(C4Rail + FVector(C4MainX, 9300, 0)));
            Add(Until(LOCTEXT("LetItCome", "Let it come"), [Train](float) { return Train->At < 12500.0; }));
            Add(Do([this]()
            {
                ShowPerson(TEXT("c4_guard_2"), C4Rail + FVector(-90, 9300, 0), -120.0f);
                ShowPerson(TEXT("c4_guard_3"), C4Rail + FVector(-60, 9550, 0), -120.0f);
                Caption(LOCTEXT("Brakes", "[Iron on iron, all the way down the grade.]"), 4.0f);
            }));
            Add(Until(FText(), [Train](float) { return Train->Stands(); }));
            FTNWKGunman First;
            First.Who = TEXT("c4_guard_2");
            First.At = C4Rail + FVector(-590, 8420, 0);
            First.Nerve = 0.35f;
            First.Class = TEXT("security");
            FTNWKGunman Second;
            Second.Who = TEXT("c4_guard_3");
            Second.At = C4Rail + FVector(-520, 8900, 0);
            Second.After = 2.0f;
            Second.Nerve = 0.25f;
            Second.Class = TEXT("security");
            FTNWKGunfightRules Rules;
            Rules.Friends = { TEXT("silas") };
            Add(Fight->Gunfight(LOCTEXT("TwoDown", "Two hired men are down off the engine. Make them put their guns away"), { First, Second }, Rules));
            Throw(LOCTEXT("NowSwitch", "Turn the switch, so the train can go into the siding"));
            Add(Use(LOCTEXT("ToDriver", "Tell the driver where to take her"), C4Rail + FVector(-440, C4AtSignal + 370.0, 140), LOCTEXT("CallUp", "Call up to the cab"), 0.0f, 260.0f));
            Add(Say({ TEXT("c4_03_amos_0020") }));
            Add(Do([this, Train]() { Train->bSiding = true; Train->Cruise = 700.0; Train->StopAt = C4AtGate; Train->Blow(); }));
        }
        Add(Do([this, Bea, Silas]()
        {
            Bea->WalkTo(C4Rail + FVector(655, 5380, 0), 330.0f);
            Silas->WalkTo(C4Rail + FVector(790, 5290, 0), 380.0f);
        }));
        Add(Until(LOCTEXT("SheStops", "Go round behind her to the service gate"), [this, Train](float)
        {
            SetGoal(C4Rail + FVector(600, 5900, 0), 120.0f);
            ShowMarker(0, C4Rail + FVector(600, 5900, 190));
            if (!Train->Stands()) { return false; }
            HideMarkers();
            return true;
        }));
    }
    else if (Stage == TEXT("gate"))
    {
        if (CoverApi->IsCovered())
        {
            Storm();
            Watch();
            ShowThing(TEXT("c4_switch"), false);
        ShowThing(TEXT("c4_switch_red"), true);
            ShowPerson(TEXT("bea"), C4Rail + FVector(655, 5380, 0), -80.0f);
            ShowPerson(TEXT("silas"), C4Rail + FVector(790, 5290, 0), -80.0f);
            PlacePlayer(C4Rail + FVector(600, 5900, 0), -82.0f);
        }
        Drive(C4TakeTrain(Show, Sound, C4AtGate, true));
        Add(GoTo(LOCTEXT("ToGate", "Get to the service gate. Stay behind the stacked ties"), C4StackB + FVector(-30, 210, 0), 130.0f));
        Add(Do([this]() { bHoldSaves = true; Person(TEXT("sixmile_guard"))->LookAt(Player()); }));
        Add(TurnTo(C4StackC));
        Add(Say({ TEXT("c4_03_sixmile_guard_0010") }));
        const auto Man = [](const TCHAR* Who, const FVector& At, TArray<FVector> Behind, float After, float Nerve)
        {
            FTNWKGunman Out;
            Out.Who = Who;
            Out.At = C4Rail + At;
            Out.Cover = MoveTemp(Behind);
            Out.After = After;
            Out.Nerve = Nerve;
            Out.Class = TEXT("security");
            return Out;
        };
        FTNWKGunfightRules Rules;
        Rules.Enough = 2;
        Rules.Friends = { TEXT("silas") };
        Add(Fight->Gunfight(LOCTEXT("ClearGate", "Get the hired men away from the gate. A warning may do it"),
            { Man(TEXT("sixmile_guard"), FVector(800, 3560, 0), { C4StackC + FVector(60, -110, 0) }, 0.0f, 0.4f),
              Man(TEXT("c4_guard_4"), FVector(585, 3130, 0), { C4StackC + FVector(-70, -110, 0) }, 1.0f, 0.5f),
              Man(TEXT("c4_guard_6"), FVector(900, 2600, 0), { C4StackD + FVector(0, -80, 0) }, 2.5f, 0.3f) }, Rules));
        Add(Do([this, Bea]()
        {
            bHoldSaves = false;
            Bea->WalkTo(C4Rail + FVector(800, 4560, 0), 300.0f);
            for (const TCHAR* Gone : { TEXT("sixmile_guard"), TEXT("c4_guard_4"), TEXT("c4_guard_6") }) { if (!Person(Gone)->IsHidden() && Fight->GetPosture(Gone) == ETNWKPosture::Standing) { Person(Gone)->WalkTo(C4Rail + FVector(700, 200, 0), 330.0f); } }
        }));
        Add(WaitFor(TEXT("silas"), C4Rail + FVector(C4FenceX - 80.0, C4GateY + 190.0, 0), 380.0f, 6.0f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Knock, C4Gate + FVector(0, 0, 100), 1.0f, 1.7f); }));
        Add(Say({ TEXT("c4_03_silas_0030") }));
        Add(Use(LOCTEXT("OpenGate", "Open the service gate"), C4Gate + FVector(-20, 90, 105), LOCTEXT("SwingGate", "Put your shoulder to it"), 1.4f, 190.0f));
        Add(Do([this, Silas]() { Sound->PlayAt(ETNWKSynthSound::Scrape, C4Gate, 1.0f, 0.6f); Silas->WalkTo(C4Rail + FVector(860, 4395, 0), 200.0f); }));
        Add(Slide(Thing(TEXT("c4_gate")), GateOpen, 1.1f));
    }
    else if (Stage == TEXT("workers"))
    {
        if (CoverApi->IsCovered()) { Opened(); PlacePlayer(C4Rail + FVector(760, 4300, 0), 180.0f); }
        /** Whoever is on the way out, and when each sets off. */
        struct FLeaver { const TCHAR* Who; float Wait; FVector To; };
        const TSharedRef<TArray<FLeaver>> Leaving = MakeShared<TArray<FLeaver>>();
        /** Shots that are still being traded somewhere behind them, until somebody has the sense to stop. */
        const TSharedRef<bool> bFiring = MakeShared<bool>(false);
        Drive(C4TakeTrain(Show, Sound, C4AtGate, true), [this, Leaving, bFiring, NextShot = MakeShared<float>(1.0f)](float DeltaSeconds)
        {
            if (*bFiring && (*NextShot -= DeltaSeconds) <= 0.0f)
            {
                *NextShot = FMath::FRandRange(1.1f, 3.4f);
                Sound->PlayAt(ETNWKSynthSound::Shot, C4Rail + FVector(FMath::FRandRange(-300.0f, 500.0f), FMath::FRandRange(6100.0f, 7300.0f), 130), 1.6f);
            }
            for (int32 Index = Leaving->Num() - 1; Index >= 0; --Index)
            {
                if (((*Leaving)[Index].Wait -= DeltaSeconds) > 0.0f) { continue; }
                Person((*Leaving)[Index].Who)->WalkTo(C4Rail + (*Leaving)[Index].To, 330.0f);
                Leaving->RemoveAt(Index);
            }
        });
        const auto AllOut = [this]()
        {
            for (const TCHAR* Who : { TEXT("c4_hand_2"), TEXT("c4_hand_3"), TEXT("c4_hand_4"), TEXT("c4_hand_5") }) { if (Person(Who)->GetActorLocation().X < C4Rail.X + C4FenceX + 60.0) { return false; } }
            return true;
        };
        Add(Do([Bea]() { Bea->WalkTo(C4Rail + FVector(885, 4110, 0), 220.0f); }));
        Add(Use(LOCTEXT("CrewCar", "Let the crew out of the last car"), C4Rail + FVector(420, C4GateY, 130), LOCTEXT("SlideDoor", "Haul the door back"), 1.0f, 230.0f));
        Add(Do([this]()
        {
            Sound->PlayAt(ETNWKSynthSound::Scrape, C4Rail + FVector(400, C4GateY, 150), 1.0f, 0.7f);
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(C4Crew); ++Index) { ShowPerson(C4Crew[Index], C4Rail + FVector(330, C4GateY + 60.0 - 40.0 * Index, 0), 0.0f)->WalkTo(C4Rail + FVector(Index % 2 ? 520 : 465, C4GateY + 190.0 - 90.0 * Index, 0), 170.0f); }
        }));
        Add(Say({ TEXT("c4_03_amos_0030"), TEXT("c4_03_section_hand_0010") }));
        Add(Do([this, Leaving]()
        {
            Leaving->Append({ { TEXT("c4_hand_2"), 0.0f, FVector(2050, 4700, 0) }, { TEXT("c4_hand_3"), 1.6f, FVector(2150, 4480, 0) }, { TEXT("c4_hand_4"), 4.5f, FVector(2010, 4320, 0) }, { TEXT("c4_hand_5"), 7.5f, FVector(2180, 4800, 0) } });
            for (int32 Index = 0; Index < 4; ++Index)
            {
                const TCHAR* const Late[] = { TEXT("c4_guard_5"), TEXT("c4_guard_7"), TEXT("c4_guard_8"), TEXT("c4_guard_9") };
                ShowPerson(Late[Index], C4Rail + FVector(-420 + 130 * Index, 10500 + 160 * (Index % 2), 0), -90.0f)->WalkTo(C4Rail + FVector(-330 + 260 * Index, 7300 + 200 * (Index % 2), 0), 420.0f);
            }
            bHoldSaves = true;
        }));
        Add(TurnTo(C4Rail + FVector(100, 9000, 0)));
        Add(Do([this]() { Caption(LOCTEXT("SecondCar", "[Men, from behind the cut. There was another car up there all along. Nobody asked.]"), 5.0f); }));
        Add(Say({ TEXT("c4_03_silas_0040"), TEXT("c4_03_amos_0040") }));
        const auto Man = [](const TCHAR* Who, const FVector& At, TArray<FVector> Behind, float After, float Nerve, bool bShotgun)
        {
            FTNWKGunman Out;
            Out.Who = Who;
            Out.At = C4Rail + At;
            Out.Cover = MoveTemp(Behind);
            Out.After = After;
            Out.Nerve = Nerve;
            Out.Class = TEXT("security");
            Out.bShotgun = bShotgun;
            return Out;
        };
        FTNWKGunfightRules Rules;
        Rules.Friends = { TEXT("silas") };
        Rules.Over = AllOut;
        Add(Fight->Gunfight(LOCTEXT("KeepBack", "Keep them back while the crew gets out through the gate"),
            { Man(TEXT("c4_guard_5"), FVector(-60, 6500, 0), { C4StackF + FVector(0, 130, 0) }, 0.0f, 0.6f, false),
              Man(TEXT("c4_guard_7"), FVector(520, 6900, 0), { C4StackE + FVector(-60, 110, 0) }, 1.0f, 0.6f, false),
              Man(TEXT("c4_guard_8"), FVector(680, 7000, 0), { C4StackE + FVector(70, 110, 0) }, 3.0f, 0.5f, false),
              Man(TEXT("c4_guard_9"), FVector(-250, 7000, 0), { C4StackF + FVector(-90, 130, 0) }, 5.0f, 0.5f, true) }, Rules));
        Add(Until(LOCTEXT("CrewOut", "See the crew through the gate"), [AllOut, Waited = MakeShared<float>(0.0f)](float DeltaSeconds) { return AllOut() || (*Waited += DeltaSeconds) > 14.0f; }));
        Add(Do([this, Bea, Silas, OpenPayCar, bFiring]()
        {
            *bFiring = true;
            for (const TPair<const TCHAR*, FVector>& Each : { TPair<const TCHAR*, FVector>(TEXT("c4_guard_5"), C4StackF + FVector(0, 130, 0)), TPair<const TCHAR*, FVector>(TEXT("c4_guard_7"), C4StackE + FVector(-60, 110, 0)), TPair<const TCHAR*, FVector>(TEXT("c4_guard_8"), C4StackE + FVector(70, 110, 0)) }) { if (Fight->GetPosture(Each.Key) == ETNWKPosture::Standing && !Person(Each.Key)->IsHidden()) { Person(Each.Key)->WalkTo(Each.Value, 300.0f); } }
            ShowPerson(TEXT("c4_guard_10"), C4Rail + FVector(-60, 8900, 0), -90.0f)->WalkTo(C4Rail + FVector(20, 6650, 0), 300.0f);
            Person(TEXT("camp_cook"))->Sit(C4Rail + FVector(485, C4GateY + 130.0, 0), 20.0f, 16.0f);
            Person(TEXT("section_hand"))->WalkTo(C4Rail + FVector(470, C4GateY - 60.0, 0), 150.0f);
            Bea->WalkTo(C4Rail + FVector(900, 4110, 0), 200.0f);
            Silas->WalkTo(C4Rail + FVector(500, C4PayY - 25.0, 0), 380.0f); // The pay car.
            OpenPayCar();
        }));
        const FVector Down = C4Rail + FVector(485, C4GateY + 130.0, 60);
        Add(GoTo(LOCTEXT("CookDown", "The camp's cook is down by the car. Go to her"), Down, 150.0f));
        Add(TurnToPerson(TEXT("camp_cook")));
        Add(Say({ TEXT("c4_03_camp_cook_0010"), TEXT("c4_03_amos_0050") }));
        Add(Use(FText(), Down, LOCTEXT("LiftCook", "Lift her"), 0.8f, 190.0f));
        Add(LiftPerson(TEXT("camp_cook")));
        Add(Do([this, Bea]() { Bea->LookAt(Player()); Talk({ TEXT("c4_03_bea_0040") }); }));
        Add(GoTo(LOCTEXT("CarryCook", "Carry her out through the gate"), C4Rail + FVector(1330, 4330, 0), 110.0f));
        Add(SetPersonDown(TEXT("camp_cook"), C4Rail + FVector(1420, 4400, 0), 150.0f));
        Add(Do([this, Bea]()
        {
            Bea->WalkTo(C4Rail + FVector(560, C4GateY - 40.0, 0), 260.0f);
            Caption(LOCTEXT("OneMore", "[One more. The old hand has seen everybody else out first, and Bea has gone in for him.]"), 5.0f);
        }));
        Add(Use(LOCTEXT("HoldForBea", "The wind has the gate. Hold it for Bea"), AtLeaf, LOCTEXT("HoldGate", "Hold the gate open"), 0.8f, 150.0f));
        Add(TurnTo(C4Rail + FVector(520, C4GateY - 60.0, 0)));
        Add(Do([this, Bea, AtPost]()
        {
            Bea->WalkTo(AtPost + FVector(-20, 26, 0), 225.0f);
            Person(TEXT("section_hand"))->WalkTo(C4Rail + FVector(840, C4GateY - 40.0, 0), 215.0f);
        }));
        Add(Until(FText(), [Bea, AtPost, Waited = MakeShared<float>(0.0f)](float DeltaSeconds) { return FVector::Dist2D(Bea->GetActorLocation(), AtPost) < 60.0 || (*Waited += DeltaSeconds) > 6.0f; }));
        // One shot, and she sits down against the post. Nothing slows, and nobody says a word more than she does.
        Add(Do([this, bFiring]() { *bFiring = false; Sound->PlayFlat(ETNWKSynthSound::Shot, 0.8f); }));
        Add(Until(FText(), [this, Bea, AtPost, Done = MakeShared<float>(0.0f)](float DeltaSeconds)
        {
            *Done = FMath::Min(1.0f, *Done + DeltaSeconds / 0.6f);
            Bea->Sit(AtPost, 172.0f, FMath::Lerp(78.0f, 15.0f, *Done * *Done));
            return *Done >= 1.0f;
        }));
        Add(Say({ TEXT("c4_03_bea_0050") }));
        Add(Do([this, Bea, AtPost]()
        {
            PlaceThing(TEXT("c4_lap"), AtPost + FVector(-70, 10, -50));
            Bea->LookAt(Thing(TEXT("c4_lap")));
            Person(TEXT("section_hand"))->WalkTo(C4Rail + FVector(2000, 4560, 0), 330.0f);
        }));
        Add(Use(LOCTEXT("KeepItOpen", "Keep it open"), AtLeaf, LOCTEXT("HoldOn", "Hold the gate"), 2.4f, 220.0f));
        Add(Say({ TEXT("c4_03_sixmile_guard_0020") }));
    }
    else if (Stage == TEXT("cash"))
    {
        if (CoverApi->IsCovered())
        {
            Opened();
            PlacePlayer(C4Rail + FVector(1040, 4380, 0), 190.0f);
            Bea->Sit(AtPost, 172.0f, 15.0f);
            Silas->Place(C4Rail + FVector(500, C4PayY - 25.0, 0), 0.0f);
            OpenPayCar();
            PlaceThing(TEXT("c4_lap"), AtPost + FVector(-70, 10, -50));
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(C4Crew); ++Index) { ShowPerson(C4Crew[Index], C4Rail + FVector(1980 + 60 * (Index % 3), 4250 + 110 * Index, 0), 180.0f); }
        }
        Drive(C4TakeTrain(Show, Sound, C4AtGate, true), [this, Bea](float)
        {
            // Whoever speaks, she doesn't look up.
            if (Bea->IsHidden()) { return; }
            Thing(TEXT("c4_lap"))->SetActorLocation(Bea->GetActorLocation() + Bea->GetActorForwardVector() * 70.0 + FVector(0, 0, 15));
            Bea->LookAt(Thing(TEXT("c4_lap")));
        });
        const FVector Beside = C4Rail + FVector(610, C4PayY + 130.0, 0);
        Add(Do([this]() { Caption(LOCTEXT("TheyStop", "[The hired men have stopped shooting. It won't last.]"), 4.5f); }));
        Add(GoTo(LOCTEXT("PayCar", "The safe is open, and Silas is at it. Go to the pay car"), Beside, 130.0f));
        Add(TurnToPerson(TEXT("silas")));
        Add(Do([this]() { Caption(LOCTEXT("EveryName", "[Row on row of envelopes. Every one has a name on it.]"), 4.0f); }));
        Add(Say({ TEXT("c4_03_silas_0050"), TEXT("c4_03_amos_0060") }));
        Add(UseOn(LOCTEXT("LeaveMoney", "Leave the money"), Silas, FVector(0, 0, 100), LOCTEXT("TakeSack", "Take the sack out of his hands"), 230.0f, 125.0));
        Add(Do([this, Silas, Rosa]()
        {
            PlaceThing(TEXT("c4_sack"), Silas->GetActorLocation() + FVector(75, 40, 0), 30.0f);
            Sound->PlayAt(ETNWKSynthSound::StepDirt, Silas->GetActorLocation(), 0.9f, 0.6f);
            Silas->WalkTo(C4Waiting + FVector(-140, 280, 0), 400.0f);
        }));
        Add(Use(LOCTEXT("ToBea", "Go back for Bea"), AtPost + FVector(-20, 20, 60), LOCTEXT("LiftBea", "Lift her"), 1.0f, 190.0f));
        Add(LiftPerson(TEXT("bea")));
        Add(Do([this]() { Caption(LOCTEXT("HerHat", "[Her hat comes off at the gate. Silas goes back for it.]"), 4.5f); }));
        Add(GoTo(LOCTEXT("CarryBea", "Carry her to Rosa's wagon"), C4Waiting + FVector(-330, 60, 0), 120.0f));
        Add(Say({ TEXT("c4_03_rosa_0010") }));
        Add(UseOn(FText(), Wagon, FVector(-120, 0, 90), LOCTEXT("LayBea", "Lay her in the wagon"), 280.0f, 85.0));
        Add(Do([this, Bea]()
        {
            bCarrying = false;
            const FVector Bed = Wagon->GetActorTransform().TransformPosition(FVector(-20, 0, 0));
            Bea->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
            Bea->SetActorRotation(FRotator::ZeroRotator);
            Bea->Sit(FVector(Bed.X, Bed.Y, 82.0), Wagon->GetActorRotation().Yaw + 180.0f, 12.0f);
        }));
        Add(Wait(1.6f));
        Add(TurnToPerson(TEXT("rosa")));
        Add(Say({ TEXT("c4_03_rosa_0020") }));
        Add(Wait(1.2f));
        Add(UseOn(LOCTEXT("CoverHer", "Cover her"), Wagon, FVector(-120, 0, 90), LOCTEXT("Blanket", "Draw the blanket up"), 300.0f, 85.0));
        Add(Do([this, Bea]()
        {
            Bea->SetActorHiddenInGame(true);
            ShowThing(TEXT("c4_bier"), true);
            Thing(TEXT("c4_bier"))->SetActorEnableCollision(false);
            Thing(TEXT("c4_bier"))->AttachToActor(Wagon, FAttachmentTransformRules::KeepWorldTransform);
            Thing(TEXT("c4_bier"))->SetActorRelativeLocation(FVector(-28, 0, 84));
            Thing(TEXT("c4_bier"))->SetActorRelativeRotation(FRotator::ZeroRotator);
            Caption(LOCTEXT("SafeOpen", "[Behind them the pay car stands with its safe open. The rain is getting in.]"), 5.0f);
        }));
        Add(Wait(5.0f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C4_04 What Came Back

void ATNWKOpeningDirector::BuildC4_04(FName Stage)
{
    ATNWKGreyboxPerson* Silas = Person(TEXT("silas"));
    ATNWKGreyboxPerson* Hand = Person(TEXT("section_hand"));
    ATNWKGreyboxSet* Bier = Thing(TEXT("c4_bier"));
    const auto Rain = [this](int32 Hour, int32 Minute) { StageMercy(true, true); SetSky(Hour, Minute, ETNWKAtmosphereWeather::Rain, 1.0f); };
    const auto Laid = [this, Bier]() { PlaceThing(TEXT("c4_bier"), C4BierAt, 90.0f); Bier->SetActorEnableCollision(false); };
    const auto Hurt = [this, Hand]()
    {
        ShowPerson(TEXT("section_hand"), FVector::ZeroVector, 0.0f)->Sit(FVector(-338, 1060, 0), 5.0f, 47.0f);
        const FString How = FlagOf(TEXT("c4_03.injuries"));
        if (How != TEXT("few")) { ShowPerson(TEXT("c4_hand_2"), FVector::ZeroVector, 0.0f)->Sit(FVector(-338, 1300, 0), -5.0f, 47.0f); }
        if (How == TEXT("many")) { ShowPerson(TEXT("c4_hand_3"), FVector::ZeroVector, 0.0f)->Sit(FVector(150, 1440, 0), -90.0f, 47.0f); }
    };

    if (Stage == TEXT("return"))
    {
        Rain(18, 40);
        Hurt();
        Wagon->SetActorLocationAndRotation(FVector(-560, 430, 0), FRotator(0, -140, 0));
        ShowThing(TEXT("c4_bier"), true);
        Bier->SetActorEnableCollision(false);
        Bier->AttachToActor(Wagon, FAttachmentTransformRules::KeepWorldTransform);
        Bier->SetActorRelativeLocation(FVector(-60, 0, 84));
        Bier->SetActorRelativeRotation(FRotator::ZeroRotator);
        PlacePlayer(FVector(-350, 420, 0), 118.0f);
        ShowPerson(TEXT("nell"), FVector(95, 790, 0), -120.0f)->LookAt(Player());
        ShowPerson(TEXT("silas"), FVector(-520, 660, 0), -70.0f)->LookAt(Player());
        ShowPerson(TEXT("rosa"), FVector(120, 1130, 0), 180.0f);
        ShowPerson(TEXT("tom"), C4TomAt, 0.0f);
        Add(Do([this]() { Caption(LOCTEXT("HomeRain", "[Mercy, in the rain. Eleven miles, and nobody spoke.]"), 5.0f); }));
        Add(Wait(1.0f));
        Add(Say({ TEXT("c4_04_nell_0010") }));
        Add(UseOn(LOCTEXT("CarryIn", "Carry Bea into the reading room"), Wagon, FVector(-150, 0, 95), LOCTEXT("TakeEnd", "Take your end"), 280.0f, 85.0));
        Add(TakeUp(Bier, FVector(118, 0, -8)));
        Add(Do([this, Silas]()
        {
            Silas->LookAt(nullptr);
            Escort = [this, Silas](float)
            {
                const FVector Ahead = Player()->GetActorForwardVector().GetSafeNormal2D();
                Silas->SetActorLocationAndRotation((PlayerLocation() + Ahead * 238.0) * FVector(1, 1, 0), FRotator(0, Ahead.Rotation().Yaw + 180.0, 0));
                Silas->GetFigure()->SetPose(ETNWKGreyPose::Carry);
            };
            Talk({ TEXT("c4_04_silas_0010") });
        }));
        Add(Use(FText(), FVector(160, 1300, 60), LOCTEXT("LayDown", "Lay her down"), 0.0f, 175.0f));
        Add(Do([this, Silas]()
        {
            Escort = nullptr;
            Silas->Place(FVector(190, 1215, 0), 120.0f);
        }));
        Add(PutDown(Bier, nullptr, C4BierAt, 90.0f));
        Add(Do([this, Silas]()
        {
            Person(TEXT("nell"))->Place(FVector(0, 960, 0), 100.0f);
            Person(TEXT("nell"))->WalkTo(FVector(-110, 1050, 0), 150.0f);
            Caption(LOCTEXT("OwnBed", "[It is where Amos sleeps. Nobody says so.]"), 4.0f);
        }));
        Add(Wait(3.5f));
        Add(TurnToPerson(TEXT("nell")));
        Add(Say({ TEXT("c4_04_nell_0020") }));
        Add(Do([Silas]() { Silas->WalkTo(FVector(-60, 620, 0), 170.0f); }));
        Add(Use(LOCTEXT("GetWater", "Take the hurt man some water"), FVector(345, 1015, 40), LOCTEXT("FillCup", "Fill a cup from the pail"), 0.8f, 190.0f));
        Add(Do([this]() { bCarrying = true; Sound->PlayAt(ETNWKSynthSound::Pour, FVector(345, 1015, 60), 0.4f); }));
        Add(Use(FText(), FVector(-300, 1060, 95), LOCTEXT("HoldCup", "Hold it for him to drink"), 1.4f, 190.0f));
        Add(Do([this, Hand]() { bCarrying = false; Hand->LookAt(Player()); }));
        Add(Say({ TEXT("c4_04_section_hand_0010"), TEXT("c4_04_amos_0010"), TEXT("c4_04_section_hand_0020") }));
        Add(Wait(1.2f));
        Add(Do([this]() { Person(TEXT("rosa"))->WalkTo(FVector(170, 1130, 0), 120.0f); Caption(LOCTEXT("StoveCold", "[It is past six. The stove is cold, and the pot is where he left it this morning.]"), 4.5f); }));
        Add(TurnToPerson(TEXT("tom")));
        Add(Say({ TEXT("c4_04_tom_0010"), TEXT("c4_04_rosa_0010"), TEXT("c4_04_tom_0020") }));
        Add(Wait(1.5f));
    }
    else if (Stage == TEXT("wash"))
    {
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("TroughTitle", "The Trough");
        Card.Line = LOCTEXT("TroughLine", "What they borrowed for the day has to go back clean");
        const auto Yard = [this, Rain, Silas]()
        {
            Rain(18, 55);
            ShowThing(TEXT("c4_wash"), true);
            for (int32 Index = 1; Index <= 3; ++Index)
            {
                const TCHAR* const Tack[] = { TEXT("c4_tack_1"), TEXT("c4_tack_2"), TEXT("c4_tack_3") };
                PlaceThing(Tack[Index - 1], C4Tack + (Index == 1 ? FVector::ZeroVector : Index == 2 ? FVector(20, 95, 0) : FVector(-15, 190, 0)));
            }
            ShowPerson(TEXT("silas"), C4Trough + FVector(-90, 100, 0), -90.0f);
            PlacePlayer(C4Tack + FVector(120, 210, 0), -150.0f);
        };
        if (CoverApi->IsCovered()) { Yard(); }
        else { Add(Cover(Card, Yard)); }
        struct FPiece { const TCHAR* Id; FVector At; FText Take; FText Washed; TArray<FName> Lines; double Along; double High; };
        const FPiece Pieces[] = {
            { TEXT("c4_tack_1"), C4Tack, LOCTEXT("TakeBlanket", "Take the saddle blanket"), LOCTEXT("WashA", "[The water goes brown, and then a thinner brown.]"), { TEXT("c4_04_silas_0020"), TEXT("c4_04_amos_0020") }, -110, 154 },
            { TEXT("c4_tack_2"), C4Tack + FVector(20, 95, 0), LOCTEXT("TakeCollar", "Take the harness collar"), LOCTEXT("WashB", "[It gets into the stitching.]"), { TEXT("c4_04_silas_0030"), TEXT("c4_04_amos_0030") }, 10, 148 },
            { TEXT("c4_tack_3"), C4Tack + FVector(-15, 190, 0), LOCTEXT("TakeCanvas", "Take the wagon canvas"), LOCTEXT("WashC", "[The rain does some of it for them.]"), { TEXT("c4_04_silas_0040"), TEXT("c4_04_amos_0040") }, 125, 156 } };
        const FText Work = LOCTEXT("WashTack", "Wash the borrowed tack, and hang it up");
        for (const FPiece& Each : Pieces)
        {
            Add(Use(Work, Each.At + FVector(0, 0, 25), Each.Take, 0.0f, 170.0f));
            Add(TakeUp(Thing(Each.Id), FVector(44, 0, -10)));
            Add(Use(FText(), C4Trough + FVector(60, 40, 60), LOCTEXT("WashIt", "Wash it"), 2.2f, 170.0f));
            Add(Do([this, Say_ = Each.Washed]() { Sound->PlayAt(ETNWKSynthSound::Pour, C4Trough, 0.7f, 0.8f); Caption(Say_, 4.0f); }));
            Add(TurnToPerson(TEXT("silas")));
            Add(Say(Each.Lines));
            Add(Use(FText(), C4Line + FVector(Each.Along, 0, 140), LOCTEXT("HangIt2", "Hang it on the line"), 0.0f, 190.0f));
            Add(Do([this, Id = FName(Each.Id), At = C4Line + FVector(Each.Along, 0, Each.High)]()
            {
                bCarrying = false;
                Thing(Id)->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
                Thing(Id)->SetActorLocationAndRotation(At, FRotator(0, 0, 90));
            }));
        }
        Add(Wait(1.5f));
    }
    else if (Stage == TEXT("inventory"))
    {
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("ListTitle", "The Table");
        Card.Line = LOCTEXT("ListLine", "What came off the wagon");
        const FVector HatAt(-215, 1265, C4TableTop + 8.0);
        const auto Room = [this, Rain, Hurt, Laid, HatAt]()
        {
            Rain(19, 20);
            Hurt();
            Laid();
            for (const TCHAR* Each : { TEXT("c4_tally"), TEXT("c4_glasses"), TEXT("c4_envelope"), TEXT("c4_hat"), TEXT("c4_cup") }) { ShowThing(Each, true); }
            Thing(TEXT("c4_hat"))->SetActorLocationAndRotation(HatAt, FRotator(-78, 0, 0));
            ShowPerson(TEXT("nell"), FVector(-215, 1350, 0), -90.0f)->LookAt(Player());
            ShowPerson(TEXT("rosa"), FVector(-120, 1325, 0), -130.0f)->LookAt(Player());
            ShowPerson(TEXT("tom"), C4TomAt, 0.0f);
            PlacePlayer(FVector(-60, 1085, 0), 140.0f);
        };
        if (CoverApi->IsCovered()) { Room(); }
        else { Add(Cover(Card, Room)); }
        Add(Say({ TEXT("c4_04_nell_0030") }));

        // Her things, in whatever order he can stand to.
        const TSharedRef<TArray<int32>> Left = MakeShared<TArray<int32>>(TArray<int32>{ 0, 1, 2, 3 });
        const auto Next = [this, Left, HatAt](const auto& Self) -> void
        {
            const FText Verbs[] = { LOCTEXT("OpenTally", "Her tally book"), LOCTEXT("FoldGlasses", "Her glasses"), LOCTEXT("SpoonCup", "Her spoon and cup"), LOCTEXT("TurnEnvelope", "A pay envelope") };
            const FVector Places[] = { FVector(-200, 1240, 90), FVector(-190, 1140, 90), C4CupAt + FVector(0, 0, 15), FVector(-230, 1190, 90) };
            TArray<FTNWKOpeningTarget> Targets;
            for (const int32 Which : *Left)
            {
                FTNWKOpeningTarget& Target = Targets.AddDefaulted_GetRef();
                Target.Location = Places[Which];
                Target.Verb = Verbs[Which];
                Target.HoldSeconds = 0.6f;
                Target.Range = 190.0f;
                Target.ArrowAbove = 34.0;
            }
            Add(UseOneOf(LOCTEXT("GoThrough", "Go through what she had with her"), Targets, [this, Left, HatAt, Self](int32 Option)
            {
                const int32 Which = (*Left)[Option];
                Left->RemoveAt(Option);
                Sound->PlayFlat(ETNWKSynthSound::Paper, 0.35f);
                if (Which == 0)
                {
                    Add(Do([this]() { Caption(LOCTEXT("TallyIs", "[Every nail in Mercy, and who paid for it. The last page is today's. It says: everybody home.]"), 6.0f); }));
                    Add(Wait(4.5f));
                    Add(Say({ TEXT("c4_04_rosa_0030") }));
                    Add(Do([this]() { ShowThing(TEXT("c4_tally"), false); }));
                }
                else if (Which == 1)
                {
                    Add(Do([this]() { Caption(LOCTEXT("GlassesAre", "[Her reading glasses, on their cord. She never found them without somebody's help.]"), 5.0f); }));
                    Add(Wait(4.0f));
                }
                else if (Which == 2)
                {
                    Add(Do([this]() { Caption(LOCTEXT("CupIs", "[Her cup, and the spoon she called them with. Amos sets it at her place.]"), 5.0f); }));
                    Add(Wait(4.0f));
                }
                else { Add(Say({ TEXT("c4_04_rosa_0020"), TEXT("c4_04_nell_0040"), TEXT("c4_04_amos_0050"), TEXT("c4_04_nell_0050") })); }
                if (!Left->IsEmpty()) { Self(Self); return; }
                Add(Use(LOCTEXT("HatLast", "That leaves her hat"), HatAt, LOCTEXT("TakeHat", "Take her hat"), 0.0f, 190.0f));
                Add(TakeUp(Thing(TEXT("c4_hat")), FVector(40, 0, 6)));
                Add(Use(FText(), C4HatPeg + FVector(20, 0, 0), LOCTEXT("HangHat", "Hang it on her peg"), 0.0f, 200.0f));
                Add(Do([this]()
                {
                    bCarrying = false;
                    Thing(TEXT("c4_hat"))->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
                    Thing(TEXT("c4_hat"))->SetActorLocationAndRotation(C4HatPeg, FRotator::ZeroRotator);
                }));
                Add(Wait(2.0f));
            }));
        };
        Next(Next);
    }
    else if (Stage == TEXT("meeting"))
    {
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("MeetTitle", "Supper");
        Card.Line = LOCTEXT("MeetLine", "Nobody has cooked any");
        const auto Room = [this, Rain, Hurt, Laid, Silas]()
        {
            Rain(20, 30);
            Hurt();
            Laid();
            ShowThing(TEXT("c4_hat"), true);
            Thing(TEXT("c4_hat"))->SetActorLocationAndRotation(C4HatPeg, FRotator::ZeroRotator);
            ShowThing(TEXT("c4_cup"), true);
            ShowPerson(TEXT("nell"), FVector::ZeroVector, 0.0f)->Sit(FVector(-210, 1315, 0), -90.0f);
            ShowPerson(TEXT("rosa"), FVector::ZeroVector, 0.0f)->Sit(FVector(-125, 1255, 0), 180.0f);
            ShowPerson(TEXT("tom"), FVector::ZeroVector, 0.0f)->Sit(FVector(-295, 1125, 0), 0.0f);
            Silas->SetActorHiddenInGame(false);
            Silas->Sit(FVector(-295, 1255, 0), 0.0f);
            PlacePlayer(FVector(70, 1130, 0), 165.0f);
        };
        if (CoverApi->IsCovered()) { Room(); }
        else { Add(Cover(Card, Room)); }
        Add(Use(LOCTEXT("SetBowls", "Set the table. Somebody has to"), FVector(-130, 1130, 90), LOCTEXT("PutBowls", "Put the bowls out"), 1.4f, 190.0f));
        Add(Do([this]()
        {
            SupperThings->SetActorHiddenInGame(false);
            Sound->PlayAt(ETNWKSynthSound::Knock, FVector(-210, 1190, 80), 0.4f, 1.5f);
            Caption(LOCTEXT("HerPlace", "[He has set a place for her. Nobody moves it.]"), 4.5f);
        }));
        Add(Wait(2.0f));
        Add(Use(LOCTEXT("SitWith", "Sit down with them"), FTNWKOpeningPlaces::AmosSeat + FVector(10, 0, 60), LOCTEXT("SitVerb", "Sit"), 0.0f, 190.0f));
        Add(Do([this]() { SeatPlayer(FTNWKOpeningPlaces::AmosSeat, 180.0f); FaceCamera(); }));
        Add(Wait(3.0f));
        Add(Do([this]() { Caption(LOCTEXT("NobodyStarts", "[The rain on the roof. Nobody starts.]"), 4.5f); }));
        Add(Wait(6.0f));
        Add(Do([this]()
        {
            Person(TEXT("tom"))->Sit(FVector(-290, 1160, 0), 12.0f);
            Person(TEXT("tom"))->GetFigure()->SetSpeaking(true);
            Caption(LOCTEXT("TomTaps", "[Tom picks up her spoon, and taps her cup. Once.]"), 4.5f);
        }));
        Add(Wait(0.8f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Bell, C4CupAt, 0.7f, 1.35f); Person(TEXT("tom"))->GetFigure()->SetSpeaking(false); }));
        Add(Wait(2.6f));
        Add(Say({ TEXT("c4_04_tom_0030"), TEXT("c4_04_nell_0060"), TEXT("c4_04_amos_0060"), TEXT("c4_04_nell_0070") }));
        Add(Wait(1.5f));
        Add(Do([this]()
        {
            StandPlayer(FVector(-55, 1175, 0), -30.0f);
            Person(TEXT("tom"))->Place(FVector(-300, 1040, 0), -20.0f);
            Person(TEXT("tom"))->WalkTo(C4TomAt, 120.0f);
        }));
        Add(Use(LOCTEXT("ForTom", "The list will take a while. Light the stove for Tom"), FTNWKOpeningPlaces::StoveAt + FVector(-20, 0, 85), LOCTEXT("LightStove", "Put a match to the kindling"), 1.4f, 190.0f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Scrape, FTNWKOpeningPlaces::StoveAt, 0.4f, 1.8f); }));
        Add(TurnToPerson(TEXT("tom")));
        Add(Say({ TEXT("c4_04_tom_0040"), TEXT("c4_04_amos_0070") }));
        Add(Do([this]() { Caption(LOCTEXT("ItWas", "[It was. He did.]"), 4.0f); }));
        Add(Wait(4.0f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C4_05 One Copy Goes East

void ATNWKOpeningDirector::BuildC4_05(FName Stage)
{
    const FVector Press = FTNWKOpeningPlaces::Press;
    ATNWKGreyboxPerson* Nell = Person(TEXT("nell"));
    ATNWKGreyboxPerson* Rosa = Person(TEXT("rosa"));
    const auto Night = [this, Press](bool bPrinted)
    {
        if (Player()->IsMounted()) { GetOffAtOnce(); }
        StageMercy(true, true);
        SetSky(22, 40, ETNWKAtmosphereWeather::Overcast, 0.4f);
        ShowThing(TEXT("c4_bill"), true);
        ShowPerson(TEXT("nell"), Press + FVector(118, -10, 0), 200.0f)->LookAt(Player());
        PressWhole->SetActorHiddenInGame(false);
        PressFrame->SetActorHiddenInGame(true);
        ShowThing(TEXT("c4_bundles"), bPrinted);
    };
    /** A page held up to be read, and folded again. An automated run looks at it for a moment. */
    const auto Read = [this](FTNWKPlayMenu Page)
    {
        FTNWKOpeningStep Out;
        const TSharedRef<bool> bRead = MakeShared<bool>(false);
        Page.bFullScreen = false;
        Page.BackButton = 0;
        Out.Begin = [this, bRead, Page = MoveTemp(Page)]()
        {
            Sound->PlayFlat(ETNWKSynthSound::Paper, 0.6f);
            Hud->OpenMenu(Page, FTNWKOnMenuChosen::CreateLambda([bRead](int32) { *bRead = true; }));
        };
        Out.Tick = [this, bRead, Up = MakeShared<float>(0.0f)](float DeltaSeconds)
        {
            if (AutoOption != INDEX_NONE && Hud->IsMenuOpen() && (*Up += DeltaSeconds) > 5.0f) { Hud->ChooseMenuButton(0); }
            return *bRead;
        };
        return Out;
    };

    if (Stage == TEXT("print"))
    {
        Night(false);
        PlacePlayer(FVector(40, 560, 0), 88.0f);
        FTNWKPlayMenu Bill;
        Bill.Title = LOCTEXT("BillTitle", "MERCY ROBBERS ATTACK PAYROLL, ENDANGER WORKERS");
        Bill.Line = LOCTEXT("BillLine", "A notice from the Meridian company");
        Bill.Body = { LOCTEXT("BillA", "Armed residents of the settlement called Mercy stopped a lawful payroll at Sixmile on the fourteenth of this month. Working men and women were put in danger of their lives."),
            LOCTEXT("BillB", "Decent families still living among these people are advised to leave them."), LOCTEXT("BillC", "The company regrets the delay in wages.") };
        Bill.Buttons = { LOCTEXT("BillDone", "Leave it where it is") };
        Add(Use(LOCTEXT("SeeBill", "Somebody has pasted a handbill by the door"), C4Bill + FVector(0, -20, 0), LOCTEXT("ReadBill", "Read it"), 0.0f, 210.0f));
        Add(Read(Bill));
        Add(GoTo(LOCTEXT("InToNell", "Nell's lamp is lit. Go in"), FVector(25, 1120, 0), 95.0f));
        Add(TurnToPerson(TEXT("nell")));
        Add(Say({ TEXT("c4_05_amos_0010"), TEXT("c4_05_nell_0010"), TEXT("c4_05_amos_0020"), TEXT("c4_05_nell_0020") }));
        const FText Ink = LOCTEXT("InkFirst", "Help Nell pull the first sheet");
        const FVector Bed = Press + FVector(0, -40, 110);
        Add(Use(Ink, Bed, LOCTEXT("RollInk", "Ink the type. It has your name in it"), 1.6f, 160.0f));
        Add(Do([this, Bed]() { Sound->PlayAt(ETNWKSynthSound::Scrape, Bed, 0.35f, 1.3f); }));
        Add(Use(Ink, Bed, LOCTEXT("PullFirst", "Pull the bar"), 1.2f, 160.0f));
        Add(Do([this, Bed, Nell]() { Sound->PlayAt(ETNWKSynthSound::Knock, Bed, 0.7f, 0.6f); Sound->PlayAt(ETNWKSynthSound::Paper, Bed, 0.7f); Sheet->SetActorHiddenInGame(false); Nell->LookAt(Sheet); }));
        Add(Wait(1.0f));
        Add(Do([this, Nell]() { Nell->LookAt(Player()); }));
        Add(Say({ TEXT("c4_05_nell_0030") }));
        FTNWKPlayMenu Page;
        Page.Title = LOCTEXT("SheetTitle", "ADA DUARTE");
        Page.Line = LOCTEXT("SheetLine", "died at Black Creek in 1891, with others. This is what was done to them, and who did it.");
        Page.Body = { LOCTEXT("SheetA", "The company's security men shut striking railway workers and their families in the bunkhouse for the night. ABEL KELLS was one of them. The other names are printed here as their families give them to us."),
            LOCTEXT("SheetB", "GIDEON HARKER, foreman of security, gave the order to burn it."),
            LOCTEXT("SheetC", "AMOS ROOK barred the east door. He knew there were people inside. When the fire began he stayed at his post. Then he broke the bar and carried out one child. The duty roster for that night has his name on it, in his own hand, and so does this."),
            LOCTEXT("SheetD", "The company says that people from Mercy stopped its pay train. They did. BEATRICE WARD was shot dead there, helping the crew out."),
            LOCTEXT("SheetE", "I was the child. Printed at Mercy by NELL DUARTE.") };
        Page.Buttons = { LOCTEXT("SheetDone", "Put it down") };
        Add(Use(LOCTEXT("ReadAll", "Read the whole sheet"), Bed, LOCTEXT("TakeSheetUp", "Take it to the lamp"), 0.0f, 170.0f));
        Add(Read(Page));
        Add(Say({ TEXT("c4_05_amos_0030"), TEXT("c4_05_nell_0040") }));
        const FText Rest = LOCTEXT("PullRest", "Print the rest");
        for (int32 Pull = 0; Pull < 2; ++Pull)
        {
            Add(Use(Rest, Bed, Pull == 0 ? LOCTEXT("InkAgain", "Ink it") : LOCTEXT("InkOnce", "Ink it again"), 0.9f, 160.0f));
            Add(Use(Rest, Bed, LOCTEXT("PullFirst", "Pull the bar"), 0.9f, 160.0f));
            Add(Do([this, Bed]() { Sound->PlayAt(ETNWKSynthSound::Knock, Bed, 0.7f, 0.6f); Sound->PlayAt(ETNWKSynthSound::Paper, Bed, 0.7f); ShowThing(TEXT("c4_pile"), true); }));
        }
        Add(Do([this]() { Caption(LOCTEXT("Forty", "[By one in the morning there are forty.]"), 4.0f); }));
        Add(Use(LOCTEXT("TieUp", "Tie them up for the post"), FVector(-190, 1215, 95), LOCTEXT("TieBundles", "Make five bundles"), 1.8f, 190.0f));
        Add(Do([this]() { ShowThing(TEXT("c4_pile"), false); ShowThing(TEXT("c4_bundles"), true); Person(TEXT("nell"))->WalkTo(FVector(-215, 1345, 0), 140.0f); ShowPerson(TEXT("rosa"), FVector(0, 700, 0), 90.0f)->WalkTo(FVector(-90, 1070, 0), 160.0f); }));
        Add(TurnTo(FVector(-215, 1345, 0)));
        Add(Say({ TEXT("c4_05_nell_0050"), TEXT("c4_05_rosa_0010"), TEXT("c4_05_nell_0060"), TEXT("c4_05_amos_0040"), TEXT("c4_05_rosa_0020") }));
        Add(Wait(1.0f));
    }
    else if (Stage == TEXT("protect"))
    {
        if (CoverApi->IsCovered())
        {
            Night(true);
            Nell->Place(FVector(-215, 1345, 0), -60.0f);
            ShowPerson(TEXT("rosa"), FVector(-90, 1070, 0), 60.0f);
            PlacePlayer(FVector(10, 1180, 0), 160.0f);
        }
        Add(Say({ TEXT("c4_05_nell_0070") }));
        Add(Choose({ LOCTEXT("SeeRosa", "Ride with Rosa to the train"), LOCTEXT("StayPress", "Stay, and guard the press") }, [this, Nell, Rosa, Night](int32 Option)
        {
            Commit(TEXT("c4_05.protect"), FTNWKChoiceValue::MakeString(Option == 0 ? TEXT("courier") : TEXT("press")));
            FTNWKCoverCard Card;
            Card.Kind = ETNWKCoverCardKind::Dated;
            if (Option == 0)
            {
                Add(Say({ TEXT("c4_05_amos_0050"), TEXT("c4_05_nell_0080") }));
                const FVector Block = FTNWKOpeningPlaces::Road + FVector(0, 21500, 0);
                const auto Show = [this](FName Id) { ShowThing(Id, true); return Thing(Id); };
                Card.Title = LOCTEXT("RoadTitle", "The Road to Riggs");
                Card.Line = LOCTEXT("RoadLine", "First light. The train east goes at six");
                Add(Cover(Card, [this, Rosa, Block, Show]()
                {
                    StageMercy(true, true);
                    SetSky(5, 50, ETNWKAtmosphereWeather::Mist, 0.3f);
                    Log->SetActorLocation(FTNWKOpeningPlaces::Road + FVector(-560, FTNWKOpeningPlaces::LogY, 0));
                    PlaceHorse(Block + FVector(120, -5200, 0), 90.0f);
                    PlacePlayer(Block + FVector(250, -5380, 0), 100.0f);
                    Rosa->SetActorHiddenInGame(false);
                    Rosa->Place(Block + FVector(-190, -5000, 0), 90.0f);
                    Rosa->SetOnHorse(true);
                    ATNWKGreyboxWagon* Cart = OtherWagon(TEXT("c4_cart"));
                    Cart->SetActorHiddenInGame(false);
                    Cart->SetActorLocationAndRotation(Block + FVector(-120, 140, 0), FRotator(0, 0, 0));
                    ShowPerson(TEXT("sixmile_guard"), Block + FVector(-60, -150, 0), -90.0f);
                    ShowPerson(TEXT("c4_guard_2"), Block + FVector(170, -110, 0), -90.0f);
                    const TSharedRef<FC4Train> Train = C4TakeTrain(Show, Sound, 1500.0, true, true);
                    Escort = [this, Rosa, Train](float DeltaSeconds)
                    {
                        // Rosa keeps a length ahead or behind, and waits when he waits.
                        const FVector Want = PlayerLocation() + FVector(-240.0, 60.0, 0);
                        const FVector To(Want.X, FMath::Min(Want.Y, C4Riggs.Y + 180.0), 0);
                        const double Off = FVector::Dist2D(To, Rosa->GetActorLocation());
                        if (Off > 130.0 && Rosa->IsOnHorse()) { Rosa->WalkTo(To, static_cast<float>(FMath::Clamp(Off * 0.9, 150.0, 1150.0))); }
                        const APlayerController* PC = Controller();
                        Train->Tick(DeltaSeconds, PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : PlayerLocation(), TNWKPlayerOptions::WorldVolume(FrontEnd->GetSettings()));
                    };
                }));
                Add(MountUp(LOCTEXT("MountDawn", "Mount up and ride with Rosa")));
                Add(RideTo(LOCTEXT("SeeCart", "Ride for Riggs"), Block + FVector(60, -760, 0), 330.0f, {}));
                Add(Say({ TEXT("c4_05_sixmile_guard_0010"), TEXT("c4_05_rosa_0030"), TEXT("c4_05_amos_0070") }));
                Add(Choose({ LOCTEXT("GoRound", "Leave them their cart. Go round by the south road"), LOCTEXT("MoveCart", "Get down and move the cart") }, [this, Block](int32 Way)
                {
                    if (Way == 0)
                    {
                        Add(Do([this]() { Caption(LOCTEXT("SouthRoad", "[Rosa is off the road before he has finished pointing. They have a cart. She has a horse.]"), 5.0f); }));
                        Add(RideTo(LOCTEXT("RideRound", "Follow the south road round them"), Block + FVector(-1250, 500, 0), 420.0f, {}));
                    }
                    else
                    {
                        Add(GetDown(LOCTEXT("DownCart", "Get down")));
                        FTNWKGunman First;
                        First.Who = TEXT("sixmile_guard");
                        First.At = Block + FVector(-60, -150, 0);
                        First.Nerve = 0.2f;
                        First.Class = TEXT("security");
                        FTNWKGunman Second;
                        Second.Who = TEXT("c4_guard_2");
                        Second.At = Block + FVector(170, -110, 0);
                        Second.Cover = { Block + FVector(120, 320, 0) };
                        Second.Nerve = 0.3f;
                        Second.Class = TEXT("security");
                        FTNWKGunfightRules Rules;
                        Rules.Friends = { TEXT("rosa") };
                        Add(Fight->Gunfight(LOCTEXT("StandAside", "Make them stand aside. Nobody has to be hurt over a letter"), { First, Second }, Rules));
                        Add(UseOn(LOCTEXT("LeadCart", "Lead the cart off the road"), OtherWagon(TEXT("c4_cart")), FVector(330, -90, 100), LOCTEXT("TakeBridle", "Take the near horse's bridle"), 260.0f, 85.0));
                        Add(Slide(OtherWagon(TEXT("c4_cart")), FTransform(FRotator(0, 14, 0), Block + FVector(700, 260, 0)), 3.2f));
                        Add(MountUp(LOCTEXT("MountAgain", "Mount up")));
                    }
                    Add(RideTo(LOCTEXT("OnToTrain", "Ride on to the station. The train is in"), C4Riggs + FVector(260, 260, 0), 430.0f, {}));
                    Add(GetDown(LOCTEXT("DownTrain", "Get down at the platform")));
                    Add(Do([this]()
                    {
                        ATNWKGreyboxPerson* Her = Person(TEXT("rosa"));
                        Escort = nullptr;
                        Her->SetOnHorse(false);
                        Her->WalkTo(C4Riggs + FVector(430, 1210, 20), 210.0f);
                    }));
                    Add(Use(LOCTEXT("ToMailCar", "Take the bundle to the mail car"), C4Riggs + FVector(300, 1290, 130), LOCTEXT("HandUp", "Hand it up"), 0.0f, 220.0f));
                    Add(Do([this]()
                    {
                        const auto Again = [this](FName Id) { ShowThing(Id, true); return Thing(Id); };
                        const TSharedRef<FC4Train> Train = C4TakeTrain(Again, Sound, 1500.0, true, true);
                        Train->StopAt = 26000.0;
                        Train->Blow();
                        Escort = [this, Train](float DeltaSeconds)
                        {
                            const APlayerController* PC = Controller();
                            Train->Tick(DeltaSeconds, PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : PlayerLocation(), TNWKPlayerOptions::WorldVolume(FrontEnd->GetSettings()));
                        };
                        Caption(LOCTEXT("SheGoes", "[A man in shirtsleeves takes it without looking at it, and throws it in with the rest.]"), 5.0f);
                    }));
                    Add(Wait(3.5f));
                    Add(TurnToPerson(TEXT("rosa")));
                    Add(Say({ TEXT("c4_05_rosa_0040"), TEXT("c4_05_amos_0080"), TEXT("c4_05_rosa_0050") }));
                    Add(Wait(2.5f));
                }));
                return;
            }
            Add(Say({ TEXT("c4_05_amos_0060"), TEXT("c4_05_nell_0090") }));
            Add(Do([Nell, Rosa]() { Rosa->WalkTo(FVector(-1050, -500, 0), 200.0f); Nell->WalkTo(FTNWKOpeningPlaces::Press + FVector(118, -10, 0), 140.0f); }));
            Add(GoTo(LOCTEXT("ToStep", "Go out and stand on the step"), FVector(20, 740, 0), 80.0f));
            Add(Do([this]()
            {
                ShowPerson(TEXT("sixmile_guard"), FVector(-420, -420, 0), 60.0f)->WalkTo(FVector(-70, 330, 0), 150.0f);
                ShowPerson(TEXT("c4_guard_2"), FVector(-560, -330, 0), 60.0f)->WalkTo(FVector(-280, 360, 0), 145.0f);
                ShowPerson(TEXT("c4_guard_3"), FVector(-300, -540, 0), 60.0f)->WalkTo(FVector(130, 250, 0), 150.0f);
                Caption(LOCTEXT("ThreeCome", "[Past three. The press is still going behind him. Three men come up the yard, and one has a sledgehammer.]"), 6.0f);
            }));
            Add(TurnTo(FVector(-250, -200, 0)));
            Add(WaitFor(TEXT("sixmile_guard"), FVector(-70, 330, 0), 150.0f));
            Add(Say({ TEXT("c4_05_sixmile_guard_0020"), TEXT("c4_05_amos_0090") }));
            const auto Man = [](const TCHAR* Who, const FVector& At, float After, float Nerve)
            {
                FTNWKGunman Out;
                Out.Who = Who;
                Out.At = At;
                Out.After = After;
                Out.Nerve = Nerve;
            Out.Class = TEXT("security");
                return Out;
            };
            Add(Fight->Gunfight(LOCTEXT("HoldStep", "Hold the step. They were paid to break a machine, not to be shot at"),
                { Man(TEXT("sixmile_guard"), FVector(-70, 330, 0), 0.0f, 0.3f), Man(TEXT("c4_guard_2"), FVector(-280, 360, 0), 0.5f, 0.2f), Man(TEXT("c4_guard_3"), FVector(130, 250, 0), 1.5f, 0.1f) }));
            Add(Do([this]()
            {
                int32 Along = 0;
                for (const TCHAR* Who : { TEXT("sixmile_guard"), TEXT("c4_guard_2"), TEXT("c4_guard_3") }) { if (Fight->GetPosture(Who) == ETNWKPosture::Standing) { Person(Who)->WalkTo(FVector(-700 + 150 * Along++, -1700, 0), 300.0f); } }
                Caption(LOCTEXT("LeavesHammer", "[They leave the hammer. Tom will find a use for it.]"), 4.5f);
            }));
            Add(Wait(2.0f));
            Add(GoTo(LOCTEXT("BackIn", "Go in and tell Nell"), FVector(25, 1120, 0), 95.0f));
            Add(TurnToPerson(TEXT("nell")));
            Add(Say({ TEXT("c4_05_nell_0100"), TEXT("c4_05_amos_0100"), TEXT("c4_05_nell_0110") }));
            Card.Title = LOCTEXT("SunTitle", "Sunrise");
            Card.Line = LOCTEXT("SunLine", "Mercy");
            Add(Cover(Card, [this, Nell, Rosa]()
            {
                StageMercy(true, true);
                SetSky(6, 40, ETNWKAtmosphereWeather::Clear, 0.4f);
                ShowThing(TEXT("c4_bill"), true);
                PlacePlayer(FVector(20, 720, 0), -112.0f);
                ShowPerson(TEXT("nell"), FVector(150, 700, 0), -110.0f)->LookAt(Rosa);
                Rosa->SetActorHiddenInGame(false);
                Rosa->Place(FVector(-700, -900, 0), 60.0f);
                Rosa->SetOnHorse(true);
            }));
            Add(WaitFor(TEXT("rosa"), FVector(-130, 330, 0), 330.0f));
            Add(TurnToPerson(TEXT("rosa")));
            Add(Say({ TEXT("c4_05_rosa_0060") }));
            Add(Wait(2.5f));
        }));
    }
}

#undef LOCTEXT_NAMESPACE
