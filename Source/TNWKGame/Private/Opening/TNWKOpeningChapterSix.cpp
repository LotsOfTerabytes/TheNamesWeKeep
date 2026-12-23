// Chapter Six: C6_01 to C6_05, one function per mission. How to write one: docs/MISSION_SCRIPTING.md. Lines come from
// docs/DIALOGUE_DRAFT.md by ID; stages, choices and dates come from the records (world-state/data). TEMP staging; captions,
// objectives and answers written here are new text for the writers.
//
// Everything here is a contained room and most of it is listening, so the camera is staged: still views that show both faces,
// cut on who speaks, and small honest things for the hands in between.

#include "Opening/TNWKOpeningDirector.h"

#include "Atmosphere/TNWKAtmosphereTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "FrontEnd/TNWKFrontEndSubsystem.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Opening/TNWKArt.h"
#include "Opening/TNWKGreybox.h"
#include "Opening/TNWKOpeningBlaze.h"
#include "Opening/TNWKOpeningFight.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Opening/TNWKOpeningSound.h"
#include "Opening/TNWKOpeningValley.h"
#include "Opening/TNWKSolid.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKGameplayCameraComponent.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"
#include "Script/TNWKMissionDirector.h"
#include "Wiring/TNWKMissionCoverAdapter.h"
#include "Wiring/TNWKPlayerOptions.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

#define LOCTEXT_NAMESPACE "TNWKOpeningC6"

using TNWKGreybox::EShape;

namespace
{
    // Three rooms, 60 m apart, on empty ground: the ride maps' hills and yards come down across X = 300000.
    const FVector C6Court(200000, -58000, 120);
    const FVector C6Cell(200000, -64000, 120);
    const FVector C6Office(200000, -70000, 120);

    // The courtroom: the bench at the far wall, the stand on its left, the rail, and the public's benches by the door.
    const FVector C6Stand = C6Court + FVector(-285, 205, 0);
    const FVector C6CounselSeat = C6Court + FVector(215, -92, 0);
    const FVector C6JudgeSeat = C6Court + FVector(0, 392, 0);
    const FVector C6ClerkSeat = C6Court + FVector(260, 262, 0);
    const FVector C6Asking = C6Court + FVector(-55, 25, 0);
    const FVector C6CourtDoor = C6Court + FVector(0, -425, 0);
    constexpr float C6BenchY = -208.0f;

    // The cell: the cot on the left, the table under the window, a chair at each end of it, the door in the near wall.
    const FVector C6Table = C6Cell + FVector(50, 40, 0);
    const FVector C6HisSeat = C6Cell + FVector(150, 40, 0);
    const FVector C6HerSeat = C6Cell + FVector(-48, 40, 0);
    const FVector C6SpareChair = C6Cell + FVector(122, -134, 0);
    const FVector C6CellDoor = C6Cell + FVector(0, -150, 0);
    const FVector C6DaneAt = C6Cell + FVector(48, -138, 0);
    const FVector C6Page = C6Cell + FVector(84, 42, 76.6);
    constexpr int32 C6PageRows = 18;
    constexpr int32 C6RowWide = 33;

    // The receiver's desk.
    const FVector C6Desk = C6Office + FVector(0, 60, 0);
    const FVector C6NellSeat = C6Office + FVector(-25, -42, 0);
    const FVector C6Clause = C6Office + FVector(-22, 40, 77);

    /** Whoever is too near the lens is left out of the picture, which goes by where the camera is: so it moves at once, not next frame. */
    void C6CutNow(const ATNWKPlayerCharacter& Who)
    {
        const APlayerController* PC = Cast<APlayerController>(Who.GetController());
        if (PC && PC->PlayerCameraManager) { PC->PlayerCameraManager->UpdateCamera(0.02f); }
    }

    /** A still view of the scene: from here, at that. Always a cut. */
    void C6Shot(ATNWKPlayerCharacter* Who, const FVector& From, const FVector& At, float Fov)
    {
        if (!Who) { return; }
        Who->GetGameplayCamera()->BeginFixedCloseView(FTransform((At - From).Rotation(), From), Fov, 0.01f);
        C6CutNow(*Who);
    }

    /** Back to the player's own view. */
    void C6OwnEyes(ATNWKPlayerCharacter* Who)
    {
        if (Who) { Who->GetGameplayCamera()->EndFixedCloseView(0.01f); }
    }

    /**
     * Words on a page. A page lies flat with its head to its own +Y, so its left edge, as it is read, is at +X; words start at At.
     * Ink for print, a softer grey for his pencil.
     */
    UTextRenderComponent* C6Words(ATNWKGreyboxSet& Page, const FText& Words, const FVector& At, float Size, const FColor& Colour, float Tilt = 0.0f, EHorizTextAligment Align = EHTA_Left)
    {
        UTextRenderComponent* Out = NewObject<UTextRenderComponent>(&Page);
        Out->SetMobility(EComponentMobility::Movable);
        Out->SetupAttachment(Page.GetRootComponent());
        Out->SetText(Words);
        Out->SetHorizontalAlignment(Align);
        Out->SetVerticalAlignment(EVRTA_TextCenter);
        Out->SetWorldSize(Size);
        Out->SetTextRenderColor(Colour);
        const FVector Head = FRotator(0, Tilt, 0).RotateVector(FVector(0, 1, 0));
        Out->SetRelativeLocationAndRotation(At, FRotationMatrix::MakeFromXZ(FVector(0, 0, 1), Head).Rotator());
        Out->SetCastShadow(false);
        Out->RegisterComponent();
        return Out;
    }
    const FColor C6Ink(30, 28, 30);
    const FColor C6Pencil(74, 70, 68);

    /** One sentence broken into rows no wider than the page. */
    TArray<FString> C6Rows(const FString& Words, int32 Wide)
    {
        TArray<FString> Each, Out;
        Words.ParseIntoArray(Each, TEXT(" "));
        for (const FString& Word : Each)
        {
            if (Out.IsEmpty() || Out.Last().Len() + 1 + Word.Len() > Wide) { Out.Add(Word); }
            else { Out.Last() += TEXT(" ") + Word; }
        }
        return Out;
    }

    /** The hand writes it out from the next empty row, letter by letter. The page's rows are its text pieces, top to bottom. */
    FTNWKOpeningStep C6Write(ATNWKGreyboxSet* Page, const TSharedRef<int32>& NextRow, TFunction<FText()> Words, float LettersASecond = 34.0f)
    {
        FTNWKOpeningStep Step;
        const TWeakObjectPtr<ATNWKGreyboxSet> Weak(Page);
        const TSharedRef<TArray<FString>> Rows = MakeShared<TArray<FString>>();
        const TSharedRef<float> Written = MakeShared<float>(0.0f);
        const TSharedRef<int32> First = MakeShared<int32>(0);
        Step.Begin = [Rows, First, NextRow, Words = MoveTemp(Words)]()
        {
            *Rows = C6Rows(Words().ToString(), C6RowWide);
            *First = *NextRow;
            *NextRow += Rows->Num();
        };
        Step.Tick = [Weak, Rows, Written, First, LettersASecond](float DeltaSeconds)
        {
            if (!Weak.IsValid()) { return true; }
            TInlineComponentArray<UTextRenderComponent*> Lines(Weak.Get());
            *Written += DeltaSeconds * LettersASecond;
            int32 Left = FMath::FloorToInt32(*Written);
            bool bAll = true;
            for (int32 Row = 0; Row < Rows->Num(); ++Row)
            {
                const FString& Whole = (*Rows)[Row];
                if (Lines.IsValidIndex(*First + Row)) { Lines[*First + Row]->SetText(FText::FromString(Whole.Left(FMath::Clamp(Left, 0, Whole.Len())))); }
                bAll &= Left >= Whole.Len();
                Left -= Whole.Len();
            }
            return bAll;
        };
        return Step;
    }

    void C6WipePage(ATNWKGreyboxSet* Page)
    {
        TInlineComponentArray<UTextRenderComponent*> Lines(Page);
        for (UTextRenderComponent* Line : Lines) { Line->SetText(FText::GetEmpty()); }
    }

    /** Pinned to the +X wall, head up. */
    FRotator C6Pinned() { return FRotationMatrix::MakeFromYZ(FVector(0, 0, 1), FVector(-1, 0, 0)).Rotator(); }

    /** Stays where they stand until StandPlayer or PlacePlayer moves them on. */
    void C6Rooted(ATNWKPlayerCharacter* Who)
    {
        if (!Who) { return; }
        Who->GetCharacterMovement()->StopMovementImmediately();
        Who->GetCharacterMovement()->DisableMovement();
    }

    /**
     * Something the hands do in a still view: a plain verb, held or tapped, with nothing to walk to or aim at. The prompt is the
     * same one the rest of the game uses.
     */
    FTNWKOpeningStep C6Act(ATNWKOpeningDirector* Self, FTNWKOpeningGoal* Goal, const FText& Objective, const FText& Verb, float HoldSeconds)
    {
        FTNWKOpeningStep Step;
        Step.Objective = Objective;
        const TSharedRef<float> Held = MakeShared<float>(0.0f);
        const TSharedRef<bool> bWorking = MakeShared<bool>(false);
        Step.Tick = [Self, Goal, Verb, HoldSeconds, Held, bWorking](float DeltaSeconds)
        {
            const UGameInstance* Game = Self->GetGameInstance();
            UTNWKPlayHudSubsystem* Hud = Game->GetSubsystem<UTNWKPlayHudSubsystem>();
            const ATNWKPlayerController* PC = Cast<ATNWKPlayerController>(Self->GetWorld()->GetFirstPlayerController());
            if (!Hud || !PC) { return true; }
            const FTNWKPlayerInputFrame& Now = PC->GetLastInputFrame();
            const FTNWKPlayerSettings& Settings = Game->GetSubsystem<UTNWKFrontEndSubsystem>()->GetSettings();
            const bool bHold = HoldSeconds > 0.0f;
            const float Seconds = TNWKPlayerOptions::HoldTime(HoldSeconds, Settings);
            Goal->bHoldPrimary = bHold;
            Goal->bTapPrimary = !bHold;
            bool bDone = !bHold && Now.bPrimaryPressed;
            if (bHold)
            {
                if (!Settings.bToggleHolds) { *bWorking = Now.bPrimaryDown; }
                else if (Now.bPrimaryPressed) { *bWorking = !*bWorking; }
                *Held = *bWorking ? *Held + DeltaSeconds : 0.0f;
                bDone = *Held >= Seconds;
            }
            if (bDone)
            {
                Hud->ClearPrompt();
                return true;
            }
            FTNWKPlayPrompt Prompt;
            Prompt.Verb = Verb;
            Prompt.bHold = bHold;
            Prompt.Progress = bHold ? *Held / Seconds : 0.0f;
            Hud->SetPrompt(Prompt);
            return false;
        };
        return Step;
    }

    /** A page to read, over the scene, with one button. Automated runs turn it over themselves. */
    FTNWKOpeningStep C6Read(ATNWKOpeningDirector* Self, TFunction<FTNWKPlayMenu()> Page, bool bAuto)
    {
        FTNWKOpeningStep Step;
        const TSharedRef<bool> bRead = MakeShared<bool>(false);
        const TSharedRef<float> Open = MakeShared<float>(0.0f);
        Step.Begin = [Self, Page = MoveTemp(Page), bRead]()
        {
            Self->GetGameInstance()->GetSubsystem<UTNWKPlayHudSubsystem>()->OpenMenu(Page(), FTNWKOnMenuChosen::CreateWeakLambda(Self, [bRead](int32) { *bRead = true; }));
        };
        Step.Tick = [Self, bRead, Open, bAuto](float DeltaSeconds)
        {
            UTNWKPlayHudSubsystem* Hud = Self->GetGameInstance()->GetSubsystem<UTNWKPlayHudSubsystem>();
            if (bAuto && !*bRead && (*Open += DeltaSeconds) > 5.0f && Hud->IsMenuOpen()) { Hud->ChooseMenuButton(0); }
            return *bRead || !Hud->IsMenuOpen();
        };
        return Step;
    }

    /** What the town will be when this mission ends, read by ending it on a copy: the record's own sum, not a second one. */
    FString C6TownWillBe(const FStoryWorld& Now)
    {
        FStoryWorld Ahead = Now;
        Ahead.CompleteMission();
        return Ahead.Flag(TEXT("c6_02.mercy_status")).ToJsString();
    }

    FTNWKCoverCard C6Card(ETNWKCoverCardKind Kind, const FText& Title, const FText& Line)
    {
        FTNWKCoverCard Card;
        Card.Kind = Kind;
        Card.Title = Title;
        Card.Line = Line;
        return Card;
    }

    /** The last train: each piece keeps to the lie of the land. */
    struct FC6Car
    {
        const TCHAR* Id;
        const TCHAR* Mesh;
        FVector Size;
        double Behind;
    };
    const FC6Car C6Train[] = {
        { TEXT("c6_train_engine"), TEXT("SM_Locomotive"), FVector(900, 260, 330), 0.0 },
        { TEXT("c6_train_tender"), TEXT("SM_Tender"), FVector(560, 270, 260), 730.0 },
        { TEXT("c6_train_car_a"), TEXT("SM_BoxCar"), FVector(1000, 270, 350), 1510.0 },
        { TEXT("c6_train_car_b"), TEXT("SM_WorkersCar"), FVector(1200, 270, 350), 2610.0 },
        { TEXT("c6_train_car_c"), TEXT("SM_WorkersCar"), FVector(1200, 270, 350), 3810.0 } };
    constexpr int32 C6Rails = 24;

    /** A straight stretch of open, nearly level valley, and somewhere to stand and see it: found once, by asking the ground. */
    FVector2D C6TrainLine()
    {
        static const FVector2D Found = []()
        {
            const FTNWKValleyShape& Land = FTNWKValleyShape::Get();
            FVector2D Best(20000.0, 0.0);
            double Least = MAX_dbl;
            for (double X = -52000.0; X <= 62000.0; X += 2000.0)
            {
                for (double Y = -30000.0; Y <= 60000.0; Y += 2500.0)
                {
                    if (FMath::Abs(X) < 14000.0 && FMath::Abs(Y) < 14000.0) { continue; } // Not through Mercy.
                    double Cost = 0.0;
                    for (double Along = -12000.0; Along <= 12000.0; Along += 800.0)
                    {
                        const FVector2D At(X, Y + Along);
                        Cost += FMath::Abs(Land.HeightAt(X, Y + Along + 800.0) - Land.HeightAt(At));
                        Cost += 400.0 * FTNWKValleyShape::Wooded(At) + 600.0 * FTNWKValleyShape::Edge(At) + (FTNWKValleyShape::CreekDistance(At) < 1500.0 ? 400.0 : 0.0);
                        // Nothing between it and whoever watches from the west.
                        for (double Off = 1500.0; Off <= 7500.0; Off += 1500.0)
                        {
                            const FVector2D Near(X - Off, Y + Along * (1.0 - Off / 9000.0));
                            Cost += 120.0 * FTNWKValleyShape::Wooded(Near) + 0.3 * FMath::Max(0.0, Land.HeightAt(Near) - Land.HeightAt(X, Y));
                        }
                    }
                    if (Cost < Least)
                    {
                        Least = Cost;
                        Best = FVector2D(X, Y);
                    }
                }
            }
            return Best;
        }();
        return Found;
    }
}

void ATNWKOpeningDirector::ChapterSixMissions(TArray<FStoryMission>& Out)
{
    FStoryMission& Oath = Out.AddDefaulted_GetRef();
    Oath.Id = TEXT("C6_01");
    Oath.Build = &ATNWKOpeningDirector::BuildC6_01;
    Oath.Number = LOCTEXT("C6Number", "Chapter Six");
    Oath.Chapter = LOCTEXT("C6Chapter", "What He Says Under Oath");
    Oath.Title = LOCTEXT("C6_01Title", "Put My Name There");
    Oath.When = LOCTEXT("C6_01When", "The courthouse at Blackwater, winter 1904");
    Oath.DayLine = LOCTEXT("C6_01Day", "The court is sitting in Blackwater. Amos is to give his evidence");
    Oath.Choices = { { TEXT("c6_01.manner"), TEXT("the_door") } };

    FStoryMission& Price = Out.AddDefaulted_GetRef();
    Price.Id = TEXT("C6_02");
    Price.Build = &ATNWKOpeningDirector::BuildC6_02;
    Price.Title = LOCTEXT("C6_02Title", "The Price of a Place");
    Price.When = LOCTEXT("C6_02When", "You are Nell. The asset receiver's office, March 1904");
    Price.DayLine = LOCTEXT("C6_02Day", "Nell and Harriet Pike are to see the asset receiver about Mercy");

    FStoryMission& Sentence = Out.AddDefaulted_GetRef();
    Sentence.Id = TEXT("C6_03");
    Sentence.Build = &ATNWKOpeningDirector::BuildC6_03;
    Sentence.Title = LOCTEXT("C6_03Title", "A Sentence Is Not an Answer");
    Sentence.When = LOCTEXT("C6_03When", "You are Amos. The same courtroom, April 1904");
    Sentence.DayLine = LOCTEXT("C6_03Day", "The court will pass sentence on Amos");

    FStoryMission& Things_ = Out.AddDefaulted_GetRef();
    Things_.Id = TEXT("C6_04");
    Things_.Build = &ATNWKOpeningDirector::BuildC6_04;
    Things_.Title = LOCTEXT("C6_04Title", "The Things He Can Give Back");
    Things_.When = LOCTEXT("C6_04When", "The county jail, May 1904");
    Things_.DayLine = LOCTEXT("C6_04Day", "Amos has things to give back, and a letter to write");

    FStoryMission& Visit = Out.AddDefaulted_GetRef();
    Visit.Id = TEXT("C6_05");
    Visit.Build = &ATNWKOpeningDirector::BuildC6_05;
    Visit.Title = LOCTEXT("C6_05Title", "There Is Still a Train");
    Visit.When = LOCTEXT("C6_05When", "The county jail, July 1904");
    Visit.DayLine = LOCTEXT("C6_05Day", "Nell is coming to see Amos");
    Visit.Notice = LOCTEXT("C6_05Notice", "This is a last visit before an execution. The execution is not shown or heard. One plain line of text says that it has happened.");
}

// ---------------------------------------------------------------------------------------------------------------
// Sets

void ATNWKOpeningDirector::BuildSetsC6()
{
    using namespace TNWKGreybox;
    const auto Someone = [this](const TCHAR* Id, const FText& Name, const FLinearColor& Coat, bool bHat, bool bSkirt, float Height, const TCHAR* Art)
    {
        if (!People.Contains(Id)) { AddPerson(Id, Name, Coat, bHat, bSkirt, Height, Art); }
    };
    Someone(TEXT("bertha"), LOCTEXT("Bertha", "Bertha Kells"), FLinearColor(0.20f, 0.19f, 0.22f), false, true, 0.95f, TEXT("Bertha"));
    Someone(TEXT("tanner"), LOCTEXT("Tanner", "Lyle Tanner"), FLinearColor(0.19f, 0.18f, 0.15f), false, false, 1.0f, TEXT("Tanner"));
    Someone(TEXT("crane"), LOCTEXT("Crane", "Albert Crane"), FLinearColor(0.25f, 0.25f, 0.27f), false, false, 0.98f, TEXT("Crane"));
    Someone(TEXT("judge"), LOCTEXT("Judge", "The judge"), FLinearColor(0.05f, 0.05f, 0.055f), false, false, 0.99f, TEXT("Judge"));
    Someone(TEXT("prosecutor"), LOCTEXT("Prosecutor", "The prosecutor"), FLinearColor(0.15f, 0.17f, 0.21f), false, false, 1.02f, TEXT("Prosecutor"));

    const auto Put = [this](const TCHAR* Id, const FVector& At, float Yaw, EShape Shape, const FVector& Size, const FLinearColor& Colour, const TCHAR* Mesh, bool bInTheWay = false)
    {
        ATNWKGreyboxSet* Out = MakeThing(Id, At, Yaw, Shape, Size, Colour, Mesh);
        if (bInTheWay) { TNWKSolid::Box(Out->GetRootComponent(), FVector(0, 0, Size.Z * 0.5), Size * FVector(0.94, 0.94, 1.0)); }
        return Out;
    };
    // A chair, turned so that whoever sits in it faces Facing.
    const auto Chair = [&Put](const TCHAR* Id, const FVector& At, float Facing)
    {
        Put(Id, At, Facing + 90.0f, EShape::Cube, FVector(42, 42, 46), DarkWood, TEXT("SM_ChairPlain"));
    };
    /** Doors swing on their own edge, so the plain shape is built from it, like the finished one. */
    const auto Hung = [this](const TCHAR* Id, const FVector& Hinge) -> ATNWKGreyboxSet*
    {
        ATNWKGreyboxSet* Out = NewSet(Hinge);
        Out->Add(EShape::Cube, FVector(42, 0, 104), FVector(84, 5, 206), DarkWood);
        Out->Cover(0, TEXT("SM_Door"));
        Things.Add(Id, Out);
        return Out;
    };

    // ---- The courtroom ----
    MakeRoom(TEXT("c6_court"), C6Court, FVector(1100, 900, 420), TEXT("SM_CourtRoom"));
    Hung(TEXT("c6_court_door"), C6Court + FVector(-42, -441, 0));
    Put(TEXT("c6_court_hall"), C6Court + FVector(0, -474, 0), 0.0f, EShape::Cube, FVector(150, 8, 230), DarkWood * 0.5f, nullptr); // The passage behind the door.
    Put(TEXT("c6_bench"), C6Court + FVector(0, 330, 0), 0.0f, EShape::Cube, FVector(320, 90, 128), DarkWood, TEXT("SM_JudgeBench"), true);
    Put(TEXT("c6_stand"), C6Stand + FVector(0, 0, 0), 0.0f, EShape::Cube, FVector(118, 108, 96), Wood, TEXT("SM_WitnessStand"));
    Put(TEXT("c6_clerk_table"), C6Court + FVector(260, 198, 0), 0.0f, EShape::Cube, FVector(120, 65, 76), Wood, TEXT("SM_OfficeTable"), true);
    Chair(TEXT("c6_clerk_chair"), C6ClerkSeat, -90.0f);
    Put(TEXT("c6_counsel_table"), C6Court + FVector(250, -34, 0), 180.0f, EShape::Cube, FVector(120, 60, 76), Wood, TEXT("SM_OfficeTable"), true);
    Chair(TEXT("c6_counsel_chair_a"), C6CounselSeat, 90.0f);
    Chair(TEXT("c6_counsel_chair_b"), C6CounselSeat + FVector(70, 0, 0), 90.0f);
    ATNWKGreyboxSet* Rail = NewSet(C6Court + FVector(0, -128, 0));
    Rail->SetFixed();
    const bool bDrawnRoom = TNWKArt::Mesh(TEXT("SM_CourtRoom")) != nullptr; // It has its own rail, in this place.
    for (const double Side : { -1.0, 1.0 })
    {
        TNWKSolid::Box(Rail->GetRootComponent(), FVector(Side * 295, 0, 50), FVector(450, 14, 100));
        if (bDrawnRoom) { continue; }
        Rail->Add(EShape::Cube, FVector(Side * 295, 0, 84), FVector(450, 9, 8), DarkWood);
        Rail->Add(EShape::Cube, FVector(Side * 295, 0, 12), FVector(450, 6, 6), DarkWood);
        for (double X = 74.0; X <= 520.0; X += 27.8) { Rail->Add(EShape::Cylinder, FVector(Side * X, 0, 48), FVector(5, 5, 72), Wood); }
    }
    int32 Bench = 0;
    for (const double Y : { -216.0, -330.0 })
    {
        for (const double X : { -345.0, -155.0, 155.0, 345.0 })
        {
            Put(*FString::Printf(TEXT("c6_public_bench_%d"), Bench++), C6Court + FVector(X, Y, 0), 180.0f, EShape::Cube, FVector(180, 40, 45), Wood, TEXT("SM_Bench"));
        }
    }
    Put(TEXT("c6_court_stove"), C6Court + FVector(480, 40, 0), 90.0f, EShape::Cylinder, FVector(60, 60, 100), Iron, TEXT("SM_StoveSmall"), true);
    ATNWKGreyboxSet* Plan = NewSet(C6Court + FVector(-430, 62, 0), -32.0f);
    // An easel with a plan of one long room, and its two doors marked.
    Plan->Add(EShape::Cube, FVector(0, 0, 146), FVector(116, 3, 84), Paper);
    for (const double X : { -44.0, 44.0 }) { Plan->Add(EShape::Cube, FVector(X, -8, 92), FVector(5, 5, 186), Wood, FRotator(0, 0, 4)); }
    Plan->Add(EShape::Cube, FVector(0, 2, 101), FVector(120, 8, 4), Wood);
    for (const double Z : { 126.0, 166.0 }) { Plan->Add(EShape::Cube, FVector(0, 2, Z), FVector(92, 1.2, 1.6), Iron); }
    for (const double X : { -46.0, 46.0 })
    {
        for (const double Z : { 130.5, 161.5 }) { Plan->Add(EShape::Cube, FVector(X, 2, Z), FVector(1.6, 1.2, 10), Iron); }
        Plan->Add(EShape::Cube, FVector(X * 1.03, 2.2, 146), FVector(4.5, 1.2, 15), DarkWood * 0.7f);
    }
    for (const double X : { -24.0, -8.0, 8.0, 24.0 }) { Plan->Add(EShape::Cube, FVector(X, 2, 160), FVector(9, 1.0, 5), Cloth * 0.7f); } // Bunks.
    Things.Add(TEXT("c6_plan"), Plan);
    Put(TEXT("c6_book"), C6Stand + FVector(42, -8, 100), 14.0f, EShape::Cube, FVector(24, 17, 6), DarkWood, TEXT("SM_CourtBook"));
    // The roster from C2_04, and the page he signs: the same size, on the rail of the stand.
    const auto Sheet_ = [this](const TCHAR* Id, const FVector& At, float Yaw, const FVector2D& Size)
    {
        ATNWKGreyboxSet* Out = NewSet(At, Yaw);
        Out->Add(EShape::Cube, FVector(0, 0, 0.2), FVector(Size.X, Size.Y, 0.4), Paper);
        Things.Add(Id, Out);
        return Out;
    };
    /** A line of somebody else's writing, too small to read. */
    const auto Scrawl = [](ATNWKGreyboxSet& On, double Left, double Y, double Wide) { On.Add(EShape::Cube, FVector(Left - Wide * 0.5, Y, 0.42), FVector(Wide, 0.35, 0.08), Iron * 2.4f); };
    const FVector OnRail = C6Stand + FVector(6, -40, 96.4);
    ATNWKGreyboxSet* Roster = Sheet_(TEXT("c6_roster"), OnRail, 180.0f, FVector2D(26, 34));
    C6Words(*Roster, LOCTEXT("RosterHead", "MERIDIAN COMPANY"), FVector(0, 13.6, 0.5), 2.2f, C6Ink, 0.0f, EHTA_Center);
    C6Words(*Roster, LOCTEXT("RosterPlace", "Black Creek. Night duty"), FVector(0, 10.6, 0.5), 1.8f, C6Ink, 0.0f, EHTA_Center);
    const FText Posts[] = { LOCTEXT("PostYard", "Yard gate"), LOCTEXT("PostWest", "West door"), LOCTEXT("PostStore", "Store") };
    for (int32 Post = 0; Post < 3; ++Post)
    {
        C6Words(*Roster, Posts[Post], FVector(11.2, 6.2 - 3.6 * Post, 0.5), 1.7f, C6Ink);
        Scrawl(*Roster, 0.0, 6.0 - 3.6 * Post, 8.5 + 1.2 * Post);
    }
    C6Words(*Roster, LOCTEXT("PostEast", "East door"), FVector(11.2, -4.6, 0.5), 1.7f, C6Ink);
    C6Words(*Roster, LOCTEXT("PostEastName", "A. Rook"), FVector(1.0, -4.4, 0.5), 2.6f, C6Pencil, 3.0f);
    for (int32 Post = 0; Post < 2; ++Post) { Scrawl(*Roster, 11.2, -9.2 - 3.2 * Post, 18.0 - 4.0 * Post); }
    ATNWKGreyboxSet* Record = Sheet_(TEXT("c6_record"), OnRail, 180.0f, FVector2D(26, 34));
    C6Words(*Record, LOCTEXT("RecordHead", "Amos Rook, sworn"), FVector(0, 13.6, 0.5), 2.2f, C6Ink, 0.0f, EHTA_Center);
    const FText Said[] = { LOCTEXT("Record1", "He barred the east door."), LOCTEXT("Record2", "He knew there were people inside."), LOCTEXT("Record3", "When the fire began, he went"), LOCTEXT("Record4", "on guarding it.") };
    for (int32 Row = 0; Row < 4; ++Row) { C6Words(*Record, Said[Row], FVector(11.4, 8.6 - 3.4 * Row, 0.5), 1.62f, C6Ink); }
    Scrawl(*Record, 9.0, -11.2, 18.0);
    ATNWKGreyboxSet* Name = NewSet(OnRail + FVector(0, 0, 0.1), 180.0f); // His name, which the hand writes.
    C6Words(*Name, FText::GetEmpty(), FVector(7.0, -8.8, 0.5), 3.0f, C6Ink, 3.0f);
    Things.Add(TEXT("c6_name"), Name);

    // ---- The receiver's office ----
    MakeRoom(TEXT("c6_office"), C6Office, FVector(620, 520, 290), TEXT("SM_ReceiverRoom"));
    Hung(TEXT("c6_office_door"), C6Office + FVector(-42, -252, 0));
    Put(TEXT("c6_office_hall"), C6Office + FVector(0, -280, 0), 0.0f, EShape::Cube, FVector(150, 8, 230), DarkWood * 0.5f, nullptr);
    Put(TEXT("c6_desk"), C6Desk, 0.0f, EShape::Cube, FVector(170, 80, 76), DarkWood, TEXT("SM_LawDesk"), true);
    Chair(TEXT("c6_crane_chair"), C6Office + FVector(0, 138, 0), -90.0f);
    Chair(TEXT("c6_nell_chair"), C6NellSeat, 90.0f);
    Chair(TEXT("c6_pike_chair"), C6Office + FVector(124, 6, 0), 150.0f);
    Put(TEXT("c6_side_table"), C6Office + FVector(-225, -30, 0), 90.0f, EShape::Cube, FVector(120, 60, 76), Wood, TEXT("SM_OfficeTable"), true);
    Put(TEXT("c6_shelf_boxes"), C6Office + FVector(-262, 170, 0), 90.0f, EShape::Cube, FVector(90, 40, 120), Wood, TEXT("SM_LedgerShelf"), true);
    Put(TEXT("c6_papers"), C6Office + FVector(-225, -30, 76), 0.0f, EShape::Cube, FVector(45, 35, 30), Wood, TEXT("SM_RecordBox"));
    for (int32 Column = 0; Column < 4; ++Column)
    {
        Put(*FString::Printf(TEXT("c6_column_%d"), Column), C6Desk + FVector(-70 + 28 * Column, 17, 76), 3.0f * Column - 4.0f, EShape::Cube, FVector(22, 30, 1.0 + 0.8 * Column), Paper, TEXT("SM_PaperBundle"));
    }
    ATNWKGreyboxSet* Clause = Sheet_(TEXT("c6_clause"), C6Clause, 0.0f, FVector2D(27, 36));
    C6Words(*Clause, LOCTEXT("ClauseHead", "SETTLEMENT"), FVector(0, 15.0, 0.5), 2.2f, C6Ink, 0.0f, EHTA_Center);
    for (int32 Row = 0; Row < 3; ++Row) { Scrawl(*Clause, 11.6, 11.4 - 2.2 * Row, 23.0 - 3.0 * (Row % 2)); }
    const FText Terms[] = { LOCTEXT("Clause1", "11. The residents release all historic"), LOCTEXT("Clause2", "claims arising from the Black Creek"), LOCTEXT("Clause3", "property. And the parties will make"),
        LOCTEXT("Clause4", "no further mention of the persons"), LOCTEXT("Clause5", "concerned.") };
    ATNWKGreyboxSet* Strike = NewSet(C6Clause + FVector(11.9, 0, 0.6)); // Drawn from its left end, as she sees it.
    for (int32 Row = 0; Row < 5; ++Row)
    {
        const double Y = 3.4 - 2.7 * Row;
        C6Words(*Clause, Terms[Row], FVector(11.6, Y, 0.5), 1.42f, C6Ink);
        const double Wide = Row == 4 ? 7.6 : 22.8 - 0.8 * (Row % 3);
        Strike->Add(EShape::Cube, FVector(-Wide * 0.5, Y + 0.1 * (Row % 2), 0.1), FVector(Wide, 0.42, 0.12), Iron * 0.7f, FRotator(0, 0.6 * (Row % 2) - 0.3, 0));
    }
    Scrawl(*Clause, 11.6, -13.6, 14.0);
    Things.Add(TEXT("c6_strike"), Strike);
    ATNWKGreyboxSet* Initials = NewSet(C6Clause + FVector(0, 0, 0.6));
    C6Words(*Initials, LOCTEXT("Initials", "N. D."), FVector(1.5, -10.2, 0.1), 3.0f, C6Pencil, -4.0f);
    Things.Add(TEXT("c6_initials"), Initials);

    // ---- The cell ----
    MakeRoom(TEXT("c6_cell"), C6Cell, FVector(420, 360, 280), TEXT("SM_JailCell"));
    ATNWKGreyboxSet* Bars = NewSet(C6Cell + FVector(-50, -174, 0));
    for (double X = 4.0; X <= 96.0; X += 11.5) { Bars->Add(EShape::Cylinder, FVector(X, 0, 105), FVector(3, 3, 210), Iron); }
    for (const double Z : { 6.0, 105.0, 205.0 }) { Bars->Add(EShape::Cube, FVector(50, 0, Z), FVector(98, 3, 6), Iron); }
    Things.Add(TEXT("c6_cell_door"), Bars);
    Put(TEXT("c6_cell_hall"), C6Cell + FVector(0, -204, 0), 0.0f, EShape::Cube, FVector(170, 8, 230), DarkWood * 0.5f, nullptr);
    Put(TEXT("c6_cot"), C6Cell + FVector(-164, 34, 0), 90.0f, EShape::Cube, FVector(190, 76, 46), Wood, TEXT("SM_Cot"), true);
    Put(TEXT("c6_blanket"), C6Cell + FVector(-164, 100, 50), 90.0f, EShape::Cube, FVector(44, 60, 9), Cloth * 0.55f, TEXT("SM_WorkCoat"));
    Put(TEXT("c6_table"), C6Table, 0.0f, EShape::Cube, FVector(120, 65, 76), Wood, TEXT("SM_OfficeTable"), true);
    Chair(TEXT("c6_his_chair"), C6HisSeat, 180.0f);
    Chair(TEXT("c6_her_chair"), C6SpareChair, 90.0f);
    Put(TEXT("c6_jug"), C6Table + FVector(-8, 22, 76), 0.0f, EShape::Cylinder, FVector(14, 14, 22), Iron * 3.0f, TNWKArt::Mesh(TEXT("SM_WaterJug")) ? TEXT("SM_WaterJug") : TEXT("SM_CoffeePot"));
    Put(TEXT("c6_water"), C6Table + FVector(-34, 18, 76), 0.0f, EShape::Cylinder, FVector(8, 8, 9), Iron * 3.0f, TEXT("SM_Cup"));
    // The square the window throws on the wall over the cot. It climbs, and warms, from month to month. Pale daylight: fire's colours are fire's.
    const FLinearColor Suns[] = { FLinearColor(0.80f, 0.90f, 1.0f), FLinearColor(1.0f, 0.96f, 0.84f), FLinearColor(1.0f, 0.90f, 0.68f) };
    for (int32 Month = 0; Month < 3; ++Month)
    {
        const FVector Window(204, 30, 198);
        const FVector Falls(-210, 24, 88 + 36 * Month);
        ATNWKGreyboxSet* Sun = NewSet(C6Cell + Window);
        URectLightComponent* Beam = NewObject<URectLightComponent>(Sun);
        Beam->SetMobility(EComponentMobility::Movable);
        Beam->SetupAttachment(Sun->GetRootComponent());
        Beam->SetRelativeRotation((Falls - Window).Rotation());
        Beam->SetSourceWidth(12.0f);
        Beam->SetSourceHeight(11.0f);
        Beam->SetBarnDoorAngle(3.0f);
        Beam->SetBarnDoorLength(100.0f);
        Beam->SetAttenuationRadius(560.0f);
        Beam->SetIntensityUnits(ELightUnits::Candelas);
        Beam->SetIntensity(30000.0f + 16000.0f * Month);
        Beam->SetLightColor(Suns[Month]);
        Beam->SetSpecularScale(0.0f);
        Beam->SetCastShadows(false);
        Beam->RegisterComponent();
        Things.Add(*FString::Printf(TEXT("c6_sun_%d"), Month), Sun);
    }
    // Lined paper, and the rows his hand fills. It lies with its head away from him.
    ATNWKGreyboxSet* Blank = Sheet_(TEXT("c6_page"), C6Page, 90.0f, FVector2D(28, 40));
    for (int32 Row = 0; Row < C6PageRows; ++Row)
    {
        const double Y = 17.6 - 2.08 * Row;
        Blank->Add(EShape::Cube, FVector(0, Y - 1.0, 0.42), FVector(27, 0.07, 0.04), FLinearColor(0.42f, 0.50f, 0.58f));
        C6Words(*Blank, FText::GetEmpty(), FVector(12.6 - 0.5 * FMath::Abs(FMath::Sin(Row * 2.3)), Y, 0.55), 1.56f, C6Pencil, 0.7f * FMath::Sin(Row * 1.7f));
    }
    ATNWKGreyboxSet* Crossed = NewSet(C6Page, 90.0f); // Moved to the row it crosses out.
    for (const double Y : { -0.25, 0.2 }) { Crossed->Add(EShape::Cube, FVector(7.6, Y, 0), FVector(10.8, 0.24, 0.08), Iron, FRotator(0, Y * 7.0, 0)); }
    Things.Add(TEXT("c6_crossed"), Crossed);
    Put(TEXT("c6_pencil"), C6Page + FVector(6, -19, -0.4), 70.0f, EShape::Cube, FVector(14, 0.9, 0.9), PaleWood, TEXT("SM_Pencil"));
    Put(TEXT("c6_letter"), C6Page, 0.0f, EShape::Cube, FVector(13, 20, 1.2), Paper, TEXT("SM_LetterFolded"));
    ATNWKGreyboxSet* Tariff = Sheet_(TEXT("c6_tariff"), C6Page + FVector(-4, 0, 0.6), 90.0f, FVector2D(25, 34));
    C6Words(*Tariff, LOCTEXT("TariffHead", "SALCEDO FREIGHT"), FVector(0, 13.2, 0.5), 2.3f, C6Ink, 0.0f, EHTA_Center);
    C6Words(*Tariff, LOCTEXT("TariffDays", "Riggs. Tuesdays and Fridays"), FVector(0, 10.0, 0.5), 1.5f, C6Ink, 0.0f, EHTA_Center);
    for (int32 Row = 0; Row < 6; ++Row)
    {
        Scrawl(*Tariff, 10.4, 6.4 - 2.3 * Row, 9.0 + 1.7 * ((Row * 3) % 4));
        Scrawl(*Tariff, -7.0, 6.4 - 2.3 * Row, 3.0);
    }
    C6Words(*Tariff, LOCTEXT("TariffRook1", "No freight will be carried"), FVector(0, -10.6, 0.5), 1.62f, C6Ink, 0.0f, EHTA_Center);
    C6Words(*Tariff, LOCTEXT("TariffRook2", "by A. Rook at any price."), FVector(0, -13.0, 0.5), 1.62f, C6Ink, 0.0f, EHTA_Center);
    // What is his.
    Put(TEXT("c6_coat"), FVector::ZeroVector, 0.0f, EShape::Cube, FVector(42, 34, 10), FLinearColor(0.20f, 0.16f, 0.11f), TEXT("SM_WorkCoat"));
    Put(TEXT("c6_cup"), FVector::ZeroVector, 0.0f, EShape::Cylinder, FVector(8, 8, 9), Iron * 4.0f, TEXT("SM_Cup"));
    Put(TEXT("c6_rule"), FVector::ZeroVector, 0.0f, EShape::Cube, FVector(24, 4, 1.6), PaleWood, TEXT("SM_FoldingRule"));
    Put(TEXT("c6_box"), C6Table + FVector(-28, -4, 76), 0.0f, EShape::Cube, FVector(45, 35, 26), Wood, TEXT("SM_RecordBox"));
    // Supper, in a cloth.
    ATNWKGreyboxSet* Bundle = NewSet(C6Table);
    Bundle->Add(EShape::Sphere, FVector(0, 0, 10), FVector(27, 27, 21), Cloth * 1.35f);
    for (const double Turn : { 20.0, 110.0 }) { Bundle->Add(EShape::Cube, FVector(0, 0, 22), FVector(15, 5, 4), Cloth * 1.35f, FRotator(0, Turn, 14)); }
    Bundle->Cover(0, TEXT("SM_FoodBundle"));
    Things.Add(TEXT("c6_bundle"), Bundle);
    ATNWKGreyboxSet* Open = NewSet(C6Table + FVector(12, 2, 76));
    Open->Add(EShape::Cube, FVector(0, 0, 0.4), FVector(56, 56, 0.7), Cloth * 1.35f, FRotator(0, 9, 0));
    Open->Cover(0, TEXT("SM_FoodCloth"));
    int32 Mark = Open->Mark();
    Open->Add(EShape::Cylinder, FVector(-4, -3, 6), FVector(18, 18, 11), Iron);
    Open->Cover(Mark, TEXT("SM_Bowl"), FVector(-4, -3, 1.0));
    Things.Add(TEXT("c6_food"), Open);
    const FVector Folds[] = { FVector(56, 56, 0.7), FVector(40, 40, 1.5), FVector(40, 20, 3.0), FVector(20, 20, 5.5) };
    for (int32 Fold = 0; Fold < 4; ++Fold)
    {
        Put(*FString::Printf(TEXT("c6_cloth_%d"), Fold), C6Table + FVector(20, 0, 76), 9.0f, EShape::Cube, Folds[Fold], Cloth * 1.35f, Fold == 3 ? TEXT("SM_FoodClothFolded") : nullptr);
    }

    // ---- A train, seen once ----
    for (const FC6Car& Car : C6Train) { Put(Car.Id, FVector(0, 0, -30000), 90.0f, EShape::Cube, Car.Size, Iron * 1.5f, Car.Mesh); }
    const FTNWKValleyShape& Land = FTNWKValleyShape::Get();
    const FVector2D Line = C6TrainLine();
    ATNWKGreyboxSet* Track = NewSet(FVector::ZeroVector);
    for (int32 Piece = 0; Piece < C6Rails; ++Piece)
    {
        const double Y = Line.Y - 12000.0 + 1000.0 * (Piece + 0.5);
        const double Rise = Land.HeightAt(Line.X, Y + 500.0) - Land.HeightAt(Line.X, Y - 500.0);
        const FVector At = Land.On(Line.X, Y, 12.0);
        const FRotator Lie(FMath::RadiansToDegrees(FMath::Atan2(Rise, 1000.0)), 90, 0);
        const int32 From = Track->Mark();
        Track->Add(EShape::Cube, At, FVector(1010, 230, 16), Rock * 0.8f, Lie);
        for (const double Side : { -72.0, 72.0 }) { Track->Add(EShape::Cube, At + FVector(Side, 0, 14), FVector(1010, 7, 12), Iron, Lie); }
        Track->Cover(From, TEXT("SM_Track"), At - FVector(0, 0, 12), Lie);
    }
    Things.Add(TEXT("c6_track"), Track);
    DressC6();
}

/** Everything a stage might have moved goes back to how the rooms stand empty; each stage puts out what it needs. */
void ATNWKOpeningDirector::DressC6()
{
    if (!Things.Contains(TEXT("c6_track"))) { return; }
    const auto Home = [this](const TCHAR* Id, const FVector& At, float Yaw, bool bShow)
    {
        PlaceThing(Id, At, Yaw);
        ShowThing(Id, bShow);
    };
    for (const TCHAR* Id : { TEXT("c6_book"), TEXT("c6_roster"), TEXT("c6_record"), TEXT("c6_name"), TEXT("c6_clause"), TEXT("c6_strike"), TEXT("c6_initials"), TEXT("c6_page"),
        TEXT("c6_crossed"), TEXT("c6_letter"), TEXT("c6_tariff"), TEXT("c6_coat"), TEXT("c6_cup"), TEXT("c6_rule"), TEXT("c6_bundle"), TEXT("c6_food"), TEXT("c6_track") }) { ShowThing(Id, false); }
    for (int32 Index = 0; Index < 4; ++Index)
    {
        ShowThing(*FString::Printf(TEXT("c6_column_%d"), Index), false);
        ShowThing(*FString::Printf(TEXT("c6_cloth_%d"), Index), false);
    }
    C6WipePage(Thing(TEXT("c6_page")));
    C6WipePage(Thing(TEXT("c6_name")));
    for (int32 Month = 0; Month < 3; ++Month) { ShowThing(*FString::Printf(TEXT("c6_sun_%d"), Month), false); }
    for (const FC6Car& Car : C6Train) { Home(Car.Id, FVector(0, 0, -30000), 90.0f, false); }
    Home(TEXT("c6_court_door"), C6Court + FVector(-42, -441, 0), 0.0f, true);
    Home(TEXT("c6_office_door"), C6Office + FVector(-42, -252, 0), 0.0f, true);
    Home(TEXT("c6_cell_door"), C6Cell + FVector(-50, -174, 0), 0.0f, true);
    Home(TEXT("c6_her_chair"), C6SpareChair, 90.0f, true);
    Home(TEXT("c6_papers"), C6Office + FVector(-225, -30, 76), 0.0f, true);
    Home(TEXT("c6_water"), C6Table + FVector(-34, 18, 76), 0.0f, true);
    Home(TEXT("c6_pencil"), C6Page + FVector(6, -19, -0.4), 70.0f, false);
    Home(TEXT("c6_box"), C6Table + FVector(-28, -4, 76), 0.0f, false);
    Home(TEXT("c6_tariff"), C6Page + FVector(-4, 0, 0.6), 90.0f, false);

    ATNWKPlayerCharacter* Self = Player();
    if (!Self || !PlayerFigure) { return; }
    C6OwnEyes(Self);
    PlayerFigure->SetHands({}, {});
    // What the county gives him to wear, from the morning he walked to Dane, once there is art for it.
    if (TNWKArt::Figure(TEXT("AmosPrison")) && !LeadFigures.Contains(TEXT("amos_prison")))
    {
        UTNWKGreyboxFigure* Prison = NewObject<UTNWKGreyboxFigure>(Self);
        Prison->SetupAttachment(Self->GetRootComponent());
        Prison->SetRelativeLocation(LeadFigures[TEXT("amos")]->GetRelativeLocation());
        Prison->RegisterComponent();
        Prison->BuildPerson(FLinearColor(0.34f, 0.34f, 0.32f), false, false, 1.0f, TEXT("AmosPrison"));
        Prison->SetVisibility(false, true);
        LeadFigures.Add(TEXT("amos_prison"), Prison);
    }
    if (Lead == FName(TEXT("amos")))
    {
        const bool bPrison = IsDone(TEXT("C5_05")) && !IsDone(TEXT("C6_05")) && LeadFigures.Contains(TEXT("amos_prison"));
        UTNWKGreyboxFigure* Wear = LeadFigures[bPrison ? TEXT("amos_prison") : TEXT("amos")];
        if (Wear != PlayerFigure)
        {
            PlayerFigure->SetVisibility(false, true);
            PlayerFigure = Wear;
            PlayerFigure->SetVisibility(true, true);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C6_01 Put My Name There

void ATNWKOpeningDirector::BuildC6_01(FName Stage)
{
    const auto Shot = [this](const FVector& From, const FVector& At, float Fov) { return Do([this, From, At, Fov]() { C6Shot(Player(), C6Court + From, C6Court + At, Fov); }); };
    // Him in the stand; the room as he sees it; the bench; the public.
    const auto OnHim = [Shot]() { return Shot(FVector(-200, -98, 158), FVector(-282, 205, 124), 45.0f); };
    const auto OnRoom = [Shot]() { return Shot(FVector(-352, 300, 188), FVector(-62, -40, 112), 62.0f); };
    const auto OnJudge = [Shot]() { return Shot(FVector(-190, 40, 150), FVector(0, 392, 182), 40.0f); };
    const auto OnNell = [Shot]() { return Shot(FVector(-168, 30, 146), FVector(-118, -208, 112), 38.0f); };
    const auto Court = [this](bool bSworn)
    {
        StageMercy(true, true);
        SetSky(10, 30, ETNWKAtmosphereWeather::Overcast);
        ShowPerson(TEXT("judge"), C6JudgeSeat, -90.0f)->Sit(C6JudgeSeat, -90.0f, 92.0f);
        ShowPerson(TEXT("prosecutor"), C6Asking, 135.0f)->LookAt(Player());
        ShowPerson(TEXT("tanner"), C6Court, 90.0f)->Sit(C6CounselSeat + FVector(70, 0, 0), 110.0f);
        ShowPerson(TEXT("nell"), C6Court, 90.0f)->Sit(C6Court + FVector(-95, C6BenchY, 0), 98.0f);
        ShowPerson(TEXT("bertha"), C6Court, 90.0f)->Sit(C6Court + FVector(-205, C6BenchY, 0), 94.0f);
        ShowPerson(TEXT("pike"), C6Court, 90.0f)->Sit(C6Court + FVector(112, C6BenchY, 0), 104.0f);
        ShowPerson(TEXT("suit"), C6Court, 90.0f)->Sit(C6Court + FVector(330, -322, 0), 112.0f); // Meridian sends somebody to write it down.
        ShowPerson(TEXT("suit_2"), C6Court, 90.0f)->Sit(C6Court + FVector(398, -322, 0), 112.0f);
        ShowPerson(TEXT("dane"), C6Court + FVector(110, -402, 0), 100.0f)->LookAt(Player());
        if (bSworn)
        {
            ShowPerson(TEXT("clerk"), C6Court, -90.0f)->Sit(C6ClerkSeat, -100.0f);
            SeatPlayer(C6Stand, -72.0f, 50.0f);
            bCameraStale = true;
        }
        else
        {
            ShowPerson(TEXT("clerk"), C6Stand + FVector(92, -6, 0), 180.0f)->LookAt(Player());
            ShowThing(TEXT("c6_book"), true);
        }
    };

    if (Stage == TEXT("oath"))
    {
        Court(false);
        PlacePlayer(C6Court + FVector(148, -46, 0), 146.0f);
        Add(Do([this]() { Caption(LOCTEXT("CourtOpens", "[The county against Meridian. A stove ticks. Everybody Amos knows in this room is behind him.]"), 5.0f); }));
        Add(Say({ TEXT("c6_01_tanner_0010"), TEXT("c6_01_amos_0010"), TEXT("c6_01_clerk_0010") }));
        Add(Use(LOCTEXT("GoToStand", "Go up to the witness stand"), C6Stand + FVector(30, -20, 90), LOCTEXT("StepUp", "Step up"), 0.0f, 250.0f));
        Add(Do([this]()
        {
            StandPlayer(C6Stand, -20.0f);
            C6Rooted(Player());
        }));
        Add(OnHim());
        Add(Say({ TEXT("c6_01_clerk_0020") }));
        Add(C6Act(this, &Goal, LOCTEXT("TakeOath", "Take the oath"), LOCTEXT("HandOnBook", "Put your hand on the book"), 1.2f));
        Add(Do([this]()
        {
            PlayerFigure->SetHands({}, C6Stand + FVector(42, -8, 108));
            Sound->PlayAt(ETNWKSynthSound::Knock, C6Stand + FVector(42, -8, 100), 0.15f, 0.7f);
        }));
        Add(Say({ TEXT("c6_01_clerk_0030"), TEXT("c6_01_amos_0020") }));
        Add(Do([this]() { PlayerFigure->SetHands({}, {}); }));
        Add(OnJudge());
        Add(Say({ TEXT("c6_01_judge_0010") }));
        Add(Do([this]()
        {
            ShowThing(TEXT("c6_book"), false);
            Person(TEXT("clerk"))->Sit(C6ClerkSeat, -100.0f);
        }));
        Add(OnHim());
        Add(Say({ TEXT("c6_01_amos_0030") }));
        Add(OnJudge());
        Add(Say({ TEXT("c6_01_judge_0020") }));
        Add(OnHim());
        Add(C6Act(this, &Goal, FText(), LOCTEXT("SitInStand", "Sit down"), 0.0f));
        Add(Do([this]() { SeatPlayer(C6Stand, -72.0f, 50.0f); }));
        Add(Wait(1.0f));
    }
    else if (Stage == TEXT("testimony"))
    {
        if (CoverApi->IsCovered()) { Court(true); }
        const auto OnRoster = [Shot]() { return Shot(FVector(-279, 190, 150), FVector(-279, 162, 96), 56.0f); };
        Add(OnRoom());
        Add(Do([this]() { ShowThing(TEXT("c6_roster"), true); }));
        Add(Say({ TEXT("c6_01_prosecutor_0010") }));
        Add(OnRoster());
        Add(C6Act(this, &Goal, LOCTEXT("Testify", "Answer the questions"), LOCTEXT("ReadRoster", "Read the paper"), 1.6f));
        Add(Do([this]()
        {
            Sound->PlayAt(ETNWKSynthSound::Paper, C6Stand + FVector(0, -40, 100), 0.4f);
            Caption(LOCTEXT("RosterReads", "[East door: A. Rook. The R is made like a four.]"), 3.6f);
        }));
        Add(Wait(3.2f));
        Add(OnRoom());
        Add(Say({ TEXT("c6_01_prosecutor_0020") }));
        Add(OnHim());
        Add(Say({ TEXT("c6_01_amos_0040"), TEXT("c6_01_prosecutor_0030"), TEXT("c6_01_amos_0050") }));
        Add(OnNell()); // She said it to him first, across a table (C2_05).
        Add(Wait(2.2f));
        Add(OnRoom());
        Add(Say({ TEXT("c6_01_prosecutor_0040") }));
        Add(OnHim());
        Add(C6Act(this, &Goal, FText(), LOCTEXT("SayWho", "Say who gave the order"), 0.0f));
        Add(Say({ TEXT("c6_01_amos_0060"), TEXT("c6_01_prosecutor_0050"), TEXT("c6_01_amos_0070") }));
        Add(OnRoom());
        Add(Say({ TEXT("c6_01_prosecutor_0060") }));
        Add(OnHim());
        Add(Say({ TEXT("c6_01_amos_0080"), TEXT("c6_01_prosecutor_0070"), TEXT("c6_01_amos_0090") }));
    }
    else if (Stage == TEXT("the_door"))
    {
        if (CoverApi->IsCovered()) { Court(true); }
        const auto OnPlan = [Shot]() { return Shot(FVector(-345, 210, 160), FVector(-428, 66, 142), 48.0f); };
        const auto OnPage = [Shot]() { return Shot(FVector(-279, 190, 150), FVector(-279, 162, 96), 56.0f); };
        Add(OnRoom());
        Add(Say({ TEXT("c6_01_prosecutor_0080") }));
        Add(OnHim());
        Add(Choose({ LOCTEXT("SayPlain", "\"I did.\""), LOCTEXT("SayOrdered", "\"I was ordered to...\"") }, [this, OnHim, OnRoom, OnPlan, OnJudge, OnPage, Shot](int32 Option)
        {
            Commit(TEXT("c6_01.manner"), FTNWKChoiceValue::MakeString(Option == 0 ? TEXT("plain") : TEXT("excuses")));
            if (Option == 0) { Add(Say({ TEXT("c6_01_amos_0100") })); }
            else
            {
                Add(Say({ TEXT("c6_01_amos_0110") }));
                Add(Shot(FVector(60, 150, 150), FVector(275, -92, 112), 40.0f));
                Add(Say({ TEXT("c6_01_tanner_0020") }));
                Add(OnHim());
                Add(Wait(1.6f));
                Add(Say({ TEXT("c6_01_amos_0120") }));
            }
            Add(OnRoom());
            Add(Say({ TEXT("c6_01_prosecutor_0090") }));
            Add(OnPlan());
            Add(C6Act(this, &Goal, LOCTEXT("ShowDoor", "Show the court which door"), LOCTEXT("PointEast", "Point at the east door"), 1.0f));
            Add(Do([this]() { Caption(LOCTEXT("Points", "[He points. He doesn't have to look for it.]"), 3.0f); }));
            Add(Wait(1.6f));
            Add(OnJudge());
            Add(Say({ TEXT("c6_01_judge_0030") }));
            Add(OnRoom());
            Add(Say({ TEXT("c6_01_prosecutor_0100") }));
            Add(Shot(FVector(120, 60, 142), FVector(262, 262, 108), 44.0f));
            Add(Say({ TEXT("c6_01_clerk_0040") }));
            Add(OnHim());
            Add(Say({ TEXT("c6_01_amos_0130") }));
            Add(C6Act(this, &Goal, LOCTEXT("PutIn", "Put the door in the record"), LOCTEXT("SayMiddle", "Tell the clerk what to write"), 0.0f));
            Add(Say({ TEXT("c6_01_amos_0140"), TEXT("c6_01_prosecutor_0110"), TEXT("c6_01_amos_0150") }));

            // Nell has heard what she came to hear.
            Add(Shot(FVector(-385, 262, 196), FVector(-10, -330, 96), 56.0f));
            Add(Wait(1.0f));
            Add(Do([this]()
            {
                ATNWKGreyboxPerson* Nell = Person(TEXT("nell"));
                Nell->LookAt(nullptr);
                Nell->Place(C6Court + FVector(-90, -166, 0), 0.0f);
            }));
            Add(Wait(0.9f));
            Add(WaitFor(TEXT("nell"), C6Court + FVector(-4, -166, 0), 105.0f));
            Add(WaitFor(TEXT("nell"), C6Court + FVector(-4, -372, 0), 125.0f));
            Add(Slide(Thing(TEXT("c6_court_door")), FTransform(FRotator(0, 84, 0), C6Court + FVector(-42, -441, 0)), 0.7f));
            Add(WaitFor(TEXT("nell"), C6CourtDoor, 125.0f));
            Add(Do([this]() { Person(TEXT("nell"))->SetActorHiddenInGame(true); }));
            Add(Slide(Thing(TEXT("c6_court_door")), FTransform(FRotator(0, 0, 0), C6Court + FVector(-42, -441, 0)), 0.9f));
            Add(Do([this]()
            {
                Sound->PlayAt(ETNWKSynthSound::Knock, C6CourtDoor + FVector(0, 0, 100), 0.6f, 0.75f);
                Caption(LOCTEXT("DoorCloses", "[The door closes behind her.]"), 3.5f);
            }));
            Add(Wait(1.8f));
            Add(OnHim());
            Add(Say({ TEXT("c6_01_clerk_0050"), TEXT("c6_01_amos_0160") }));
            Add(Do([this]()
            {
                ShowThing(TEXT("c6_roster"), false);
                ShowThing(TEXT("c6_record"), true);
                Sound->PlayAt(ETNWKSynthSound::Paper, C6Stand + FVector(0, -40, 100), 0.4f);
            }));
            Add(OnPage());
            Add(C6Act(this, &Goal, LOCTEXT("SignRecord", "Put your name to it"), LOCTEXT("SignIt", "Sign the record"), 1.8f));
            Add(Do([this]() { ShowThing(TEXT("c6_name"), true); }));
            Add(C6Write(Thing(TEXT("c6_name")), MakeShared<int32>(0), []() { return LOCTEXT("HisName", "Amos Rook"); }, 6.0f));
            Add(Wait(1.6f));
            Add(OnJudge());
            Add(Say({ TEXT("c6_01_judge_0040") }));
            Add(Shot(FVector(-385, 262, 196), FVector(-10, -330, 96), 56.0f));
            Add(Do([this]() { Caption(LOCTEXT("HerPlace", "[Her place on the bench is empty.]"), 4.0f); }));
            Add(Wait(3.4f));
        }));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C6_02 The Price of a Place

void ATNWKOpeningDirector::BuildC6_02(FName Stage)
{
    const auto Shot = [this](const FVector& From, const FVector& At, float Fov) { return Do([this, From, At, Fov]() { C6Shot(Player(), C6Office + From, C6Office + At, Fov); }); };
    const auto OnCrane = [Shot]() { return Shot(FVector(-118, -92, 150), FVector(14, 138, 112), 48.0f); };
    const auto OnNell = [Shot]() { return Shot(FVector(-128, 238, 160), FVector(18, -32, 112), 48.0f); };
    const auto OnPike = [Shot]() { return Shot(FVector(-84, 60, 146), FVector(122, 4, 112), 44.0f); };
    const auto OnClause = [Shot]() { return Shot(FVector(-22, 8, 132), FVector(-22, 37, 77), 52.0f); };
    const auto Column = [](int32 Index) { return FName(*FString::Printf(TEXT("c6_column_%d"), Index)); };
    const auto Office = [this, Column](int32 Laid, bool bSeated)
    {
        StageMercy(true, true);
        SetSky(11, 0, ETNWKAtmosphereWeather::FairCumulus, 0.6f);
        ShowPerson(TEXT("crane"), C6Office, -90.0f)->Sit(C6Office + FVector(0, 138, 0), -90.0f);
        ShowPerson(TEXT("pike"), C6Office, 150.0f)->Sit(C6Office + FVector(124, 6, 0), 150.0f);
        for (int32 Index = 0; Index < Laid; ++Index) { ShowThing(Column(Index), true); }
        if (Laid > 0) { PlaceThing(TEXT("c6_papers"), C6Desk + FVector(58, 14, 76), 8.0f); }
        if (bSeated)
        {
            SeatPlayer(C6NellSeat, 88.0f);
            bCameraStale = true;
        }
    };

    if (Stage == TEXT("review"))
    {
        Office(0, false);
        PlacePlayer(C6Office + FVector(-40, -168, 0), 78.0f);
        Add(Do([this]() { Caption(LOCTEXT("WhoCrane", "[Albert Crane sells what Meridian can't keep. Mercy is on his list.]"), 5.0f); }));
        Add(Say({ TEXT("c6_02_crane_0010") }));
        const FText Lay = LOCTEXT("LayOut", "Lay out what Mercy has");
        Add(Use(Lay, C6Office + FVector(-225, -30, 95), LOCTEXT("TakeBox", "Take up the box of papers"), 0.0f, 210.0f));
        Add(TakeUp(Thing(TEXT("c6_papers")), FVector(44, 0, -14)));
        Add(Use(FText(), C6Desk + FVector(-10, -30, 90), LOCTEXT("SetBox", "Set it on the desk"), 0.0f, 210.0f));
        Add(PutDown(Thing(TEXT("c6_papers")), nullptr, C6Desk + FVector(58, 14, 76), 8.0f));
        Add(Say({ TEXT("c6_02_pike_0010") }));
        const auto LayDown = [this, Lay, Column](int32 Index, const FText& Verb)
        {
            Add(Use(Lay, C6Desk + FVector(-40 + 20 * Index, -34, 84), Verb, 0.0f, 230.0f));
            Add(Do([this, Column, Index]()
            {
                ShowThing(Column(Index), true);
                Sound->PlayAt(ETNWKSynthSound::Paper, C6Desk + FVector(0, 0, 80), 0.55f);
            }));
        };
        LayDown(0, LOCTEXT("LaySubs", "Lay down the subscriptions"));
        Add(Say({ TEXT("c6_02_nell_0010"), TEXT("c6_02_crane_0020"), TEXT("c6_02_nell_0020") }));
        LayDown(1, LOCTEXT("LayFreight", "Lay down Rosa's freight contracts"));
        Add(Say({ TEXT("c6_02_nell_0030") }));
        LayDown(2, LOCTEXT("LayReturned", "Lay down the receipts"));
        Add(Say({ FlagOf(TEXT("c1_01.wage_packets")) == TEXT("returned") ? TEXT("c6_02_nell_0040") : TEXT("c6_02_nell_0050") }));
        LayDown(3, LOCTEXT("LaySettlement", "Lay down the settlement"));
        Add(Say({ TEXT("c6_02_pike_0020") }));
    }
    else if (Stage == TEXT("negotiate"))
    {
        if (CoverApi->IsCovered())
        {
            Office(4, false);
            PlacePlayer(C6Office + FVector(-60, -120, 0), 80.0f);
        }
        const FString Town = C6TownWillBe(Story->GetJournalState()->World());
        Add(Use(LOCTEXT("SitToTalk", "Sit down and hear his price"), C6NellSeat + FVector(0, 0, 60), LOCTEXT("SitDesk", "Sit down"), 0.0f, 230.0f));
        Add(Do([this]() { SeatPlayer(C6NellSeat, 88.0f); }));
        Add(OnCrane());
        Add(Say({ TEXT("c6_02_crane_0030") }));
        Add(OnNell());
        Add(Say({ TEXT("c6_02_nell_0060") }));
        Add(OnCrane());
        Add(Say({ TEXT("c6_02_crane_0040") }));
        Add(OnPike());
        Add(Say({ TEXT("c6_02_pike_0030") }));
        Add(OnCrane());
        Add(Say({ TEXT("c6_02_crane_0050"), TEXT("c6_02_pike_0040"), TEXT("c6_02_crane_0060") }));
        Add(OnNell());
        Add(Say({ TEXT("c6_02_nell_0070") }));
        Add(Shot(FVector(-24, -14, 160), FVector(-24, 62, 78), 60.0f));
        Add(C6Act(this, &Goal, LOCTEXT("AddUp", "See what it comes to"), LOCTEXT("AddColumns", "Add up the columns"), 2.0f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Paper, C6Desk + FVector(0, 0, 80), 0.5f); }));
        Add(OnNell());
        Add(Say({ TEXT("c6_02_nell_0080") }));
        Add(OnCrane());
        Add(Say({ Town == TEXT("cooperative") ? TEXT("c6_02_crane_0070") : Town == TEXT("lease") ? TEXT("c6_02_crane_0080") : TEXT("c6_02_crane_0090") }));
        Add(Say({ TEXT("c6_02_crane_0100") }));
    }
    else if (Stage == TEXT("clause"))
    {
        if (CoverApi->IsCovered()) { Office(4, true); }
        const FString Town = C6TownWillBe(Story->GetJournalState()->World());
        Add(OnCrane());
        Add(Do([this]()
        {
            PlaceThing(TEXT("c6_clause"), C6Desk + FVector(6, 8, 81), 0.0f);
            Sound->PlayAt(ETNWKSynthSound::Paper, C6Desk + FVector(0, 0, 80), 0.6f);
        }));
        Add(Slide(Thing(TEXT("c6_clause")), FTransform(FRotator(0, 0, 0), C6Clause), 1.1f));
        Add(Say({ TEXT("c6_02_crane_0110") }));
        Add(OnClause());
        Add(C6Act(this, &Goal, LOCTEXT("ReadClause", "Read the clause"), LOCTEXT("ReadIt", "Read it"), 1.4f));
        Add(Say({ TEXT("c6_02_nell_0090") }));
        Add(OnCrane());
        Add(Say({ TEXT("c6_02_crane_0120") }));
        Add(OnPike());
        Add(Say({ TEXT("c6_02_pike_0050") }));
        Add(OnNell());
        Add(Wait(1.4f));
        Add(OnClause());
        Add(C6Act(this, &Goal, LOCTEXT("StrikeClause", "Strike the clause that leaves out the dead"), LOCTEXT("StrikeOut", "Strike it out"), 1.8f));
        Add(Do([this]()
        {
            PlaceThing(TEXT("c6_strike"), C6Clause + FVector(11.9, 0, 0.6));
            Thing(TEXT("c6_strike"))->SetActorScale3D(FVector(0.03, 1, 1));
            Sound->PlayAt(ETNWKSynthSound::Scrape, C6Clause, 0.12f, 1.7f);
        }));
        Add(Slide(Thing(TEXT("c6_strike")), FTransform(FRotator(0, 0, 0), C6Clause + FVector(11.9, 0, 0.6)), 1.1f));
        Add(Wait(0.6f));
        Add(OnNell());
        Add(Say({ TEXT("c6_02_nell_0100") }));
        Add(OnPike());
        Add(Say({ TEXT("c6_02_pike_0060") }));
        Add(OnClause());
        Add(C6Act(this, &Goal, LOCTEXT("InitialIt", "Put your initials by it"), LOCTEXT("WriteND", "Write N. D."), 1.0f));
        Add(Do([this]() { PlaceThing(TEXT("c6_initials"), C6Clause + FVector(0, 0, 0.6)); }));
        Add(Wait(1.6f));
        Add(OnCrane());
        if (Town == TEXT("cooperative"))
        {
            Add(Say({ TEXT("c6_02_crane_0130") }));
            Add(OnNell());
            Add(C6Act(this, &Goal, LOCTEXT("SignFor", "Mercy will belong to the people who live there"), LOCTEXT("SignCoop", "Sign for the cooperative"), 1.6f));
        }
        else if (Town == TEXT("lease"))
        {
            Add(Say({ TEXT("c6_02_crane_0140") }));
            Add(OnNell());
            Add(Say({ TEXT("c6_02_nell_0110") }));
            Add(C6Act(this, &Goal, LOCTEXT("SignLeaseFor", "Ten years, and a payment every quarter"), LOCTEXT("SignLease", "Sign the lease"), 1.6f));
        }
        else
        {
            Add(Say({ TEXT("c6_02_crane_0150") }));
            Add(OnNell());
            Add(Say({ TEXT("c6_02_nell_0120") }));
            Add(C6Act(this, &Goal, LOCTEXT("LeaveIt", "Mercy goes to somebody else"), LOCTEXT("TakePapers", "Gather up the papers"), 1.6f));
        }
        Add(Do([this, Town]()
        {
            Sound->PlayAt(ETNWKSynthSound::Paper, C6Desk + FVector(0, 0, 80), 0.6f);
            Caption(Town == TEXT("cooperative") ? LOCTEXT("TownBought", "[Mercy is bought. Everybody who lives there signs. Her name goes on where there is room.]")
                : Town == TEXT("lease") ? LOCTEXT("TownLeased", "[Mercy is held, on ten years' payments.]")
                : LOCTEXT("TownLost", "[Mercy is lost. The table, the press and the people were never on his list.]"), 5.0f);
        }));
        Add(Wait(3.0f));
        Add(OnPike());
        Add(Say({ TEXT("c6_02_pike_0070") }));
        Add(OnNell());
        Add(Say({ TEXT("c6_02_nell_0130") }));
        Add(Wait(1.4f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C6_03 A Sentence Is Not an Answer

void ATNWKOpeningDirector::BuildC6_03(FName Stage)
{
    const FVector Town = FTNWKOpeningPlaces::CountySeat;
    const auto Shot = [this](const FVector& From, const FVector& At, float Fov) { return Do([this, From, At, Fov]() { C6Shot(Player(), C6Court + From, C6Court + At, Fov); }); };
    const auto Court = [this]()
    {
        StageMercy(true, true);
        SetSky(9, 30, ETNWKAtmosphereWeather::Overcast);
        ShowPerson(TEXT("judge"), C6JudgeSeat, -90.0f)->Sit(C6JudgeSeat, -90.0f, 92.0f);
        ShowPerson(TEXT("clerk"), C6Court, -90.0f)->Sit(C6ClerkSeat, -100.0f);
    };

    if (Stage == TEXT("sentence"))
    {
        const auto OnBench = [Shot]() { return Shot(FVector(176, -70, 150), FVector(0, 392, 176), 38.0f); };
        const auto OnTable = [Shot]() { return Shot(FVector(70, 212, 158), FVector(232, -92, 118), 45.0f); };
        Court();
        ShowPerson(TEXT("tanner"), C6Court, 90.0f)->Sit(C6CounselSeat + FVector(70, 0, 0), 114.0f);
        ShowPerson(TEXT("dane"), C6Court + FVector(142, -82, 0), 100.0f);
        ShowPerson(TEXT("prosecutor"), C6Court + FVector(-120, 0, 0), 80.0f);
        ShowPerson(TEXT("nell"), C6Court, 90.0f)->Sit(C6Court + FVector(110, C6BenchY, 0), 92.0f);
        ShowPerson(TEXT("bertha"), C6Court, 90.0f)->Sit(C6Court + FVector(188, C6BenchY, 0), 94.0f);
        ShowPerson(TEXT("pike"), C6Court, 90.0f)->Sit(C6Court + FVector(330, C6BenchY, 0), 104.0f);
        SeatPlayer(C6CounselSeat, 112.0f);
        bCameraStale = true;

        Add(OnBench());
        Add(Say({ TEXT("c6_03_judge_0010") }));
        Add(OnTable());
        Add(C6Act(this, &Goal, LOCTEXT("HearIt", "Hear the sentence"), LOCTEXT("StandUp", "Stand up"), 0.0f));
        Add(Do([this]()
        {
            StandPlayer(C6CounselSeat + FVector(0, 6, 0), 112.0f);
            C6Rooted(Player());
        }));
        Add(Wait(1.0f));
        Add(OnBench());
        Add(Say({ TEXT("c6_03_judge_0020") }));
        Add(OnTable());
        Add(Wait(2.4f));
        Add(OnBench());
        Add(Say({ TEXT("c6_03_judge_0030") }));
        Add(OnTable());
        Add(Say({ TEXT("c6_03_amos_0010"), TEXT("c6_03_tanner_0010"), TEXT("c6_03_amos_0020"), TEXT("c6_03_dane_0010") }));
        Add(C6Act(this, &Goal, LOCTEXT("GoWithDane", "Go with the sheriff"), LOCTEXT("HoldOut", "Hold out your hands"), 1.0f));
        Add(Do([this]()
        {
            const FTransform At = Player()->GetActorTransform();
            PlayerFigure->SetHands(At.TransformPosition(FVector(34, -7, 14)), At.TransformPosition(FVector(34, 7, 14)));
            Sound->PlayAt(ETNWKSynthSound::Click, C6CounselSeat + FVector(0, 0, 100), 0.5f, 0.8f);
        }));
        Add(Wait(0.8f));
        Add(Say({ TEXT("c6_03_dane_0020"), TEXT("c6_03_amos_0030") }));

        Add(Cover(C6Card(ETNWKCoverCardKind::Dated, LOCTEXT("HarkerCard", "Gideon Harker"), LOCTEXT("HarkerLine", "The same room, a week later")), [this, Court]()
        {
            Court();
            ShowPerson(TEXT("harker"), C6CounselSeat + FVector(0, 4, 0), 112.0f);
            ShowPerson(TEXT("suit"), C6Court, 90.0f)->Sit(C6CounselSeat + FVector(70, 0, 0), 114.0f);
            ShowPerson(TEXT("dane"), C6Court, 90.0f)->Sit(C6Court + FVector(-190, C6BenchY, 0), 78.0f);
            ShowPerson(TEXT("bertha"), C6Court, 90.0f)->Sit(C6Court + FVector(188, C6BenchY, 0), 96.0f);
            SeatPlayer(C6Court + FVector(-102, C6BenchY, 0), 70.0f);
            bCameraStale = true;
            C6Shot(Player(), C6Court + FVector(-34, 214, 158), C6Court + FVector(205, -80, 122), 46.0f);
        }));
        Add(Wait(0.8f));
        Add(Say({ TEXT("c6_03_judge_0040"), TEXT("c6_03_harker_0010") }));
        Add(Do([this]()
        {
            ATNWKGreyboxPerson* Harker = Person(TEXT("harker"));
            Harker->LookAt(nullptr);
            Harker->Place(C6Court + FVector(60, -70, 0), 180.0f);
            C6Shot(Player(), C6Court + FVector(-312, -34, 164), C6Court + FVector(-72, -184, 118), 58.0f);
        }));
        Add(WaitFor(TEXT("harker"), C6Court + FVector(-14, -146, 0), 120.0f));
        Add(Do([this]() { Person(TEXT("harker"))->LookAt(Player()); }));
        Add(Wait(0.8f));
        Add(Say({ TEXT("c6_03_harker_0020") }));
        Add(C6Act(this, &Goal, LOCTEXT("AnswerHarker", "Answer him, or let him go by"), LOCTEXT("SayNo", "Say no"), 0.0f));
        Add(Say({ TEXT("c6_03_amos_0040") }));
        Add(Do([this]() { Person(TEXT("harker"))->LookAt(nullptr); }));
        Add(WaitFor(TEXT("harker"), C6Court + FVector(-4, -372, 0), 130.0f));
        Add(Wait(0.6f));
    }
    else if (Stage == TEXT("outside"))
    {
        const auto Steps_ = [this, Town]()
        {
            StageMercy(true, true);
            SetTime(14, 30);
            PlaceHorse(Town + FVector(900, 200, 0), 90.0f);
            PlacePlayer(Town + FVector(-190, 3560, 0), 44.0f);
            ShowPerson(TEXT("dane"), Town + FVector(-300, 3600, 0), 20.0f);
            ShowPerson(TEXT("bertha"), Town + FVector(20, 3900, 0), -10.0f)->LookAt(Person(TEXT("nell")));
            ShowPerson(TEXT("nell"), Town + FVector(150, 3896, 0), 180.0f)->LookAt(Person(TEXT("bertha")));
            ShowPerson(TEXT("pike"), Town + FVector(92, 3972, 0), -100.0f)->LookAt(Person(TEXT("bertha")));
            C6Shot(Player(), Town + FVector(70, 3620, 168), Town + FVector(86, 3900, 122), 50.0f);
        };
        if (CoverApi->IsCovered()) { Steps_(); }
        else { Add(Cover(C6Card(ETNWKCoverCardKind::Dated, LOCTEXT("StepsCard", "The courthouse steps"), LOCTEXT("StepsLine", "The same afternoon. Dane is walking Amos back to the jail")), Steps_)); }
        Add(Say({ TEXT("c6_03_bertha_0010"), TEXT("c6_03_nell_0010"), TEXT("c6_03_pike_0010"), TEXT("c6_03_nell_0020") }));
        Add(Do([this, Town]()
        {
            C6Shot(Player(), Town + FVector(60, 3800, 160), Town + FVector(-215, 3575, 126), 46.0f); // He has heard all of it.
            for (const TCHAR* Each : { TEXT("bertha"), TEXT("nell"), TEXT("pike"), TEXT("dane") }) { Person(Each)->LookAt(Player()); }
        }));
        Add(Wait(2.2f));
        Add(Do([this]()
        {
            C6OwnEyes(Player());
            FaceCamera();
            Caption(LOCTEXT("BerthaSees", "[Bertha Kells has seen him. She waits.]"), 3.5f);
        }));
        Add(UseOn(LOCTEXT("ToBertha", "Go to Bertha Kells"), Person(TEXT("bertha")), FVector(0, 0, 100), LOCTEXT("SayName", "Say her husband's name"), 240.0f, 125.0));
        /** Across one's shoulder at the other's face, wherever the two of them have come to stand. */
        const auto Across = [this](bool bAtHer)
        {
            return Do([this, bAtHer]()
            {
                C6Rooted(Player());
                const FVector Her = Person(TEXT("bertha"))->GetActorLocation() + FVector(0, 0, 146);
                const FVector Him = Player()->GetActorLocation() + FVector(0, 0, 66);
                Player()->SetActorRotation(FRotator(0, (Her - Him).Rotation().Yaw, 0));
                const FVector Way = ((bAtHer ? Her - Him : Him - Her) * FVector(1, 1, 0)).GetSafeNormal();
                const FVector Aside = FVector(-Way.Y, Way.X, 0) * (bAtHer ? 44.0 : -78.0);
                C6Shot(Player(), (bAtHer ? Him - Way * 42.0 : Her - Way * 96.0) + Aside + FVector(0, 0, 6), (bAtHer ? Her : Him) - FVector(0, 0, 10), bAtHer ? 40.0f : 44.0f);
            });
        };
        Add(Across(false));
        Add(Say({ TEXT("c6_03_amos_0050") }));
        Add(Wait(0.8f));
        Add(Across(true));
        Add(Wait(1.0f));
        Add(Say({ TEXT("c6_03_bertha_0020") }));
        Add(Wait(1.6f));
        Add(Do([this]()
        {
            C6OwnEyes(Player());
            StandPlayer(Player()->GetActorLocation() - FVector(0, 0, Player()->GetSimpleCollisionHalfHeight()), static_cast<float>(Player()->GetActorRotation().Yaw));
            FaceCamera();
        }));
        Add(Do([this, Town]() { Person(TEXT("dane"))->WalkTo(Town + FVector(-270, 3330, 0), 150.0f); }));
        Add(Say({ TEXT("c6_03_dane_0030") }));
        Add(GoTo(LOCTEXT("WalkJail", "Walk on to the jail with the sheriff"), Town + FVector(-200, 3240, 0), 170.0f));
        Add(Wait(0.6f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C6_04 The Things He Can Give Back

void ATNWKOpeningDirector::BuildC6_04(FName Stage)
{
    const auto Shot = [this](const FVector& From, const FVector& At, float Fov) { return Do([this, From, At, Fov]() { C6Shot(Player(), C6Cell + From, C6Cell + At, Fov); }); };
    const auto OnHim = [Shot]() { return Shot(FVector(-142, -150, 158), FVector(132, 40, 108), 46.0f); };
    const auto OnDoor = [Shot]() { return Shot(FVector(168, 104, 146), FVector(44, -138, 132), 46.0f); };
    const auto OnGuest = [Shot]() { return Shot(FVector(188, -62, 142), FVector(-48, 42, 108), 46.0f); };
    const auto OnPage = [Shot]() { return Shot(FVector(122, 42, 137), FVector(81, 42, 77), 48.0f); };
    const bool bReturned = FlagOf(TEXT("c1_01.wage_packets")) == TEXT("returned");
    // The cell in its month: 0 May, 1 June, 2 July.
    const auto Cell = [this](int32 Month)
    {
        StageMercy(true, true);
        SetSky(Month == 0 ? 9 : Month == 1 ? 11 : 15, 0, Month == 0 ? ETNWKAtmosphereWeather::Overcast : ETNWKAtmosphereWeather::FairCumulus);
        ShowThing(*FString::Printf(TEXT("c6_sun_%d"), Month), true);
        ShowThing(TEXT("c6_blanket"), Month < 2);
        if (UPointLightComponent* Day = Thing(TEXT("c6_cell"))->FindComponentByClass<UPointLightComponent>())
        {
            Day->SetIntensity(Month == 0 ? 5200.0f : Month == 1 ? 7000.0f : 8600.0f);
            Day->SetLightColor(Month == 0 ? FLinearColor(0.86f, 0.93f, 1.0f) : Month == 1 ? FLinearColor(0.96f, 0.97f, 0.96f) : FLinearColor(1.0f, 0.95f, 0.84f));
        }
        if (Month > 0)
        {
            PlaceThing(TEXT("c6_tariff"), C6Cell + FVector(206.5, -66, 152), 90.0f); // Rosa's sheet, pinned up since June.
            Thing(TEXT("c6_tariff"))->SetActorRotation(C6Pinned());
            ShowThing(TEXT("c6_tariff"), Month == 2);
        }
    };
    const TSharedRef<int32> Row = MakeShared<int32>(0);
    const auto Written = [this, Row](const FText& Words) // One after another down the page.
    {
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Scrape, C6Page, 0.08f, 2.2f); }));
        Add(C6Write(Thing(TEXT("c6_page")), Row, [Words]() { return Words; }));
    };
    const auto Quote = [this](const FText& Words, float Seconds) { return Do([this, Words, Seconds]() { Caption(Words, Seconds); }); };

    if (Stage == TEXT("instructions"))
    {
        Cell(0);
        ShowThing(TEXT("c6_page"), true);
        ShowThing(TEXT("c6_pencil"), true);
        ShowPerson(TEXT("dane"), C6DaneAt, 130.0f)->LookAt(Player());
        PlacePlayer(C6Cell + FVector(-46, -56, 0), -20.0f);
        Add(Say({ TEXT("c6_04_dane_0010"), TEXT("c6_04_amos_0010") }));
        Add(Use(LOCTEXT("SitWrite", "Sit at the table and write down what has to go back"), C6HisSeat + FVector(0, 0, 60), LOCTEXT("SitTable", "Sit down"), 0.0f, 250.0f));
        Add(Do([this]() { SeatPlayer(C6HisSeat, 180.0f); }));
        Add(OnPage());
        const FText Write = LOCTEXT("WriteBack", "Write down what has to go back");
        Add(C6Act(this, &Goal, Write, LOCTEXT("WriteTin", "Write about the tin"), 1.6f));
        Written(LOCTEXT("TinReads", "A TIN. Third board from the stove, the bunkhouse at Mercy. Not mine."));
        Add(Wait(1.4f));
        Add(OnDoor());
        Add(Say({ TEXT("c6_04_dane_0020") }));
        Add(OnHim());
        Add(Say({ TEXT("c6_04_amos_0020") }));
        Add(OnPage());
        Add(C6Act(this, &Goal, Write, LOCTEXT("WriteShack", "Write about the line shack"), 1.6f));
        Written(LOCTEXT("ShackReads", "A LINE SHACK past Hollow Pass. Look for initials. Ask who it bilongs to. Who each belongs. Belonges."));
        Add(Wait(1.6f));
        Add(OnHim());
        Add(Say({ TEXT("c6_04_amos_0030") }));
        Add(OnDoor());
        Add(Say({ TEXT("c6_04_dane_0030") }));
        Add(OnHim());
        Add(Say({ TEXT("c6_04_amos_0040") }));
        Add(Say({ bReturned ? TEXT("c6_04_amos_0050") : TEXT("c6_04_amos_0060") }));
        Add(OnPage());
        Add(C6Act(this, &Goal, Write, bReturned ? LOCTEXT("WriteWagesBack", "Write that the wages went back") : LOCTEXT("WriteWages", "Write down the wages"), 1.6f));
        Written(bReturned ? LOCTEXT("WagesBackReads", "WAGES. Gone back. Paid.") : LOCTEXT("WagesReads", "WAGES. 41 dollars, named. The names are in Bea's book."));
        Add(Wait(1.2f));
        Add(OnHim());
        Add(Say({ TEXT("c6_04_amos_0070") }));
        Add(OnPage());
        Add(C6Act(this, &Goal, Write, LOCTEXT("WriteGuard", "Write about the guard"), 1.6f));
        Written(LOCTEXT("GuardReads", "A GUARD, hurt before this. Find the doctor. Pay him what it cost."));
        Add(Wait(1.2f));
        Add(OnDoor());
        Add(Say({ TEXT("c6_04_dane_0040") }));
        Add(OnHim());
        Add(Say({ TEXT("c6_04_amos_0080") }));
        Add(OnPage());
        Add(C6Act(this, &Goal, LOCTEXT("SignInstructions", "Sign it, for Harriet Pike"), LOCTEXT("SignName", "Sign it"), 1.2f));
        Written(LOCTEXT("SignedReads", "A. Rook"));
        Add(Wait(1.6f));
    }
    else if (Stage == TEXT("rosa"))
    {
        const auto June = [this, Cell]()
        {
            Cell(1);
            ShowPerson(TEXT("rosa"), C6Cell + FVector(-10, -120, 0), 60.0f)->LookAt(Player());
            PlacePlayer(C6Cell + FVector(96, -58, 0), 200.0f);
        };
        if (CoverApi->IsCovered()) { June(); }
        else { Add(Cover(C6Card(ETNWKCoverCardKind::TimePasses, LOCTEXT("JuneCard", "June 1904"), LOCTEXT("JuneLine", "The court would not review the sentence")), June)); }
        Add(Do([this]() { Caption(LOCTEXT("RosaComes", "[Rosa has come. She has ten minutes and one chair short.]"), 4.0f); }));
        const FText Seat = LOCTEXT("SeatRosa", "Give Rosa somewhere to sit");
        Add(Use(Seat, C6SpareChair + FVector(0, 0, 50), LOCTEXT("TakeChair", "Take the other chair"), 0.0f, 210.0f));
        Add(TakeUp(Thing(TEXT("c6_her_chair")), FVector(46, 0, -46)));
        Add(Use(Seat, C6HerSeat + FVector(10, -46, 50), LOCTEXT("PutChair", "Set it at the table"), 0.0f, 210.0f));
        Add(PutDown(Thing(TEXT("c6_her_chair")), nullptr, C6HerSeat, 90.0f));
        Add(Do([this]()
        {
            Sound->PlayAt(ETNWKSynthSound::Knock, C6HerSeat, 0.4f, 0.9f);
            Person(TEXT("rosa"))->Sit(C6HerSeat, 0.0f);
        }));
        Add(Use(LOCTEXT("WaterRosa", "Pour her some water"), C6Table + FVector(-8, 0, 90), LOCTEXT("PourWater", "Pour"), 1.0f, 230.0f));
        Add(Do([this]()
        {
            Sound->PlayAt(ETNWKSynthSound::Pour, C6Table + FVector(0, 0, 90), 0.35f);
            PlaceThing(TEXT("c6_water"), C6Table + FVector(-42, -12, 76));
        }));
        Add(Use(LOCTEXT("SitRosa", "Sit down with Rosa"), C6HisSeat + FVector(0, 0, 60), LOCTEXT("SitTable", "Sit down"), 0.0f, 250.0f));
        Add(Do([this]() { SeatPlayer(C6HisSeat, 180.0f); }));
        Add(OnGuest());
        Add(Say({ TEXT("c6_04_rosa_0010") }));
        Add(OnHim());
        Add(Say({ TEXT("c6_04_amos_0090"), TEXT("c6_04_rosa_0020"), TEXT("c6_04_amos_0100") }));
        Add(OnGuest());
        Add(Say({ TEXT("c6_04_rosa_0030") }));
        Add(OnHim());
        Add(Quote(LOCTEXT("HeLaughs", "[He laughs. It surprises both of them.]"), 3.0f));
        Add(Wait(2.4f));
        Add(OnGuest());
        Add(Do([this]()
        {
            PlaceThing(TEXT("c6_tariff"), C6Page + FVector(-4, 0, 0.6), 90.0f);
            Sound->PlayAt(ETNWKSynthSound::Paper, C6Page, 0.5f);
        }));
        Add(Say({ TEXT("c6_04_rosa_0040") }));
        Add(OnPage());
        Add(C6Act(this, &Goal, LOCTEXT("ReadTariff", "Read the bottom line"), LOCTEXT("ReadSheet", "Read it"), 1.2f));
        Add(OnHim());
        Add(Say({ TEXT("c6_04_amos_0110") }));
        Add(OnGuest());
        Add(Say({ TEXT("c6_04_rosa_0050") }));
        Add(Do([this]()
        {
            C6OwnEyes(Player());
            StandPlayer(C6Cell + FVector(140, -36, 0), 0.0f);
            FaceCamera();
            Person(TEXT("rosa"))->Place(C6Cell + FVector(-66, -46, 0), 0.0f);
            Person(TEXT("rosa"))->LookAt(Player());
        }));
        Add(Use(LOCTEXT("PinTariff", "Put it up where you can see it"), C6Cell + FVector(200, -66, 144), LOCTEXT("PinIt", "Pin it to the wall"), 0.8f, 220.0f));
        Add(Do([this]()
        {
            PlaceThing(TEXT("c6_tariff"), C6Cell + FVector(206.5, -66, 152));
            Thing(TEXT("c6_tariff"))->SetActorRotation(C6Pinned());
            Sound->PlayAt(ETNWKSynthSound::Knock, C6Cell + FVector(200, -66, 152), 0.3f, 1.4f);
            C6Rooted(Player());
        }));
        const auto OnBoth = [Shot]() { return Shot(FVector(-150, 150, 160), FVector(48, -52, 124), 60.0f); };
        const auto OnRosa = [Shot]() { return Shot(FVector(120, 40, 156), FVector(-66, -48, 132), 48.0f); };
        Add(Do([this]() { Player()->SetActorRotation(FRotator(0, 183, 0)); }));
        Add(OnRosa());
        Add(Say({ TEXT("c6_04_rosa_0060") }));
        Add(OnBoth());
        Add(Say({ TEXT("c6_04_amos_0120") }));
        Add(OnRosa());
        Add(Say({ TEXT("c6_04_rosa_0070") }));
        Add(OnBoth());
        Add(C6Act(this, &Goal, LOCTEXT("SayGoodbye", "Say goodbye to Rosa"), LOCTEXT("SayRoad", "Tell her which road to take"), 0.0f));
        Add(Say({ TEXT("c6_04_amos_0130") }));
        Add(OnRosa());
        Add(Wait(1.2f));
        Add(Say({ TEXT("c6_04_rosa_0080") }));
        Add(Wait(1.0f));
        Add(Do([this]() { Person(TEXT("rosa"))->LookAt(nullptr); }));
        Add(Shot(FVector(-152, 154, 168), FVector(4, -130, 112), 60.0f));
        Add(Slide(Thing(TEXT("c6_cell_door")), FTransform(FRotator(0, 80, 0), C6Cell + FVector(-50, -174, 0)), 0.8f));
        Add(WaitFor(TEXT("rosa"), C6CellDoor, 120.0f));
        Add(Do([this]() { Person(TEXT("rosa"))->SetActorHiddenInGame(true); }));
        Add(Slide(Thing(TEXT("c6_cell_door")), FTransform(FRotator(0, 0, 0), C6Cell + FVector(-50, -174, 0)), 0.9f));
        Add(Do([this]()
        {
            Sound->PlayAt(ETNWKSynthSound::Knock, C6CellDoor + FVector(0, 0, 100), 0.6f, 1.2f);
            Caption(LOCTEXT("WagonGoes", "[Outside, a wagon pulls away. It takes the south road.]"), 4.5f);
        }));
        Add(Shot(FVector(-160, 110, 158), FVector(140, -40, 134), 42.0f));
        Add(Wait(4.0f));
    }
    else if (Stage == TEXT("belongings"))
    {
        const FVector Box = C6Table + FVector(-28, -4, 76);
        const auto July = [this, Cell]()
        {
            Cell(2);
            PlaceThing(TEXT("c6_coat"), C6Cell + FVector(-158, -36, 50), 84.0f);
            PlaceThing(TEXT("c6_cup"), C6Cell + FVector(-150, 28, 50), 20.0f);
            PlaceThing(TEXT("c6_rule"), C6Cell + FVector(-150, 88, 50), 70.0f);
            ShowThing(TEXT("c6_pencil"), true);
            ShowThing(TEXT("c6_box"), true);
            ShowPerson(TEXT("dane"), C6DaneAt, 130.0f)->LookAt(Player());
            PlacePlayer(C6Cell + FVector(-34, -78, 0), 140.0f);
        };
        if (CoverApi->IsCovered()) { July(); }
        else { Add(Cover(C6Card(ETNWKCoverCardKind::TimePasses, LOCTEXT("JulyCard", "July 1904"), LOCTEXT("JulyLine", "The plea for clemency was refused")), July)); }
        const auto OnTwo = [Shot]() { return Shot(FVector(176, 146, 164), FVector(-6, -76, 112), 62.0f); };
        Add(OnTwo());
        Add(Say({ TEXT("c6_04_dane_0050") }));
        Add(Do([this]() { C6OwnEyes(Player()); FaceCamera(); }));

        // In any order: take a thing up, say whose it is, put it in the box.
        struct FHis { const TCHAR* Id; FText Take; FText Put; FName Said; FVector In; };
        const TSharedRef<TArray<FHis>> His = MakeShared<TArray<FHis>>(TArray<FHis>{
            { TEXT("c6_coat"), LOCTEXT("TakeCoat", "Take the coat"), LOCTEXT("TagCoat", "Tag it for Rosa"), TEXT("c6_04_amos_0140"), FVector(0, 0, 8) },
            { TEXT("c6_cup"), LOCTEXT("TakeCup", "Take the cup"), LOCTEXT("TagCup", "Tag it for Nell"), TEXT("c6_04_amos_0150"), FVector(-12, 8, 20) },
            { TEXT("c6_rule"), LOCTEXT("TakeRule", "Take the rule"), LOCTEXT("TagRule", "Tag it for Nell"), TEXT("c6_04_amos_0160"), FVector(8, -8, 21) } });
        const TSharedRef<TFunction<void()>> Next = MakeShared<TFunction<void()>>();
        const TWeakPtr<TFunction<void()>> Again = Next; // The steps hold it; it must not hold itself.
        *Next = [this, His, Again, Box, OnTwo]()
        {
            const TSharedPtr<TFunction<void()>> Self = Again.Pin();
            if (His->IsEmpty())
            {
                Add(OnTwo());
                Add(Say({ TEXT("c6_04_dane_0060"), TEXT("c6_04_amos_0170") }));
                Add(Do([this]() { C6OwnEyes(Player()); }));
                Add(Use(LOCTEXT("GiveBox", "Give the sheriff the box"), Box + FVector(0, 0, 12), LOCTEXT("LiftBox", "Lift the box"), 0.0f, 230.0f));
                Add(TakeUp(Thing(TEXT("c6_box")), FVector(44, 0, -14)));
                Add(UseOn(FText(), Person(TEXT("dane")), FVector(0, 0, 100), LOCTEXT("HandOver", "Hand it over"), 240.0f, 125.0));
                Add(Do([this]()
                {
                    bCarrying = false;
                    ATNWKGreyboxSet* Things_ = Thing(TEXT("c6_box"));
                    Things_->AttachToActor(Person(TEXT("dane")), FAttachmentTransformRules::KeepWorldTransform);
                    Things_->SetActorRelativeLocation(FVector(38, 0, 84));
                    Things_->SetActorRelativeRotation(FRotator(0, 90, 0));
                    Person(TEXT("dane"))->GetFigure()->SetPose(ETNWKGreyPose::Carry);
                    Caption(LOCTEXT("AllHis", "[It isn't a heavy box.]"), 3.0f);
                }));
                Add(Wait(2.4f));
                return;
            }
            TArray<FTNWKOpeningTarget> Targets;
            for (const FHis& Each : *His)
            {
                FTNWKOpeningTarget& Target = Targets.AddDefaulted_GetRef();
                Target.Location = Thing(Each.Id)->GetActorLocation() + FVector(0, 0, 14);
                Target.Verb = Each.Take;
                Target.Range = 330.0f;
                Target.ArrowAbove = 34.0;
            }
            Add(UseOneOf(LOCTEXT("PackHis", "Say whose each thing is, and put it in the box"), Targets, [this, His, Self, Box](int32 Option)
            {
                const FHis Taken = (*His)[Option];
                His->RemoveAt(Option);
                Add(TakeUp(Thing(Taken.Id), FVector(42, 0, -4)));
                Add(Use(FText(), Box + FVector(0, 0, 24), Taken.Put, 0.0f, 250.0f));
                Add(PutDown(Thing(Taken.Id), Thing(TEXT("c6_box")), Taken.In, 12.0f));
                Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Knock, C6Table + FVector(0, 0, 80), 0.25f, 1.1f); }));
                Add(Say({ Taken.Said }));
                Add(Do([Self]() { if (Self) { (*Self)(); } }));
            }));
        };
        Add(Do([Next]() { (*Next)(); }));
    }
    else if (Stage == TEXT("letter"))
    {
        if (CoverApi->IsCovered())
        {
            Cell(2);
            ShowThing(TEXT("c6_pencil"), true);
            ShowPerson(TEXT("dane"), C6DaneAt, 130.0f);
            PlacePlayer(C6Cell + FVector(20, -70, 0), 60.0f);
        }
        else
        {
            Add(Do([this]() { Person(TEXT("dane"))->LookAt(nullptr); }));
            Add(Slide(Thing(TEXT("c6_cell_door")), FTransform(FRotator(0, 80, 0), C6Cell + FVector(-50, -174, 0)), 0.7f));
            Add(WaitFor(TEXT("dane"), C6CellDoor, 120.0f, 6.0f));
        }
        Add(Do([this]()
        {
            Person(TEXT("dane"))->SetActorHiddenInGame(true);
            ShowThing(TEXT("c6_box"), false);
            for (const TCHAR* Id : { TEXT("c6_coat"), TEXT("c6_cup"), TEXT("c6_rule") }) { ShowThing(Id, false); }
            C6WipePage(Thing(TEXT("c6_page")));
            ShowThing(TEXT("c6_page"), true);
            Sound->PlayAt(ETNWKSynthSound::Knock, C6CellDoor + FVector(0, 0, 100), 0.5f, 1.2f);
        }));
        Add(Slide(Thing(TEXT("c6_cell_door")), FTransform(FRotator(0, 0, 0), C6Cell + FVector(-50, -174, 0)), 0.6f));
        Add(Use(LOCTEXT("SitLetter", "Sit down and write to Nell"), C6HisSeat + FVector(0, 0, 60), LOCTEXT("SitTable", "Sit down"), 0.0f, 250.0f));
        Add(Do([this]() { SeatPlayer(C6HisSeat, 180.0f); }));
        Add(OnPage());

        // Only what is true, and only what happened in this game. Nothing here asks her for anything.
        const TSharedRef<TArray<FText>> Letter = MakeShared<TArray<FText>>();
        const FText First = LOCTEXT("LetterFirst", "Nell. I barred the door, and I knew who was behind it.");
        const FText Last = LOCTEXT("LetterLast", "You don't owe me a name, a visit or an answer. Live where you want and print what's true. A.");
        const FText WriteIt = LOCTEXT("WriteLetter", "Write to Nell. Put down only what is true");
        const auto Pick = [this, Letter, Row](const FText& One, const FText& Other)
        {
            Add(Choose({ One, Other }, [Letter, One, Other](int32 Option) { Letter->Add(Option == 0 ? One : Other); }));
            Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Scrape, C6Page, 0.08f, 2.2f); }));
            Add(C6Write(Thing(TEXT("c6_page")), Row, [Letter]() { return Letter->Last(); }));
            Add(Wait(1.0f));
        };
        const bool bThere = FlagOf(TEXT("c1_04.press_promise")) == TEXT("kept");
        Add(C6Act(this, &Goal, WriteIt, LOCTEXT("WriteFirst", "Write the first line"), 2.0f));
        Add(Do([Letter, First]() { Letter->Reset(); Letter->Add(First); }));
        Written(First);
        Add(Wait(1.8f));
        Pick(LOCTEXT("Smaller", "Nothing I did after makes that smaller."), LOCTEXT("WentBack", "I went back in. It doesn't move where I stood before that."));
        Pick(LOCTEXT("Accounts", "You kept the accounts better than Bea, and she knew it."), LOCTEXT("Roller", "The press roller sticks on the left. Shim it, don't force it."));
        Pick(bThere ? LOCTEXT("PressKept", "I was there the Saturday we built the press. It was a good day's work.") : LOCTEXT("PressLate", "I came late to your press. You had started without me. You were right to."),
            bReturned ? LOCTEXT("BeansBack", "We sent those men their wages and ate beans. I have had worse suppers and paid more.") : LOCTEXT("MeatKept", "We ate on other men's wages. I have written down whose."));
        // What he can't ask. He starts to, and sees it.
        Add(OnHim());
        Add(Wait(1.4f));
        Add(OnPage());
        Written(LOCTEXT("StartsTo", "I hope you can"));
        Add(Wait(2.0f));
        Add(C6Act(this, &Goal, LOCTEXT("CantAsk", "That isn't his to ask for"), LOCTEXT("CrossOut", "Cross it out"), 1.0f));
        Add(Do([this, Row]()
        {
            PlaceThing(TEXT("c6_crossed"), C6Page + FVector(-(17.6 - 2.08 * (*Row - 1)), 0, 0.7), 90.0f);
            Sound->PlayAt(ETNWKSynthSound::Scrape, C6Page, 0.12f, 1.8f);
        }));
        Add(Wait(1.6f));
        Pick(LOCTEXT("Doorway", "Measure the doorway first."), LOCTEXT("Deck", "Tom's deck isn't short. He just loses."));
        Add(C6Act(this, &Goal, WriteIt, LOCTEXT("WriteLast", "Write the last lines"), 2.4f));
        Add(Do([Letter, Last]() { Letter->Add(Last); }));
        Written(Last);
        Add(Wait(1.6f));
        Add(C6Read(this, [Letter]()
        {
            FTNWKPlayMenu Page;
            Page.Title = LOCTEXT("LetterTitle", "The letter");
            Page.Body = *Letter;
            Page.Buttons.Add(LOCTEXT("FoldLetter", "Fold it"));
            Page.BackButton = 0;
            Page.bFullScreen = false;
            return Page;
        }, AutoOption != INDEX_NONE));
        Add(Do([this]()
        {
            ShowThing(TEXT("c6_crossed"), false);
            ShowThing(TEXT("c6_page"), false);
            ShowThing(TEXT("c6_letter"), true);
            Sound->PlayAt(ETNWKSynthSound::Paper, C6Page, 0.6f);
            Person(TEXT("dane"))->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
            ShowPerson(TEXT("dane"), C6DaneAt, 130.0f)->LookAt(Player());
        }));
        Add(Wait(1.2f));
        Add(Do([this]()
        {
            C6OwnEyes(Player());
            StandPlayer(C6Cell + FVector(146, -44, 0), 200.0f);
            FaceCamera();
            Thing(TEXT("c6_letter"))->AttachToComponent(Player()->GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
            Thing(TEXT("c6_letter"))->SetActorRelativeLocation(FVector(36, 12, 4));
        }));
        Add(UseOn(LOCTEXT("SendLetter", "Give the letter to the sheriff"), Person(TEXT("dane")), FVector(0, 0, 100), LOCTEXT("GiveLetter", "Give him the letter"), 240.0f, 125.0));
        Add(Do([this]()
        {
            ShowThing(TEXT("c6_letter"), false);
            Thing(TEXT("c6_letter"))->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
        }));
        Add(Shot(FVector(-150, 130, 160), FVector(70, -100, 126), 52.0f));
        Add(Do([this]() { C6Rooted(Player()); }));
        Add(Say({ TEXT("c6_04_dane_0070"), TEXT("c6_04_amos_0180") }));
        Add(Do([this]() { Caption(LOCTEXT("Delivered", "[She had it the same evening.]"), 3.5f); }));
        Add(Wait(3.2f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C6_05 There Is Still a Train

void ATNWKOpeningDirector::BuildC6_05(FName Stage)
{
    const auto Shot = [this](const FVector& From, const FVector& At, float Fov) { return Do([this, From, At, Fov]() { C6Shot(Player(), C6Cell + From, C6Cell + At, Fov); }); };
    const auto OnHim = [Shot]() { return Shot(FVector(-146, -152, 158), FVector(122, 38, 106), 48.0f); };
    const auto OnHer = [Shot]() { return Shot(FVector(188, -56, 142), FVector(-50, 42, 110), 44.0f); };
    const auto OnDoor = [Shot]() { return Shot(FVector(168, 104, 150), FVector(-10, -140, 122), 56.0f); };
    const auto OnBoth = [Shot]() { return Shot(FVector(-22, -166, 146), FVector(52, 40, 102), 62.0f); };
    // How far apart they sit is hers to say, and follows what is between them. Nothing else does.
    const FString Tone = FlagOf(TEXT("c6_05.visit_tone"));
    const bool bFormal = Tone == TEXT("formal");
    const bool bWarm = Tone == TEXT("warm");
    const FVector HerSeat = C6HerSeat + FVector(bWarm ? 10 : bFormal ? -34 : -10, 0, 0);
    const auto Cell = [this]()
    {
        StageMercy(true, true);
        SetSky(8, 0, ETNWKAtmosphereWeather::Clear);
        ShowThing(TEXT("c6_sun_2"), true);
        ShowThing(TEXT("c6_blanket"), false);
        PlaceThing(TEXT("c6_tariff"), C6Cell + FVector(206.5, -66, 152));
        Thing(TEXT("c6_tariff"))->SetActorRotation(C6Pinned());
        if (UPointLightComponent* Day = Thing(TEXT("c6_cell"))->FindComponentByClass<UPointLightComponent>())
        {
            Day->SetIntensity(8600.0f);
            Day->SetLightColor(FLinearColor(1.0f, 0.95f, 0.84f));
        }
    };

    if (Stage == TEXT("visit"))
    {
        Cell();
        PlacePlayer(C6Cell + FVector(96, -58, 0), 215.0f);
        if (!NoticesGiven.Contains(TEXT("C6_05")) && CoverApi->AreContentNoticesEnabled())
        {
            // No day comes before this mission, so nobody has offered the notice yet. The title card has its time first.
            FTNWKOpeningStep Tell;
            Tell.bUnderCover = true;
            const TSharedRef<float> Shown = MakeShared<float>(0.0f);
            const TSharedRef<bool> bAsked = MakeShared<bool>(false);
            const TSharedRef<bool> bAnswered = MakeShared<bool>(false);
            const FName Work(TEXT("C6Notice"));
            Tell.Begin = [this, Work]() { if (CoverApi->IsCovered()) { CoverAdapter->AddPendingWork(Work); } };
            Tell.Tick = [this, Work, Shown, bAsked, bAnswered](float DeltaSeconds)
            {
                if (*bAnswered) { return true; }
                if (*bAsked || (*Shown += DeltaSeconds) < 3.0f) { return false; }
                *bAsked = true;
                FTNWKNoticeRequest Request;
                Request.Kind = ETNWKNoticeKind::ContentAndPhotosensitivity;
                Request.MissionId = TEXT("C6_05");
                Request.Title = LOCTEXT("VisitNotice", "Before this visit");
                Request.Body = FindStoryMission(TEXT("C6_05"))->Notice;
                CoverApi->ShowNotice(Request, FTNWKOnNoticeAnswered::CreateWeakLambda(this, [this, Work, bAnswered](ETNWKNoticeAnswer Given, FTNWKCoverToken Token)
                {
                    if (Given == ETNWKNoticeAnswer::Continue)
                    {
                        if (Token.IsValid())
                        {
                            NoticesGiven.Add(TEXT("C6_05"));
                            CoverApi->EndCoverWhenReady(Token);
                        }
                        *bAnswered = true;
                    }
                    CoverAdapter->CompleteWork(Work);
                    if (!*bAnswered) { OpenTitle(); } // The place is kept: it will be here when they want it.
                }));
                return *bAnswered;
            };
            Add(MoveTemp(Tell));
        }
        Add(Do([this]() { Caption(LOCTEXT("SheIsComing", "[It is hot by eight. Dane says there is somebody on the early train.]"), 4.5f); }));
        const FText Seat = LOCTEXT("SeatNell", "Set out the other chair");
        Add(Use(Seat, C6SpareChair + FVector(0, 0, 50), LOCTEXT("TakeChair", "Take the other chair"), 0.0f, 210.0f));
        Add(TakeUp(Thing(TEXT("c6_her_chair")), FVector(46, 0, -46)));
        Add(Use(Seat, C6HerSeat + FVector(6, -46, 50), LOCTEXT("PutChair", "Set it at the table"), 0.0f, 210.0f));
        Add(PutDown(Thing(TEXT("c6_her_chair")), nullptr, C6HerSeat, 90.0f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Knock, C6HerSeat, 0.4f, 0.9f); }));
        Add(Use(LOCTEXT("WaitNell", "Sit down, and wait"), C6HisSeat + FVector(0, 0, 60), LOCTEXT("SitTable", "Sit down"), 0.0f, 250.0f));
        Add(Do([this]()
        {
            SeatPlayer(C6HisSeat, 180.0f);
            bHoldSaves = true; // One sitting: it starts again at the chair or not at all.
        }));
        Add(OnHim());
        Add(Wait(2.6f));

        // Nell, with something in a cloth.
        Add(Do([this]()
        {
            ATNWKGreyboxPerson* Nell = ShowPerson(TEXT("nell"), C6Cell + FVector(4, -158, 0), 90.0f);
            ATNWKGreyboxSet* Food = Thing(TEXT("c6_bundle"));
            ShowThing(TEXT("c6_bundle"), true);
            Food->AttachToActor(Nell, FAttachmentTransformRules::KeepWorldTransform);
            Food->SetActorRelativeLocation(FVector(34, 0, 84));
            Nell->GetFigure()->SetPose(ETNWKGreyPose::Carry);
            Thing(TEXT("c6_cell_door"))->SetActorRotation(FRotator(0, 80, 0));
        }));
        Add(OnDoor());
        Add(Wait(1.2f));
        Add(WaitFor(TEXT("nell"), C6Cell + FVector(-52, -44, 0), 90.0f));
        Add(Do([this]() { Person(TEXT("nell"))->LookAt(Player()); }));
        Add(Slide(Thing(TEXT("c6_cell_door")), FTransform(FRotator(0, 0, 0), C6Cell + FVector(-50, -174, 0)), 0.8f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Knock, C6CellDoor + FVector(0, 0, 100), 0.5f, 1.2f); }));
        Add(OnHer());
        Add(Wait(1.2f));
        Add(Do([this]()
        {
            Thing(TEXT("c6_bundle"))->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
            PlaceThing(TEXT("c6_bundle"), C6Table + FVector(12, 2, 76));
            Person(TEXT("nell"))->GetFigure()->SetPose(ETNWKGreyPose::Stand);
            Sound->PlayAt(ETNWKSynthSound::Knock, C6Table + FVector(0, 0, 80), 0.25f, 0.8f);
        }));
        Add(Wait(1.0f));
        Add(Slide(Thing(TEXT("c6_her_chair")), FTransform(FRotator(0, 90, 0), HerSeat), 0.8f));
        Add(Do([this, HerSeat, bWarm, bFormal]()
        {
            Person(TEXT("nell"))->Sit(HerSeat, 0.0f);
            Person(TEXT("nell"))->LookAt(Player());
            Caption(bWarm ? LOCTEXT("ChairIn", "[She pulls the chair in.]") : bFormal ? LOCTEXT("ChairBack", "[She moves the chair back a little before she sits.]") : LOCTEXT("ChairAs", "[She sits where he put it.]"), 3.0f);
        }));
        Add(Wait(2.4f));
        const auto Unwrap = [this]()
        {
            return Do([this]()
            {
                ShowThing(TEXT("c6_bundle"), false);
                ShowThing(TEXT("c6_food"), true);
                Sound->PlayAt(ETNWKSynthSound::Paper, C6Table + FVector(0, 0, 80), 0.3f, 0.7f);
            });
        };
        if (!bFormal)
        {
            Add(Unwrap());
            Add(Wait(1.0f));
        }
        else { Add(C6Act(this, &Goal, LOCTEXT("OpenFood", "She leaves the cloth for you to open"), LOCTEXT("Untie", "Untie the cloth"), 1.0f)); Add(Unwrap()); }
        Add(Say({ TEXT("c6_05_nell_0010") }));
        Add(OnHim());
        Add(Say({ TEXT("c6_05_amos_0010") }));
        Add(OnHer());
        Add(Say({ TEXT("c6_05_nell_0020") }));
        Add(OnHim());
        Add(C6Act(this, &Goal, LOCTEXT("EatStew", "Eat what Tom sent"), LOCTEXT("Eat", "Eat some of it"), 1.8f));
        Add(Wait(1.0f));
        Add(Say({ TEXT("c6_05_amos_0020") }));
        Add(OnHer());
        Add(Say({ TEXT("c6_05_nell_0030") }));
        Add(Wait(1.4f));
        Add(Say({ TEXT("c6_05_nell_0040") }));
        Add(OnHim());
        Add(Say({ TEXT("c6_05_amos_0030") }));
        Add(OnHer());
        Add(Say({ TEXT("c6_05_nell_0050") }));
        Add(OnHim());
        Add(C6Act(this, &Goal, LOCTEXT("WaterNell", "Pour her some water"), LOCTEXT("PourWater", "Pour"), 1.0f));
        Add(Do([this]()
        {
            Sound->PlayAt(ETNWKSynthSound::Pour, C6Table + FVector(0, 0, 90), 0.35f);
            PlaceThing(TEXT("c6_water"), C6Table + FVector(-40, -10, 76));
        }));
        Add(Wait(1.2f));
        Add(OnHer());
        Add(Say({ TEXT("c6_05_nell_0060") }));
        Add(OnHim());
        Add(Say({ TEXT("c6_05_amos_0040") }));
        Add(OnHer());
        Add(Say({ TEXT("c6_05_nell_0070") }));
        Add(Wait(3.0f));

        // The camera stays on her, and then on him. It doesn't go in.
        Add(Say({ TEXT("c6_05_nell_0080") }));
        Add(Wait(1.6f));
        Add(OnHim());
        Add(Say({ TEXT("c6_05_amos_0050") }));
        Add(Wait(1.2f));
        Add(OnHer());
        if (bFormal)
        {
            Add(Say({ TEXT("c6_05_nell_0110") }));
            Add(OnHim());
            Add(Say({ TEXT("c6_05_amos_0070") }));
        }
        else
        {
            Add(Say({ TEXT("c6_05_nell_0090") }));
            Add(OnHim());
            Add(Say({ TEXT("c6_05_amos_0060") }));
            Add(OnHer());
            Add(Say({ TEXT("c6_05_nell_0100") }));
        }
        Add(Wait(1.6f));
        Add(OnBoth()); // One view for all of it: what will be printed, and what he says to that.
        Add(Say({ TEXT("c6_05_nell_0120"), TEXT("c6_05_amos_0080"), TEXT("c6_05_nell_0130"), TEXT("c6_05_amos_0090") }));
        Add(Wait(1.8f));
        Add(OnHer());
        Add(Say({ TEXT("c6_05_nell_0140"), TEXT("c6_05_nell_0150"), TEXT("c6_05_nell_0160") }));
        Add(OnHim());
        Add(Say({ TEXT("c6_05_amos_0100"), TEXT("c6_05_nell_0170"), TEXT("c6_05_amos_0110") }));
        Add(Wait(1.4f));
        Add(OnBoth());
        Add(Do([this]()
        {
            Sound->PlayFlat(ETNWKSynthSound::Whistle, 0.10f);
            Caption(LOCTEXT("TrainFar", "[A train, a long way off.]"), 3.5f);
        }));
        Add(Wait(3.4f));
        Add(OnHer());
        Add(Say({ TEXT("c6_05_nell_0180") }));
        Add(Wait(1.8f));
        Add(OnHim());
        Add(Say({ TEXT("c6_05_amos_0120") }));
        Add(Wait(2.4f));

        Add(Do([this]()
        {
            ATNWKGreyboxPerson* Nell = Person(TEXT("nell"));
            Nell->Place(C6Cell + FVector(-60, -40, 0), 10.0f);
            Nell->LookAt(Player());
        }));
        Add(OnHer());
        Add(Wait(2.0f));
        if (!bFormal) { Add(Say({ TEXT("c6_05_nell_0190") })); }
        else
        {
            Add(Do([this]() { Caption(LOCTEXT("NoGoodbye", "[She looks at the table, and at him. She doesn't say it.]"), 4.0f); }));
            Add(Wait(3.6f));
        }
        Add(Do([this]() { Person(TEXT("nell"))->LookAt(nullptr); }));
        Add(OnDoor());
        Add(Slide(Thing(TEXT("c6_cell_door")), FTransform(FRotator(0, 80, 0), C6Cell + FVector(-50, -174, 0)), 0.8f));
        Add(WaitFor(TEXT("nell"), C6CellDoor, 95.0f));
        Add(Do([this]() { Person(TEXT("nell"))->SetActorHiddenInGame(true); }));
        Add(Slide(Thing(TEXT("c6_cell_door")), FTransform(FRotator(0, 0, 0), C6Cell + FVector(-50, -174, 0)), 1.0f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Knock, C6CellDoor + FVector(0, 0, 100), 0.5f, 1.2f); }));
        Add(Wait(2.0f));
    }
    else if (Stage == TEXT("fold"))
    {
        const auto Alone = [this, HerSeat]()
        {
            PlaceThing(TEXT("c6_her_chair"), HerSeat, 90.0f);
            PlaceThing(TEXT("c6_water"), C6Table + FVector(-40, -10, 76));
        };
        if (CoverApi->IsCovered())
        {
            Cell();
            SeatPlayer(C6HisSeat, 180.0f);
            bCameraStale = true;
        }
        bHoldSaves = true;
        const auto Fold = [this](int32 To)
        {
            return Do([this, To]()
            {
                ShowThing(TEXT("c6_food"), false);
                for (int32 Index = 0; Index < 4; ++Index) { ShowThing(*FString::Printf(TEXT("c6_cloth_%d"), Index), Index == To); }
                const FVector At = C6Table + FVector(20, 0, 80);
                const double Reach = To == 0 ? 24.0 : To == 1 ? 17.0 : To == 2 ? 13.0 : 8.0;
                PlayerFigure->SetHands(At + FVector(12, -Reach, 2), At + FVector(12, Reach, 2));
                Sound->PlayAt(ETNWKSynthSound::Paper, At, 0.22f, 0.6f);
            });
        };
        const FText FoldIt = LOCTEXT("FoldCloth", "Fold the cloth");
        Add(Do(Alone));
        Add(Fold(0));
        Add(Shot(FVector(-146, -112, 176), FVector(92, 40, 88), 36.0f));
        Add(Wait(2.0f));
        Add(C6Act(this, &Goal, FoldIt, LOCTEXT("FoldCorners", "Fold the corners in"), 1.4f));
        Add(Fold(1));
        Add(Wait(0.9f));
        Add(C6Act(this, &Goal, FText(), LOCTEXT("FoldHalf", "Fold it in half"), 1.4f));
        Add(Fold(2));
        Add(Wait(0.9f));
        Add(C6Act(this, &Goal, FText(), LOCTEXT("FoldAgain", "And again"), 1.4f));
        Add(Fold(3));
        Add(Wait(3.0f));

        // Nothing to press from here. The table in morning light, and nobody at it.
        Add(Cover(FTNWKCoverCard(), [this, Alone, Cell]()
        {
            Cell();
            Alone();
            ShowThing(TEXT("c6_cloth_3"), true);
            bHoldSaves = true;
            Hud->ClearObjective();
            SeatPlayer(C6Court + FVector(0, -330, 0), 90.0f); // Away in another room, out of every view.
            C6Shot(Player(), C6Cell + FVector(-92, -118, 132), C6Cell + FVector(62, 40, 78), 46.0f);
        }));
        Add(Wait(5.5f));
        const double Speed = 1150.0;
        Add(Cover(FTNWKCoverCard(), [this]()
        {
            const FTNWKValleyShape& Land = FTNWKValleyShape::Get();
            const FVector2D Line = C6TrainLine();
            SetSky(7, 0, ETNWKAtmosphereWeather::Clear);
            ShowThing(TEXT("c6_track"), true);
            for (const FC6Car& Car : C6Train) { ShowThing(Car.Id, true); }
            const FVector Eye = Land.On(Line.X - 8200.0, Line.Y - 1500.0, 420.0);
            C6Shot(Player(), Eye, Land.On(Line.X, Line.Y + 300.0, 250.0), 54.0f);
            const float Began = GetWorld()->GetTimeSeconds();
            Escort = [this, Began](float)
            {
                const FTNWKValleyShape& Ground = FTNWKValleyShape::Get();
                const FVector2D Way = C6TrainLine();
                const double Head = Way.Y - 4200.0 + 1150.0 * (GetWorld()->GetTimeSeconds() - Began);
                for (const FC6Car& Car : C6Train)
                {
                    const double Y = Head - Car.Behind;
                    const double Rise = Ground.HeightAt(Way.X, Y + 400.0) - Ground.HeightAt(Way.X, Y - 400.0);
                    Thing(Car.Id)->SetActorLocationAndRotation(Ground.On(Way.X, Y), FRotator(FMath::RadiansToDegrees(FMath::Atan2(Rise, 800.0)), 90, 0));
                }
            };
        }));
        Add(Do([this]() { Sound->PlayFlat(ETNWKSynthSound::Whistle, 0.12f); }));
        Add(Wait(static_cast<float>(12500.0 / Speed)));
        Add(Cover(C6Card(ETNWKCoverCardKind::Dated, LOCTEXT("LastCard", "Amos Rook"), LOCTEXT("LastLine", "Put to death by the county, July 1904")), [this]()
        {
            Escort = nullptr;
            for (const FC6Car& Car : C6Train) { ShowThing(Car.Id, false); }
        }));
        Add(Wait(1.5f));
    }
}

#undef LOCTEXT_NAMESPACE
