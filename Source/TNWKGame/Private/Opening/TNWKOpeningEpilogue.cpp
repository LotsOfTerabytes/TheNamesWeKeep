// The epilogue, 1910: E01 to E04, one function per mission, and the credits. How to write one: docs/MISSION_SCRIPTING.md.
// Lines come from docs/DIALOGUE_DRAFT.md by ID; stages, choices and dates come from the records (world-state/data). TEMP staging;
// captions, objectives and answers written here are new text for the writers.

#include "Opening/TNWKOpeningDirector.h"

#include "Atmosphere/TNWKAtmosphereTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Conversation/TNWKConversationDirector.h"
#include "Conversation/TNWKConversationScheduler.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Horse/TNWKHorse.h"
#include "Opening/TNWKArt.h"
#include "Opening/TNWKGreybox.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Opening/TNWKOpeningSound.h"
#include "Opening/TNWKOpeningValley.h"
#include "Opening/TNWKSolid.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKGameplayCameraComponent.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"
#include "Script/TNWKMissionDirector.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

#define LOCTEXT_NAMESPACE "TNWKOpeningE"

using TNWKGreybox::EShape;
using FPlaces = FTNWKOpeningPlaces;

namespace
{
    /** The print shop's inside, a place of its own like the lawyer's room. */
    const FVector EpiShop(262000, -70000, 0);
    const FVector EpiPress = EpiShop + FVector(40, 110, 0);
    const FVector EpiDesk = EpiShop + FVector(235, 150, 0);
    const FVector EpiSide = EpiShop + FVector(-300, 25, 0);
    const FVector EpiCaseA = EpiShop + FVector(-275, 215, 0);
    const FVector EpiCaseB = EpiShop + FVector(-135, 215, 0);
    /** Where the print shop's door is, seen from the yard. */
    const FVector EpiShopDoor(-760, 820, 0);
    const FVector EpiGate(-1800, 3300, 0);
    const FVector EpiOffice(-1250, -2250, 0);
    const FVector EpiCupShelf(-212, 1471, 150); // Its own end of the shelf, past the candle.
    const FVector EpiWashLine(850, 1240, 0);
    /** Where Rosa pulls up, facing down the yard. */
    const FVector EpiWagonStop(-1500, -250, 0);
    const FVector EpiCorralGate(-2980, -1200, 0);
    const FLinearColor EpiCream(0.74f, 0.70f, 0.58f);
    const FLinearColor EpiOchre(0.48f, 0.26f, 0.045f);
    const FLinearColor EpiBlue(0.055f, 0.115f, 0.215f);
    const FColor EpiInk(1, 1, 1); // The rooms are lit for the eye out of doors: anything paler reads as grey.

    /** Along the road that comes in from Riggs: how far out from the yard, and how far to the side the Prices live on. */
    FVector EpiRoad(double Out, double Aside = 0.0)
    {
        return FTNWKValleyShape::Get().On(-2200.0 - 0.3162 * Out + 0.9487 * Aside, 4600.0 + 0.9487 * Out + 0.3162 * Aside);
    }

    /** 0 owned together, 1 leased, 2 elsewhere (c6_02.mercy_status). */
    int32 EpiHomeOf(const FString& Status) { return Status == TEXT("elsewhere") ? 2 : Status == TEXT("lease") ? 1 : 0; }

    /** The first of these that is made; the last, if none is. */
    const TCHAR* EpiMesh(std::initializer_list<const TCHAR*> Names)
    {
        const TCHAR* Last = nullptr;
        for (const TCHAR* Name : Names)
        {
            Last = Name;
            if (TNWKArt::Mesh(Name)) { return Name; }
        }
        return Last;
    }
    FString EpiFigure(std::initializer_list<const TCHAR*> Names)
    {
        const TCHAR* Last = nullptr;
        for (const TCHAR* Name : Names)
        {
            Last = Name;
            if (TNWKArt::Figure(Name)) { return Name; }
        }
        return Last;
    }

    UTextRenderComponent* EpiLetters(AActor& On, const FText& Words, const FVector& At, double Yaw, float Size, const FColor& Colour = EpiInk, EHorizTextAligment Align = EHTA_Center)
    {
        UTextRenderComponent* Letters = NewObject<UTextRenderComponent>(&On);
        Letters->SetMobility(EComponentMobility::Movable);
        Letters->SetupAttachment(On.GetRootComponent());
        Letters->SetText(Words);
        Letters->SetHorizontalAlignment(Align);
        Letters->SetVerticalAlignment(EVRTA_TextCenter);
        Letters->SetWorldSize(Size);
        Letters->SetTextRenderColor(Colour);
        Letters->SetRelativeLocationAndRotation(At, FRotator(0, Yaw, 0));
        Letters->SetCastShadow(false);
        Letters->RegisterComponent();
        return Letters;
    }

    /** What the epilogue's town has that the town of 1903 had not. */
    const TCHAR* const EpiTown[] = { TEXT("E_Gate"), TEXT("E_ShopOutside"), TEXT("E_ShopSign"), TEXT("E_Office"), TEXT("E_OfficeSign"), TEXT("E_Livery"), TEXT("E_Cottage"), TEXT("E_CottageGarden"), TEXT("E_Shed"),
        TEXT("E_Line"), TEXT("E_SheetA"), TEXT("E_SheetB"), TEXT("E_SheetC"), TEXT("E_Garden"), TEXT("E_Tree"), TEXT("E_Playthings"), TEXT("E_PostBox"), TEXT("E_Books"), TEXT("E_Bench"), TEXT("E_Bowls"), TEXT("E_Ledge"), TEXT("E_Shim") };
    /** What only a scene shows. */
    const TCHAR* const EpiProps[] = { TEXT("E_Sacks"), TEXT("E_Satchel"), TEXT("E_Parcel"), TEXT("E_Folded"), TEXT("E_Basket"), TEXT("E_Proof"), TEXT("E_Mark"), TEXT("E_Slip"), TEXT("E_Papers"), TEXT("E_Rifle"), TEXT("E_SilasHorse"),
        TEXT("E_Mare0"), TEXT("E_Mare1"), TEXT("E_Mare2"), TEXT("E_CorralGate"), TEXT("E_BowlStack"), TEXT("E_Pot"), TEXT("E_PencilCup"),
        TEXT("E_Place0"), TEXT("E_Place1"), TEXT("E_Place2"), TEXT("E_Place3"), TEXT("E_Place4"), TEXT("E_Place5"), TEXT("E_Place6"), TEXT("E_Place7") };

    /** Round the table at TableHome, as the crew sat in 1903. Nell has the place on the open side. */
    struct FEpiSeat { const TCHAR* Who; FVector At; float Yaw; };
    const FEpiSeat EpiSeats[] = {
        { TEXT("rosa"), FVector(-125, 1125, 0), 180.0f }, { TEXT("nell"), FVector(-125, 1190, 0), 180.0f }, { TEXT("archie"), FVector(-125, 1255, 0), 180.0f },
        { TEXT("tom"), FVector(-295, 1125, 0), 0.0f }, { TEXT("bertha"), FVector(-295, 1190, 0), 0.0f }, { TEXT("silas"), FVector(-295, 1255, 0), 0.0f },
        { TEXT("june"), FVector(-210, 1065, 0), 90.0f }, { TEXT("nathan"), FVector(-210, 1315, 0), -90.0f } };

    /** The proof on the shop wall, line by line. */
    constexpr int32 EpiProofLines = 9;

    struct FEpiMare
    {
        FVector At = FVector::ZeroVector;
        FVector Home = FVector::ZeroVector;
        float Yaw = 0.0f;
        float Speed = 0.0f;
        float Calm = 0.0f;
        bool bFollows = false;
        TArray<FVector> Way;
    };

    struct FEpiCredits
    {
        struct FCard { FText Small; FText Large; bool bTitle = false; };
        TArray<FCard> Cards;
        float Age = 0.0f;
        /** The last frame somebody was still telling them: they go with the scene, whatever ends it. */
        double Told = -100.0;
        TSharedPtr<SWidget> Widget;
        static constexpr float Each = 8.0f;
        bool IsOver() const { return Age >= Cards.Num() * Each; }
        int32 Now() const { return FMath::Clamp(FMath::FloorToInt32(Age / Each), 0, Cards.Num() - 1); }
        float Opacity() const
        {
            if (IsOver() || FApp::GetCurrentTime() - Told > 0.5) { return 0.0f; }
            const float In = FMath::Fmod(Age, Each);
            return FMath::SmoothStep(0.0f, 1.0f, FMath::Clamp(FMath::Min(In / 1.4f, (Each - 0.5f - In) / 1.4f), 0.0f, 1.0f));
        }
    };
    TSharedPtr<FEpiCredits> EpiCredits;

    /** 1910's voices nod for themselves: who is speaking now. */
    TWeakObjectPtr<ATNWKGreyboxPerson> EpiSpeaker;
    /** And whoever the talk is with, while Nell answers. */
    TWeakObjectPtr<ATNWKGreyboxPerson> EpiFacing;
}

void ATNWKOpeningDirector::EpilogueMissions(TArray<FStoryMission>& Out)
{
    FStoryMission& ME01 = Out.AddDefaulted_GetRef();
    ME01.Id = TEXT("E01");
    ME01.Build = &ATNWKOpeningDirector::BuildE01;
    ME01.Number = LOCTEXT("ENumber", "Epilogue");
    ME01.Chapter = LOCTEXT("EChapter", "The Names We Keep");
    ME01.Title = LOCTEXT("E01Title", "Seven Years of Mail");
    ME01.When = LOCTEXT("E01When", "August 1910");
    ME01.Ready = LOCTEXT("E01Ready", "Bring in the post.");
    ME01.DayLine = LOCTEXT("E01Day", "Rosa's wagon is due in with the post");

    FStoryMission& ME02 = Out.AddDefaulted_GetRef();
    ME02.Id = TEXT("E02");
    ME02.Build = &ATNWKOpeningDirector::BuildE02;
    ME02.Title = LOCTEXT("E02Title", "The Whole Account");
    ME02.When = LOCTEXT("E02When", "The end of August 1910");
    ME02.Giver = TEXT("rosa");
    ME02.Ready = LOCTEXT("E02Ready", "Bring Mrs. Kells and Mr. Ortega over. I'm ready to finish it.");
    ME02.DayLine = LOCTEXT("E02Day", "The account of Black Creek wants two last interviews. Ask Rosa to bring them over on the wagon");

    FStoryMission& ME03 = Out.AddDefaulted_GetRef();
    ME03.Id = TEXT("E03");
    ME03.Build = &ATNWKOpeningDirector::BuildE03;
    ME03.Title = LOCTEXT("E03Title", "No Errand for the Dead");
    ME03.When = LOCTEXT("E03When", "The Blackwater road, October 1910");
    ME03.Giver = TEXT("rosa");
    ME03.Ready = LOCTEXT("E03Ready", "Silas wrote? Where does he want to meet?");
    ME03.DayLine = LOCTEXT("E03Day", "Rosa has brought a note from Silas. Ask her about it");

    FStoryMission& ME04 = Out.AddDefaulted_GetRef();
    ME04.Id = TEXT("E04");
    ME04.Build = &ATNWKOpeningDirector::BuildE04;
    ME04.Title = LOCTEXT("E04Title", "A Table for Everyone");
    ME04.When = LOCTEXT("E04When", "An evening in October 1910");
    ME04.Giver = TEXT("tom");
    ME04.Ready = LOCTEXT("E04Ready", "We'll have the table back in by supper.");
    ME04.DayLine = LOCTEXT("E04Day", "The reading-room floor is dry. Tell Tom when you are ready to bring the table back in");
}

// ---------------------------------------------------------------------------------------------------------------
// Mercy seven years on

void ATNWKOpeningDirector::BuildSetsE()
{
    using namespace TNWKGreybox;
    const auto Make = [this](FName Id, const FVector& At, float Yaw = 0.0f)
    {
        ATNWKGreyboxSet* Set = NewSet(At, Yaw);
        Things.Add(Id, Set);
        return Set;
    };
    const auto Building = [](ATNWKGreyboxSet& Set, const TCHAR* Mesh, const FVector& At, float Yaw, const FVector& Size, const FLinearColor& Colour)
    {
        const int32 From = Set.Mark();
        Set.Add(EShape::Cube, At + FVector(0, 0, Size.Z * 0.5), Size, Colour, FRotator(0, Yaw, 0), true);
        Set.Cover(From, Mesh, At, FRotator(0, Yaw, 0));
    };
    /** A board on two posts, lettered on both faces. */
    const auto Sign = [](ATNWKGreyboxSet& Set, const FVector& At, double Wide, double High, double Foot, const FLinearColor& Board, const TArray<TPair<FText, float>>& Lines, const FColor& Letters)
    {
        for (const double Side : { -1.0, 1.0 }) { Set.Add(EShape::Cube, At + FVector(Side * (Wide * 0.5 + 8), 0, (Foot + High) * 0.5), FVector(13, 13, Foot + High + 14), DarkWood, FRotator::ZeroRotator, true); }
        Set.Add(EShape::Cube, At + FVector(0, 0, Foot + High * 0.5), FVector(Wide, 7, High), Board);
        for (const double Face : { -1.0, 1.0 })
        {
            double Down = High * 0.5;
            float Sum = 0.0f;
            for (const TPair<FText, float>& Line : Lines) { Sum += Line.Value * 1.25f; }
            Down = Sum * 0.5;
            for (const TPair<FText, float>& Line : Lines)
            {
                Down -= Line.Value * 0.625;
                EpiLetters(Set, Line.Key, At + FVector(0, Face * 4.2, Foot + High * 0.5 + Down), Face * 90.0, Line.Value, Letters);
                Down -= Line.Value * 0.625;
            }
        }
    };

    // ---- The people, seven years older ----
    const auto Older = [this](const TCHAR* Id, const FText& Name, const FLinearColor& Coat, bool bHat, bool bSkirt, float High, const FString& Art) { AddPerson(FName(Id), Name, Coat, bHat, bSkirt, High, Art); };
    Older(TEXT("rosa_1910"), LOCTEXT("Rosa", "Rosa"), EpiOchre, true, true, 0.96f, EpiFigure({ TEXT("Rosa1910"), TEXT("Rosa") }));
    Older(TEXT("tom_1910"), LOCTEXT("Tom", "Tom"), FLinearColor(0.20f, 0.24f, 0.17f), false, false, 0.95f, EpiFigure({ TEXT("Tom1910"), TEXT("Tom") }));
    Older(TEXT("june_1910"), LOCTEXT("June", "June"), FLinearColor(0.32f, 0.36f, 0.40f), false, true, 0.95f, EpiFigure({ TEXT("June1910"), TEXT("June") }));
    Older(TEXT("nathan_1910"), LOCTEXT("Nathan", "Nathan"), FLinearColor(0.27f, 0.20f, 0.26f), true, false, 1.04f, EpiFigure({ TEXT("Nathan1910"), TEXT("Nathan") }));
    Older(TEXT("archie_1910"), LOCTEXT("Archie", "Archie"), FLinearColor(0.38f, 0.36f, 0.28f), false, false, 0.87f, EpiFigure({ TEXT("Archie1910"), TEXT("Archie") }));
    Older(TEXT("silas_1910"), LOCTEXT("Silas", "Silas"), FLinearColor(0.12f, 0.17f, 0.24f), true, false, 1.0f, EpiFigure({ TEXT("Silas1910"), TEXT("Silas") }));
    Older(TEXT("bertha_1910"), LOCTEXT("Bertha", "Bertha Kells"), FLinearColor(0.14f, 0.13f, 0.15f), false, true, 0.96f, EpiFigure({ TEXT("Bertha1910"), TEXT("Bertha"), TEXT("WorkerWoman"), TEXT("Pike") }));
    Older(TEXT("tomas_1910"), LOCTEXT("Tomas", "Tomás Ortega"), FLinearColor(0.24f, 0.18f, 0.13f), true, false, 0.98f, EpiFigure({ TEXT("Tomas"), TEXT("WorkerB"), TEXT("Worker"), TEXT("Driver") }));
    Older(TEXT("rider_1910"), LOCTEXT("Rider", "Hired man"), FLinearColor(0.15f, 0.14f, 0.13f), true, false, 1.01f, EpiFigure({ TEXT("Road_man"), TEXT("Hired") }));
    Older(TEXT("rider_b_1910"), LOCTEXT("Rider", "Hired man"), FLinearColor(0.19f, 0.15f, 0.11f), true, false, 0.99f, EpiFigure({ TEXT("Road_man_2"), TEXT("Hired") }));
    Older(TEXT("apprentice_1910"), LOCTEXT("Apprentice", "Apprentice"), FLinearColor(0.30f, 0.30f, 0.28f), false, false, 0.94f, EpiFigure({ TEXT("Apprentice"), TEXT("Clerk") }));

    // ---- The gate, and whose town it is ----
    ATNWKGreyboxSet* Gate = Make(TEXT("E_Gate"), EpiGate);
    for (const double Side : { -1.0, 1.0 }) { Gate->Add(EShape::Cube, FVector(Side * 330, 0, 220), FVector(24, 24, 440), DarkWood, FRotator::ZeroRotator, true); }
    Gate->Add(EShape::Cube, FVector(0, 0, 432), FVector(720, 20, 20), DarkWood);
    const auto GateBoard = [this, &Make](FName Id, const FText& Words, float Size, const FLinearColor& Board, const FColor& Letters)
    {
        ATNWKGreyboxSet* Set = Make(Id, EpiGate);
        Set->Add(EShape::Cube, FVector(0, 0, 378), FVector(520, 8, 72), Board);
        for (const double Face : { -1.0, 1.0 }) { EpiLetters(*Set, Words, FVector(0, Face * 5, 378), Face * 90.0, Size, Letters); }
        return Set;
    };
    ATNWKGreyboxSet* Owned = GateBoard(TEXT("E_BoardOwned"), LOCTEXT("BoardOwned", "MERCY COOPERATIVE"), 44.0f, EpiBlue, FColor(236, 228, 200));
    Owned->Add(EShape::Cube, FVector(0, 0, 330), FVector(300, 7, 26), EpiCream);
    for (const double Face : { -1.0, 1.0 }) { EpiLetters(*Owned, LOCTEXT("BoardOwned2", "OWNED BY WHO LIVES HERE"), FVector(0, Face * 4.4, 330), Face * 90.0, 15.0f); }
    ATNWKGreyboxSet* Leased = GateBoard(TEXT("E_BoardLeased"), LOCTEXT("BoardLeased", "MERCY"), 50.0f, PaleWood * 0.8f, EpiInk);
    Leased->Add(EShape::Cube, FVector(-170, 0, 384), FVector(150, 11, 24), PaleWood, FRotator(7, 0, 0)); // Mended, not replaced.
    Leased->Add(EShape::Cube, FVector(196, 0, 366), FVector(120, 11, 20), Wood, FRotator(-5, 0, 0));
    GateBoard(TEXT("E_BoardLark"), LOCTEXT("BoardLark", "LARK SIDING"), 50.0f, EpiCream, EpiInk);
    // The leased town has let a house go.
    ATNWKGreyboxSet* Shut = Make(TEXT("E_ShutHouse"), FVector(1136, 1575, 155));
    for (const double Side : { -115.0, 115.0 })
    {
        const int32 From = Shut->Mark();
        Shut->Add(EShape::Cube, FVector(0, Side, 0), FVector(5, 108, 100), PaleWood);
        Shut->Cover(From, TEXT("SM_WindowBoards"), FVector(0, Side, 0), FRotator(0, -90, 0));
    }

    // ---- The print shop beside the reading room, and its sign ----
    ATNWKGreyboxSet* Shop = Make(TEXT("E_ShopOutside"), FVector(-760, 1200, 0));
    if (TNWKArt::Mesh(TEXT("SM_WorkerHouse"))) { Building(*Shop, TEXT("SM_WorkerHouse"), FVector::ZeroVector, 0.0f, FVector(500, 420, 380), Cloth * 0.9f); }
    else { Building(*Shop, TEXT("SM_CompanyHouse"), FVector::ZeroVector, 90.0f, FVector(520, 520, 300), Cloth * 0.9f); }
    ATNWKGreyboxSet* ShopSign = Make(TEXT("E_ShopSign"), FVector(-505, 790, 0));
    Sign(*ShopSign, FVector::ZeroVector, 150, 62, 128, EpiCream, { { LOCTEXT("ShopSignA", "N. DUARTE"), 22.0f }, { LOCTEXT("ShopSignB", "PRINTER"), 15.0f } }, EpiInk);

    // ---- Salcedo Freight ----
    ATNWKGreyboxSet* Office = Make(TEXT("E_Office"), EpiOffice);
    if (TNWKArt::Mesh(TEXT("SM_FreightOffice"))) { Building(*Office, TEXT("SM_FreightOffice"), FVector::ZeroVector, 180.0f, FVector(700, 560, 460), Wood); }
    else { Building(*Office, TEXT("SM_SeatShopB"), FVector::ZeroVector, 180.0f, FVector(700, 600, 520), Wood); }
    for (const TPair<const TCHAR*, FVector>& Each : { TPair<const TCHAR*, FVector>(TEXT("SM_Crate"), FVector(420, 210, 0)), TPair<const TCHAR*, FVector>(TEXT("SM_Barrel"), FVector(440, 290, 0)), TPair<const TCHAR*, FVector>(TEXT("SM_Crate"), FVector(-420, 320, 0)) })
    {
        TNWKSolid::Fit(TNWKArt::Place(*Office, Office->GetRootComponent(), Each.Key, Each.Value, FRotator(0, Each.Value.X * 0.3, 0)));
    }
    ATNWKGreyboxSet* OfficeSign = Make(TEXT("E_OfficeSign"), FVector(-1250, -1860, 0));
    Sign(*OfficeSign, FVector(-250, 0, 0), 330, 96, 150, FLinearColor(0.045f, 0.040f, 0.036f), { { LOCTEXT("FreightA", "SALCEDO FREIGHT"), 33.0f }, { LOCTEXT("FreightB", "RIGGS TUESDAYS AND FRIDAYS"), 15.0f } }, FColor(214, 158, 62));
    ATNWKGreyboxSet* Livery = Make(TEXT("E_Livery"), FVector::ZeroVector);
    for (const double Side : { -1.0, 1.0 })
    {
        Livery->Add(EShape::Cube, FVector(-22, Side * 71, 111), FVector(212, 3, 30), FLinearColor(0.045f, 0.040f, 0.036f));
        EpiLetters(*Livery, LOCTEXT("FreightA", "SALCEDO FREIGHT"), FVector(-22, Side * 73, 111), Side * 90.0, 22.0f, FColor(214, 158, 62));
    }
    Livery->AttachToActor(Wagon, FAttachmentTransformRules::KeepRelativeTransform);

    // ---- The Prices', on the road in: a sensible cottage, and a shed Nathan was let have ----
    const FVector Cottage = EpiRoad(3950, 1560);
    constexpr float Facing = -71.6f; // Its front to the road.
    ATNWKGreyboxSet* House = Make(TEXT("E_Cottage"), Cottage, Facing);
    Building(*House, TEXT("SM_RentedCottage"), FVector::ZeroVector, 0.0f, FVector(680, 440, 380), Cloth);
    ATNWKGreyboxSet* Beds = Make(TEXT("E_CottageGarden"), Cottage, Facing);
    const auto Rows = [](ATNWKGreyboxSet& Set, const FVector& From, int32 Count, double Long, int32 Seed)
    {
        FRandomStream Random(Seed);
        for (int32 Row = 0; Row < Count; ++Row)
        {
            const FVector Middle = From + FVector(0, -105.0 * Row, 0);
            Set.Add(EShape::Cube, Middle + FVector(0, 0, 4), FVector(Long, 62, 16), DarkWood * 1.3f);
            for (double Along = -Long * 0.5 + 26.0; Along < Long * 0.5; Along += Row % 2 ? 58.0 : 44.0)
            {
                const double Size = Random.FRandRange(0.7f, 1.2f);
                const FVector At = Middle + FVector(Along, Random.FRandRange(-9.0f, 9.0f), 12);
                if (TNWKArt::Mesh(TEXT("SM_ScrubB"))) { TNWKArt::Place(Set, Set.GetRootComponent(), Row % 2 ? TEXT("SM_ScrubB") : TEXT("SM_ScrubA"), At, FRotator(0, Along * 7.0, 0), FVector(0.24, 0.24, Row % 2 ? 0.24 : 0.36) * Size); }
                else { Set.Add(EShape::Sphere, At + FVector(0, 0, 10 * Size), FVector(28, 28, 30) * Size, Scrub * 1.5f); }
                if (Row % 3 == 2) { Set.Add(EShape::Sphere, At + FVector(6, 4, 24 * Size), FVector(9, 9, 9), FLinearColor(0.46f, 0.05f, 0.06f)); } // Beans in flower.
            }
        }
    };
    const auto Fence = [](ATNWKGreyboxSet& Set, const FVector& From, double Yaw, int32 Bays)
    {
        const FRotator Way(0, Yaw, 0);
        const bool bArt = TNWKArt::Mesh(TEXT("SM_FenceRail")) != nullptr;
        for (int32 Bay = 0; Bay < Bays; ++Bay)
        {
            const FVector At = From + Way.RotateVector(FVector(300.0 * Bay, 0, 0));
            if (bArt) { TNWKArt::Place(Set, Set.GetRootComponent(), TEXT("SM_FenceRail"), At, Way); }
            else { for (const double Rail : { 60.0, 110.0 }) { Set.Add(EShape::Cube, At + Way.RotateVector(FVector(150, 0, Rail)), FVector(300, 8, 11), PaleWood, Way); } }
        }
        if (bArt) { TNWKArt::Place(Set, Set.GetRootComponent(), TEXT("SM_FencePost"), From + Way.RotateVector(FVector(300.0 * Bays, 0, 0)), Way); }
    };
    Rows(*Beds, FVector(-215, -430, 0), 4, 300.0, 5);
    Fence(*Beds, FVector(-430, -880, 0), 0, 1);
    Fence(*Beds, FVector(130, -880, 0), 0, 1);
    ATNWKGreyboxSet* Shed = Make(TEXT("E_Shed"), EpiRoad(3150, 1700), Facing);
    Shed->Add(EShape::Cube, FVector(0, 0, 105), FVector(270, 230, 250), PaleWood, FRotator::ZeroRotator, true);
    for (const double Side : { -1.0, 1.0 }) { Shed->Add(EShape::Cube, FVector(0, Side * 66, 258), FVector(310, 158, 9), DarkWood, FRotator(0, 0, Side * 30.0)); }
    Shed->Add(EShape::Cube, FVector(0, 0, 252), FVector(262, 118, 60), PaleWood);
    Shed->Add(EShape::Cube, FVector(-40, -117, 95), FVector(92, 6, 188), DarkWood);
    Shed->Add(EShape::Cube, FVector(40, 0, 360), FVector(96, 96, 190), PaleWood * 1.15f); // The tower.
    Shed->Add(EShape::Cube, FVector(40, 0, 459), FVector(122, 122, 9), DarkWood);
    Shed->Add(EShape::Cone, FVector(40, 0, 506), FVector(134, 134, 88), DarkWood);
    Shed->Add(EShape::Sphere, FVector(40, 0, 556), FVector(13, 13, 13), EpiOchre);
    ATNWKGreyboxSet* Clock = Make(TEXT("E_Clock"), EpiRoad(3150, 1700), Facing); // It goes up once the post has brought it.
    Clock->Add(EShape::Cylinder, FVector(40, -50, 400), FVector(70, 70, 5), EpiCream, FRotator(0, 0, 90));
    Clock->Add(EShape::Cube, FVector(40, -54, 409), FVector(4, 2, 26), Iron);
    Clock->Add(EShape::Cube, FVector(49, -54, 402), FVector(20, 2, 4), Iron, FRotator(-18, 0, 0));

    // ---- The wash line behind the reading room ----
    ATNWKGreyboxSet* Line = Make(TEXT("E_Line"), EpiWashLine);
    for (const double Side : { -1.0, 1.0 })
    {
        Line->Add(EShape::Cylinder, FVector(0, Side * 262, 108), FVector(12, 12, 220), DarkWood, FRotator::ZeroRotator, true);
        Line->Add(EShape::Cube, FVector(0, Side * 262, 206), FVector(74, 9, 9), DarkWood);
    }
    for (const double Rope : { -30.0, 30.0 }) { Line->Add(EShape::Cube, FVector(Rope, 0, 209), FVector(1.6, 524, 1.6), Paper); }
    const auto Linen = [&Make](FName Id, double Along, const FLinearColor& Colour)
    {
        ATNWKGreyboxSet* Set = Make(Id, EpiWashLine + FVector(-30, Along, 0));
        for (int32 Fold = 0; Fold < 9; ++Fold) // In folds, so it isn't a board.
        {
            Set->Add(EShape::Cube, FVector(Fold % 2 ? 2.2 : -2.2, -62.0 + 15.5 * Fold, 146.0 - (Fold % 3)), FVector(1.2, 17.6, 126), Colour * (Fold % 2 ? 0.94f : 1.0f), FRotator(0, Fold % 2 ? 19.0 : -19.0, 0));
        }
        for (const double Peg : { -62.0, 62.0 }) { Set->Add(EShape::Cube, FVector(0, Peg, 210), FVector(4, 2.4, 9), PaleWood); }
    };
    Linen(TEXT("E_SheetA"), -168.0, FLinearColor(0.72f, 0.72f, 0.70f));
    Linen(TEXT("E_SheetB"), -8.0, FLinearColor(0.70f, 0.68f, 0.62f));
    Linen(TEXT("E_SheetC"), 152.0, FLinearColor(0.44f, 0.52f, 0.60f));
    MakeThing(TEXT("E_Basket"), EpiWashLine + FVector(-150, -220, 0), 0.0f, EShape::Cylinder, FVector(60, 60, 30), PaleWood, TEXT("SM_Washtub"));
    MakeThing(TEXT("E_Folded"), FVector::ZeroVector, 0.0f, EShape::Cube, FVector(34, 52, 12), FLinearColor(0.72f, 0.72f, 0.70f), nullptr);
    // More washing by the houses, where more people live.
    ATNWKGreyboxSet* More = Make(TEXT("E_WashLine2"), FVector(960, 400, 0), 90.0f);
    for (const double Side : { -1.0, 1.0 }) { More->Add(EShape::Cylinder, FVector(Side * 205, 0, 104), FVector(11, 11, 212), DarkWood); }
    More->Add(EShape::Cube, FVector(0, 0, 203), FVector(410, 1.6, 1.6), Paper);
    const FLinearColor Clothes[] = { FLinearColor(0.66f, 0.64f, 0.58f), FLinearColor(0.42f, 0.10f, 0.09f), FLinearColor(0.24f, 0.31f, 0.40f), FLinearColor(0.60f, 0.52f, 0.34f), FLinearColor(0.68f, 0.68f, 0.66f) };
    for (int32 Piece = 0; Piece < 5; ++Piece) // Small shirts, mostly.
    {
        const double Long = Piece % 2 ? 46.0 : 64.0;
        const FVector At(-150.0 + 75.0 * Piece, 0, 202.0 - Long * 0.5);
        More->Add(EShape::Cube, At, FVector(34, 3, Long), Clothes[Piece]);
        if (Piece != 2) { for (const double Arm : { -1.0, 1.0 }) { More->Add(EShape::Cube, At + FVector(Arm * 23, 0, Long * 0.5 - 14), FVector(16, 3, 24), Clothes[Piece] * 0.95f, FRotator(Arm * 14.0, 0, 0)); } }
    }
    More->Cover(0, TEXT("SM_WashLine"));

    // ---- A garden, a tree somebody planted, and what children leave about ----
    ATNWKGreyboxSet* Garden = Make(TEXT("E_Garden"), FVector(1500, 2380, 0));
    Rows(*Garden, FVector(0, 160, 0), 5, 480.0, 8);
    Fence(*Garden, FVector(-330, -390, 0), 0, 2);
    Fence(*Garden, FVector(-330, 270, 0), 0, 2);
    ATNWKGreyboxSet* Tree1910 = Make(TEXT("E_Tree"), FVector(690, 850, 0));
    Tree1910->Add(EShape::Cylinder, FVector(0, 0, 130), FVector(16, 16, 260), Cloth, FRotator::ZeroRotator, true);
    Tree1910->Add(EShape::Sphere, FVector(0, 0, 330), FVector(210, 210, 260), Scrub * 1.4f);
    Tree1910->Cover(0, TEXT("SM_AspenA"), FVector::ZeroVector, FRotator(0, 40, 0), FVector(0.60));
    ATNWKGreyboxSet* Play = Make(TEXT("E_Playthings"), FVector(150, 330, 0));
    for (int32 Square = 0; Square < 7; ++Square) // Hopscotch, scratched out in chalk.
    {
        const bool bPair = Square == 2 || Square == 5;
        for (const double Side : bPair ? TArray<double>({ -26.0, 26.0 }) : TArray<double>({ 0.0 }))
        {
            const FVector Middle(Side, 52.0 * Square, 1.2);
            for (const double Edge : { -24.0, 24.0 })
            {
                Play->Add(EShape::Cube, Middle + FVector(Edge, 0, 0), FVector(2.4, 48, 0.8), Paper);
                Play->Add(EShape::Cube, Middle + FVector(0, Edge, 0), FVector(48, 2.4, 0.8), Paper);
            }
        }
    }
    Play->Add(EShape::Cube, FVector(-150, 60, 17), FVector(58, 34, 16), FLinearColor(0.42f, 0.045f, 0.055f)); // A child's cart.
    for (const FVector2D& Wheel : { FVector2D(-20, -20), FVector2D(20, -20), FVector2D(-20, 20), FVector2D(20, 20) }) { Play->Add(EShape::Cylinder, FVector(-150 + Wheel.X, 60 + Wheel.Y, 9), FVector(18, 18, 3), DarkWood, FRotator(0, 0, 90)); }
    Play->Add(EShape::Cube, FVector(-108, 60, 14), FVector(48, 2.5, 2.5), PaleWood, FRotator(-10, 0, 0));
    ATNWKGreyboxSet* Box = Make(TEXT("E_PostBox"), FVector(985, 700, 0));
    Box->Add(EShape::Cube, FVector(0, 0, 55), FVector(9, 9, 110), DarkWood, FRotator::ZeroRotator, true);
    Box->Add(EShape::Cube, FVector(0, 0, 122), FVector(26, 40, 28), EpiBlue);
    Box->Add(EShape::Cube, FVector(-14, 0, 124), FVector(1.5, 26, 3), Iron);

    // ---- The reading room, finished ----
    if (TNWKArt::Mesh(TEXT("SM_ReadingRoomDone"))) { Make(TEXT("E_RoomDone"), FVector(0, 1200, 0))->Cover(0, TEXT("SM_ReadingRoomDone")); }
    ATNWKGreyboxSet* Books = Make(TEXT("E_Books"), FVector(-20, 1478, 0));
    const FLinearColor Spines[] = { FLinearColor(0.21f, 0.045f, 0.045f), EpiBlue, FLinearColor(0.10f, 0.13f, 0.08f), EpiOchre * 0.7f, FLinearColor(0.30f, 0.27f, 0.21f), FLinearColor(0.055f, 0.05f, 0.05f) };
    Books->Add(EShape::Cube, FVector(0, 14, 98), FVector(190, 3, 196), DarkWood);
    for (const double Side : { -96.0, 96.0 }) { Books->Add(EShape::Cube, FVector(Side, 0, 98), FVector(5, 30, 196), PaleWood); }
    FRandomStream Random(1910);
    for (int32 Shelf = 0; Shelf < 5; ++Shelf)
    {
        Books->Add(EShape::Cube, FVector(0, 0, 10 + 46 * Shelf), FVector(188, 30, 4), PaleWood);
        if (Shelf == 4) { break; }
        for (double Along = -90.0; Along < 78.0;)
        {
            const double Thick = Random.FRandRange(4.0f, 8.5f);
            const double High = Random.FRandRange(24.0f, 36.0f);
            if (Random.FRand() < 0.12f) { Along += 14.0; continue; } // Lent out.
            Books->Add(EShape::Cube, FVector(Along + Thick * 0.5, -1, 12 + 46 * Shelf + High * 0.5), FVector(Thick - 0.6, 20, High), Spines[Random.RandRange(0, UE_ARRAY_COUNT(Spines) - 1)]);
            Along += Thick;
        }
    }
    TNWKSolid::Box(Books->GetRootComponent(), FVector(0, 0, 98), FVector(190, 32, 196));
    ATNWKGreyboxSet* Bench = Make(TEXT("E_Bench"), FVector(350, 1315, 0), 90.0f);
    Bench->Add(EShape::Cube, FVector(0, 0, 43), FVector(180, 38, 6), PaleWood);
    for (const double Side : { -72.0, 72.0 }) { Bench->Add(EShape::Cube, FVector(Side, 0, 20), FVector(8, 34, 40), Wood); }
    Bench->Cover(0, TEXT("SM_Bench"));
    TNWKSolid::Box(Bench->GetRootComponent(), FVector(0, 0, 22), FVector(170, 36, 44));
    ATNWKGreyboxSet* Bowls = Make(TEXT("E_Bowls"), FVector(-262, 1470, 106));
    ATNWKGreyboxSet* Stack = Make(TEXT("E_BowlStack"), FVector::ZeroVector);
    for (ATNWKGreyboxSet* Each : { Bowls, Stack })
    {
        for (int32 Bowl = 0; Bowl < 5; ++Bowl)
        {
            const int32 From = Each->Mark();
            Each->Add(EShape::Cylinder, FVector(0, 0, 3 + 3.2 * Bowl), FVector(18, 18, 4), Cloth);
            Each->Cover(From, TEXT("SM_Bowl"), FVector(0, 0, 3.2 * Bowl), FRotator(0, 40.0 * Bowl, 0));
        }
    }
    ATNWKGreyboxSet* Ledge = Make(TEXT("E_Ledge"), FVector(-250, 1472, 104));
    Ledge->Add(EShape::Cube, FVector::ZeroVector, FVector(100, 24, 3), Wood);
    for (const double Side : { -34.0, 34.0 }) { Ledge->Add(EShape::Cube, FVector(Side, 7, -10), FVector(4, 9, 18), Wood); }
    for (int32 Cup = 0; Cup < 3; ++Cup)
    {
        const int32 From = Ledge->Mark();
        Ledge->Add(EShape::Cylinder, FVector(18 + 12 * Cup, 0, 6), FVector(7, 7, 9), Iron);
        Ledge->Cover(From, TEXT("SM_Cup"), FVector(18 + 12 * Cup, 0, 1.5), FRotator(0, 100.0 * Cup, 0));
    }
    MakeThing(TEXT("E_Cup"), EpiCupShelf, 160.0f, EShape::Cylinder, FVector(8, 8, 9), Iron * 2.0f, TEXT("SM_Cup"));
    ATNWKGreyboxSet* Shim = Make(TEXT("E_Shim"), FVector::ZeroVector);
    Shim->Add(EShape::Cube, FVector(0, 0, 1.4), FVector(11, 10, 2.8), DarkWood * 1.6f);
    Shim->AttachToActor(Table, FAttachmentTransformRules::KeepRelativeTransform);
    Shim->SetActorRelativeLocation(FVector(80, 31, 0));
    // The issue, once it is out: pinned up by the calendar.
    ATNWKGreyboxSet* Issue = Make(TEXT("E_Issue"), FVector(305, 1487, 152));
    Issue->Add(EShape::Cube, FVector::ZeroVector, FVector(62, 1.2, 86), Paper);
    Issue->Add(EShape::Cube, FVector(0, -1, 30), FVector(54, 0.6, 0.8), Iron);
    EpiLetters(*Issue, LOCTEXT("IssueHead", "BLACK CREEK, 1891"), FVector(0, -1.2, 35), -90.0, 5.6f);
    EpiLetters(*Issue, LOCTEXT("IssueAda", "ADA DUARTE"), FVector(0, -1.2, 21), -90.0, 8.4f);
    EpiLetters(*Issue, LOCTEXT("IssueNames", "Abel Kells\nRafael Ortega\nInés Ortega"), FVector(0, -1.2, 5), -90.0, 5.0f);
    EpiLetters(*Issue, LOCTEXT("IssueBody", "Ordered by Gideon Harker.\nThe east door was barred\nby Amos Rook,\nwho later opened it."), FVector(0, -1.2, -22), -90.0, 3.9f);

    // ---- The table laid: a bowl, a cup and a stool for each person there ----
    for (int32 Place = 0; Place < UE_ARRAY_COUNT(EpiSeats); ++Place)
    {
        const FEpiSeat& Seat = EpiSeats[Place];
        const FVector In = FRotator(0, Seat.Yaw, 0).Vector();
        ATNWKGreyboxSet* Set = Make(FName(*FString::Printf(TEXT("E_Place%d"), Place)), Seat.At);
        const FVector Bowl = In * 57.0 + FVector(0, 0, 75.5);
        int32 From = Set->Mark();
        Set->Add(EShape::Cylinder, Bowl + FVector(0, 0, 2.5), FVector(18, 18, 5), Cloth);
        Set->Cover(From, TEXT("SM_Bowl"), Bowl);
        From = Set->Mark();
        const FVector CupAt = Bowl + FRotator(0, Seat.Yaw + 90.0f, 0).Vector() * 15.0;
        Set->Add(EShape::Cylinder, CupAt + FVector(0, 0, 4.5), FVector(7, 7, 9), Iron);
        Set->Cover(From, TEXT("SM_Cup"), CupAt, FRotator(0, 70.0 * Place, 0));
        From = Set->Mark();
        Set->Add(EShape::Cylinder, FVector(0, 0, 21), FVector(34, 34, 42), DarkWood);
        Set->Cover(From, TEXT("SM_Stool"), FVector::ZeroVector, FRotator(0, 33.0 * Place, 0));
    }
    MakeThing(TEXT("E_Pot"), FPlaces::TableHome + FVector(0, 0, 75.5), 0.0f, EShape::Cylinder, FVector(32, 32, 20), Iron, TEXT("SM_StewPot"));

    // ---- Inside the print shop ----
    MakeRoom(TEXT("E_Shop"), EpiShop, FVector(700, 560, 300), TEXT("SM_PrintShop"));
    const auto Solid = [this](FName Id, const FVector& Size) { TNWKSolid::Box(Thing(Id)->GetRootComponent(), FVector(0, 0, Size.Z * 0.5), Size); };
    MakeThing(TEXT("E_Press"), EpiPress, 0.0f, EShape::Cube, FVector(100, 80, 155), Iron, TEXT("SM_PressWhole"));
    Solid(TEXT("E_Press"), FVector(100, 86, 155));
    MakeThing(TEXT("E_CaseA"), EpiCaseA, 0.0f, EShape::Cube, FVector(90, 60, 105), DarkWood, TEXT("SM_TypeCase"));
    MakeThing(TEXT("E_CaseB"), EpiCaseB, 0.0f, EShape::Cube, FVector(90, 60, 105), DarkWood, TEXT("SM_TypeCase"));
    for (const TCHAR* Case : { TEXT("E_CaseA"), TEXT("E_CaseB") }) { Solid(Case, FVector(88, 60, 105)); }
    MakeThing(TEXT("E_Desk"), EpiDesk, 0.0f, EShape::Cube, FVector(150, 70, 76), Wood, EpiMesh({ TEXT("SM_OfficeTable"), TEXT("SM_LawDesk") }));
    Solid(TEXT("E_Desk"), FVector(130, 66, 76));
    MakeThing(TEXT("E_Side"), EpiSide, 90.0f, EShape::Cube, FVector(120, 60, 76), Wood, EpiMesh({ TEXT("SM_OfficeTable"), TEXT("SM_SheriffDesk") }));
    Solid(TEXT("E_Side"), FVector(118, 60, 76));
    MakeThing(TEXT("E_ShopStove"), EpiShop + FVector(300, -215, 0), 0.0f, EShape::Cylinder, FVector(44, 44, 95), Iron, EpiMesh({ TEXT("SM_StoveSmall"), TEXT("SM_Stove") }));
    MakeThing(TEXT("E_Papers1"), EpiShop + FVector(130, 236, 0), 12.0f, EShape::Cube, FVector(44, 32, 46), Paper, TEXT("SM_NewspaperStack"));
    MakeThing(TEXT("E_Papers2"), EpiShop + FVector(-318, -210, 0), 82.0f, EShape::Cube, FVector(44, 32, 34), Paper, TEXT("SM_PaperBundle"));
    MakeThing(TEXT("E_Trial"), EpiDesk + FVector(-46, 0, 76), -8.0f, EShape::Cube, FVector(24, 32, 5), Paper, TEXT("SM_PaperBundle"));
    MakeThing(TEXT("E_LetterBook"), EpiSide + FVector(4, -30, 76), 80.0f, EShape::Cube, FVector(44, 32, 4), Paper, TEXT("SM_LedgerOpen"));
    MakeThing(TEXT("E_Roster"), EpiSide + FVector(0, 32, 76), 100.0f, EShape::Cube, FVector(24, 32, 0.6), Paper, TEXT("SM_PrintedSheet"));
    MakeThing(TEXT("E_Notes"), EpiDesk + FVector(44, -4, 76), 14.0f, EShape::Cube, FVector(20, 28, 2.4), FLinearColor(0.60f, 0.55f, 0.42f), nullptr);
    ATNWKGreyboxSet* Tray = Make(TEXT("E_Tray"), EpiDesk + FVector(0, 10, 76));
    Tray->Add(EShape::Cube, FVector(0, 0, 2), FVector(34, 24, 4), DarkWood);
    ATNWKGreyboxSet* Spike = Make(TEXT("E_Spike"), EpiSide + FVector(6, 2, 76));
    Spike->Add(EShape::Cylinder, FVector(0, 0, 1.5), FVector(13, 13, 3), Iron);
    Spike->Add(EShape::Cone, FVector(0, 0, 12), FVector(2.4, 2.4, 22), Iron);
    MakeThing(TEXT("E_Slip"), FVector::ZeroVector, 0.0f, EShape::Cube, FVector(11, 24, 0.6), Paper, nullptr);
    MakeThing(TEXT("E_PencilCup"), EpiDesk + FVector(-20, -14, 76), 0.0f, EShape::Cylinder, FVector(8, 8, 9), Iron * 2.0f, TEXT("SM_PencilCup"));
    if (!TNWKArt::Mesh(TEXT("SM_PencilCup")))
    {
        ATNWKGreyboxSet* Pencils = Thing(TEXT("E_PencilCup"));
        Pencils->Cover(0, TEXT("SM_Cup"));
        for (int32 Pencil = 0; Pencil < 5; ++Pencil) { Pencils->Add(EShape::Cylinder, FVector(FMath::Cos(Pencil * 1.3) * 2.0, FMath::Sin(Pencil * 1.3) * 2.0, 11), FVector(0.9, 0.9, 17), Pencil % 2 ? EpiOchre : FLinearColor(0.42f, 0.045f, 0.055f), FRotator(9.0 * FMath::Cos(Pencil * 1.3), 0, 9.0 * FMath::Sin(Pencil * 1.3))); }
    }
    // The line being set, on the rail over the cases.
    ATNWKGreyboxSet* Rail = Make(TEXT("E_Setting"), EpiShop + FVector(-205, 262, 172));
    Rail->Add(EShape::Cube, FVector::ZeroVector, FVector(236, 4, 40), Paper);
    Rail->Add(EShape::Cube, FVector(0, -1, -22), FVector(244, 8, 5), DarkWood);
    EpiLetters(*Rail, FText::GetEmpty(), FVector(0, -2.6, 0), -90.0, 25.0f);
    // The proof, over the bench: nine lines, and the pencil.
    ATNWKGreyboxSet* Proof = Make(TEXT("E_Proof"), EpiShop + FVector(235, 270, 172));
    Proof->Add(EShape::Cube, FVector::ZeroVector, FVector(150, 1.4, 164), Paper);
    const float Sizes[EpiProofLines] = { 10.0f, 17.0f, 8.0f, 7.6f, 7.6f, 7.6f, 7.6f, 7.6f, 5.6f };
    const double Heights[EpiProofLines] = { 70.0, 49.0, 29.0, 9.0, -6.0, -21.0, -36.0, -51.0, -70.0 };
    for (int32 Each = 0; Each < EpiProofLines; ++Each) { EpiLetters(*Proof, FText::GetEmpty(), FVector(0, -1.6, Heights[Each]), -90.0, Sizes[Each]); }
    ATNWKGreyboxSet* Mark = Make(TEXT("E_Mark"), EpiShop + FVector(235, 267.6, 172));
    const FLinearColor Pencil(0.45f, 0.03f, 0.05f);
    Mark->Add(EShape::Cube, FVector(-70, 0, -14), FVector(1.8, 0.6, 46), Pencil);
    for (const double End : { 9.0, -37.0 }) { Mark->Add(EShape::Cube, FVector(-66, 0, End), FVector(9, 0.6, 1.8), Pencil); }
    Mark->Add(EShape::Cube, FVector(0, 0, -57), FVector(112, 0.6, 1.8), Pencil);

    // ---- What people carry ----
    ATNWKGreyboxSet* Sacks = Make(TEXT("E_Sacks"), FVector::ZeroVector);
    for (int32 Bag = 0; Bag < 4; ++Bag)
    {
        const FVector At(-98 + 46 * Bag, Bag % 2 ? 24 : -26, 84);
        const int32 From = Sacks->Mark();
        Sacks->Add(EShape::Sphere, At + FVector(0, 0, 20), FVector(52, 62, 42), Cloth);
        Sacks->Cover(From, TEXT("SM_FlourSack"), At, FRotator(0, 70.0 * Bag, 0));
    }
    Sacks->AttachToActor(Wagon, FAttachmentTransformRules::KeepRelativeTransform);
    ATNWKGreyboxSet* Satchel = Make(TEXT("E_Satchel"), FVector::ZeroVector);
    const FLinearColor Leather(0.105f, 0.060f, 0.062f), Flap(0.135f, 0.080f, 0.080f);
    Satchel->Add(EShape::Cube, FVector::ZeroVector, FVector(30, 9, 21), Leather);
    Satchel->Add(EShape::Cube, FVector(0, 1.2, 4.5), FVector(31, 9.4, 13), Flap);
    Satchel->Add(EShape::Cube, FVector(0, 6, -2), FVector(4, 1, 5), EpiOchre);
    Satchel->Add(EShape::Cube, FVector(2, -9, 36), FVector(3.4, 1.4, 58), Leather, FRotator(0, 0, 24)); // The strap, up to her shoulder.
    MakeThing(TEXT("E_Parcel"), FVector::ZeroVector, 20.0f, EShape::Cube, FVector(42, 30, 24), FLinearColor(0.40f, 0.29f, 0.17f), nullptr);
    MakeThing(TEXT("E_Papers"), FVector::ZeroVector, 0.0f, EShape::Cube, FVector(24, 32, 3), Paper, TEXT("SM_PaperBundle"));
    ATNWKGreyboxSet* Rifle = Make(TEXT("E_Rifle"), FVector::ZeroVector);
    Rifle->Add(EShape::Cube, FVector(0, 0, 18), FVector(4, 10, 36), DarkWood * 1.6f);
    Rifle->Add(EShape::Cylinder, FVector(0, 0, 72), FVector(3, 3, 76), Iron);

    // ---- Horses that nobody rides: Silas's, and three greys ----
    const auto Loose = [this, &Make](FName Id, const FLinearColor& Coat, const FString& Art)
    {
        ATNWKGreyboxSet* Set = Make(Id, FVector(0, -90000, 0));
        UTNWKGreyboxFigure* Body = NewObject<UTNWKGreyboxFigure>(Set);
        Body->SetupAttachment(Set->GetRootComponent());
        Body->RegisterComponent();
        Body->BuildHorse(Coat, Art);
    };
    Loose(TEXT("E_SilasHorse"), FLinearColor(0.16f, 0.10f, 0.06f), TEXT("HorseDark"));
    for (const TCHAR* Mare : { TEXT("E_Mare0"), TEXT("E_Mare1"), TEXT("E_Mare2") }) { Loose(Mare, FLinearColor(0.36f, 0.36f, 0.35f), EpiFigure({ TEXT("HorseGrey"), TEXT("TeamGrey") })); }
    ATNWKGreyboxSet* Pole = Make(TEXT("E_CorralGate"), EpiCorralGate, 96.0f);
    for (const double High : { 60.0, 88.0, 116.0 }) { Pole->Add(EShape::Cube, FVector(338, 0, High), FVector(672, 8, 11), PaleWood); }
    Pole->Add(EShape::Cube, FVector(338, 0, 88), FVector(12, 9, 70), Wood);
    Pole->Add(EShape::Cube, FVector(668, 0, 88), FVector(12, 9, 70), Wood);

    // Somebody of 1910 nods when they speak, under whatever name the line has them.
    Conversations->GetScheduler().OnLineStarted.AddWeakLambda(this, [this](const FTNWKLineEvent& Event)
    {
        EpiSpeaker = IsEpilogue() && Event.Speaker != Lead ? Person(Event.Speaker) : nullptr;
        if (!IsEpilogue()) { EpiFacing = nullptr; }
        else if (EpiSpeaker.IsValid()) { EpiFacing = EpiSpeaker; }
    });
    Conversations->GetScheduler().OnLineEnded.AddWeakLambda(this, [](const FTNWKLineEvent&) { EpiSpeaker = nullptr; });
    FTimerHandle Nods;
    GetWorldTimerManager().SetTimer(Nods, FTimerDelegate::CreateWeakLambda(this, []() { if (EpiSpeaker.IsValid()) { EpiSpeaker->GetFigure()->SetSpeaking(true); } }), 0.15f, true);

    // The camera comes round to Nell's shoulder while somebody in front of her talks, so she never stands between them and the player.
    FWorldDelegates::OnWorldPostActorTick.AddWeakLambda(this, [this](UWorld* World, ELevelTick, float DeltaSeconds)
    {
        if (World != GetWorld() || RunningMission.IsNone() || !Story.IsValid() || !EpiFacing.IsValid()) { return; }
        ATNWKPlayerCharacter* Nell = Player();
        const ATNWKPlayerController* PC = Controller();
        if (!Nell || !PC || !PC->PlayerCameraManager || !IsTalking(LatestTalk) || bPlayerSeated || !bHasControl || SinceLook < 2.0f || Nell->GetHorse() || Goal.MoveTo.IsSet()) { return; }
        const FVector To = EpiFacing->GetActorLocation() - Nell->GetActorLocation();
        if (EpiFacing->IsHidden() || To.Size2D() > 620.0) { return; }
        const float Straight = static_cast<float>(To.Rotation().Yaw);
        const float Off = FMath::FindDeltaAngleDegrees(Straight, static_cast<float>(PC->PlayerCameraManager->GetCameraRotation().Yaw));
        const float Want = Off < 0.0f ? -33.0f : 33.0f;
        if (FMath::Abs(Off) > 29.0f && FMath::Abs(Off) < 44.0f) { return; }
        FTNWKPlayerInputFrame Turn;
        Turn.bInvertAlreadyApplied = true;
        Turn.LookMouseDegrees.X = FMath::Clamp((Want - Off) * 2.2f, -62.0f, 62.0f) * DeltaSeconds;
        Nell->GetGameplayCamera()->AddLookInput(Turn);
    });

    DressE();
}

void ATNWKOpeningDirector::DressE()
{
    if (!Things.Contains(TEXT("E_Gate"))) { return; }
    const bool bNow = IsEpilogue();
    const int32 Home = EpiHomeOf(FlagOf(TEXT("c6_02.mercy_status")));
    for (const TCHAR* Id : EpiTown) { ShowThing(Id, bNow); }
    ShowThing(TEXT("E_BoardOwned"), bNow && Home == 0);
    ShowThing(TEXT("E_BoardLeased"), bNow && Home == 1);
    ShowThing(TEXT("E_BoardLark"), bNow && Home == 2);
    ShowThing(TEXT("E_ShutHouse"), bNow && Home == 1);
    ShowThing(TEXT("E_WashLine2"), bNow && Home != 1); // Fewer people, less washing.
    ShowThing(TEXT("E_Clock"), bNow && IsDone(TEXT("E01")));
    ShowThing(TEXT("E_Issue"), bNow && IsDone(TEXT("E02")));
    for (const TCHAR* Id : EpiProps)
    {
        if (ATNWKGreyboxSet* Prop = Thing(Id); Prop && Prop->GetAttachParentActor() != Wagon) { Prop->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform); }
        ShowThing(Id, false);
    }
    PlaceThing(TEXT("E_Cup"), EpiCupShelf, 160.0f);
    ShowThing(TEXT("E_Cup"), bNow && !IsDone(TEXT("E04")));
    ShowThing(TEXT("E_PencilCup"), bNow && IsDone(TEXT("E04")));
    if (Things.Contains(TEXT("E_RoomDone"))) { ShowThing(TEXT("E_RoomDone"), bNow); }
    if (bNow && PressWhole)
    {
        // The press has a room of its own now.
        for (ATNWKGreyboxSet* Each : { PressWhole.Get(), PressFrame.Get(), TypeCase.Get(), Sheet.Get() }) { Each->SetActorHiddenInGame(true); }
        for (ATNWKGreyboxSet* Each : PressPieces) { Each->SetActorHiddenInGame(true); }
    }

    // What the finished room has no use for: the boards over its windows, the chalk on its floor, Amos's bedroll. Only what is
    // hidden here is ever shown again.
    static const FName Away(TEXT("EpilogueAway"));
    const bool bDone = Things.Contains(TEXT("E_RoomDone"));
    for (TActorIterator<ATNWKGreyboxSet> It(GetWorld()); It; ++It)
    {
        if (It->GetActorLocation().Size2D() > 3000.0) { continue; }
        TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
        for (UStaticMeshComponent* Part : Parts)
        {
            const UStaticMesh* Mesh = Part->GetStaticMesh();
            const FName Name = Mesh ? Mesh->GetFName() : NAME_None;
            if (Name != FName(TEXT("SM_ChalkPress")) && Name != FName(TEXT("SM_Bedroll")) && Name != FName(TEXT("SM_WindowBoards")) && !(bDone && Name == FName(TEXT("SM_ReadingRoom")))) { continue; }
            if (*It == Things.FindRef(TEXT("E_ShutHouse"))) { continue; }
            if (bNow && Part->IsVisible() && !Part->ComponentTags.Contains(Away))
            {
                Part->ComponentTags.Add(Away);
                Part->SetVisibility(false);
            }
            else if (!bNow && Part->ComponentTags.Contains(Away))
            {
                Part->ComponentTags.Remove(Away);
                Part->SetVisibility(true);
            }
        }
    }

    // A voice comes from whoever answers to the name this year.
    for (const TCHAR* Name : { TEXT("rosa"), TEXT("tom"), TEXT("june"), TEXT("nathan"), TEXT("archie"), TEXT("silas"), TEXT("bertha"), TEXT("tomas"), TEXT("rider") })
    {
        if (ATNWKGreyboxPerson* Someone = Person(Name); Someone && Lead != FName(Name)) { Conversations->RegisterParticipant(Name, Someone); }
        else if (bNow) { if (ATNWKGreyboxPerson* Only = Person(FName(FString(Name) + TEXT("_1910")))) { Conversations->RegisterParticipant(Name, Only); } }
    }

    // Nell at twenty-nine, once she is drawn.
    const FName Nell(TEXT("nell")), Young(TEXT("nell_1903")), Grown(TEXT("nell_1910"));
    if (ATNWKPlayerCharacter* Body = Player(); Body && LeadFigures.Contains(Nell) && TNWKArt::Figure(TEXT("Nell1910")))
    {
        if (bNow && !LeadFigures.Contains(Grown))
        {
            UTNWKGreyboxFigure* Figure = NewObject<UTNWKGreyboxFigure>(Body);
            Figure->SetupAttachment(Body->GetRootComponent());
            Figure->SetRelativeLocation(FVector(0, 0, -88));
            Figure->RegisterComponent();
            Figure->BuildPerson(FLinearColor(0.30f, 0.29f, 0.27f), false, true, 0.95f, TEXT("Nell1910"));
            Figure->SetVisibility(false, true);
            LeadFigures.Add(Young, LeadFigures.FindRef(Nell));
            LeadFigures.Add(Grown, Figure);
        }
        if (const FName Wanted = bNow ? Grown : Young; LeadFigures.Contains(Wanted) && LeadFigures.FindRef(Nell) != LeadFigures.FindRef(Wanted))
        {
            LeadFigures.Add(Nell, LeadFigures.FindRef(Wanted));
            if (Lead == Nell)
            {
                if (PlayerFigure) { PlayerFigure->SetVisibility(false, true); }
                PlayerFigure = LeadFigures.FindRef(Nell);
                PlayerFigure->SetVisibility(true, true);
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------
// E01 Seven Years of Mail

void ATNWKOpeningDirector::BuildE01(FName Stage)
{
    const int32 Home = EpiHomeOf(FlagOf(TEXT("c6_02.mercy_status")));
    ATNWKGreyboxPerson* June = Person(TEXT("june"));
    ATNWKGreyboxPerson* Archie = Person(TEXT("archie"));
    ATNWKGreyboxPerson* Rosa = Person(TEXT("rosa"));
    const FVector Stop = EpiRoad(4050);

    // Up on the bench beside Rosa, wherever the wagon is.
    const auto OnBench = [this]()
    {
        const FTransform Under = Wagon->GetActorTransform();
        Player()->SetActorLocationAndRotation(Under.TransformPosition(FVector(100, 28, 70)) + FVector(0, 0, 88), FRotator(0, Under.Rotator().Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
    };
    const auto ClimbUp = [this, OnBench]()
    {
        SeatPlayer(Wagon->GetActorLocation(), static_cast<float>(Wagon->GetActorRotation().Yaw));
        OnBench();
        Escort = [OnBench](float) { OnBench(); };
        FaceCamera();
    };
    const auto Drive = [this, OnBench](TArray<FVector> Way)
    {
        Escort = [this, OnBench, Way = MoveTemp(Way), Next = MakeShared<int32>(1)](float DeltaSeconds)
        {
            const FVector At = Wagon->GetActorLocation();
            while (*Next < Way.Num() - 1 && FVector::Dist2D(At, Way[*Next]) < 430.0) { ++*Next; }
            double Left = FVector::Dist2D(At, Way[*Next]);
            for (int32 Index = *Next + 1; Index < Way.Num(); ++Index) { Left += FVector::Dist2D(Way[Index - 1], Way[Index]); }
            const float Speed = Wagon->GetSpeed();
            Wagon->SetTargetSpeed(Left <= FMath::Square(Speed) / 440.0 + 40.0 ? 0.0f : 430.0f);
            float Yaw = static_cast<float>(Wagon->GetActorRotation().Yaw);
            if (Left > 160.0) { Yaw = FMath::FixedTurn(Yaw, static_cast<float>((Way[*Next] - At).Rotation().Yaw), 34.0f * DeltaSeconds * FMath::Min(1.0f, Speed / 200.0f)); }
            FTNWKPlayerInputFrame Turn; // The view goes round with the team, as it would for anybody sitting there.
            Turn.bInvertAlreadyApplied = true;
            Turn.LookMouseDegrees.X = FMath::FindDeltaAngleDegrees(static_cast<float>(Wagon->GetActorRotation().Yaw), Yaw);
            Player()->GetGameplayCamera()->AddLookInput(Turn);
            const FTNWKValleyShape& Land = FTNWKValleyShape::Get();
            const FVector Ahead = FRotator(0, Yaw, 0).Vector() * 160.0;
            const double Fore = Land.HeightAt(At.X + Ahead.X, At.Y + Ahead.Y);
            const double Aft = Land.HeightAt(At.X - Ahead.X, At.Y - Ahead.Y);
            Wagon->SetActorLocationAndRotation(FVector(At.X, At.Y, (Fore + Aft) * 0.5), FRotator(FMath::RadiansToDegrees(FMath::Atan2(Fore - Aft, 320.0)), Yaw, 0));
            OnBench();
        };
    };
    const auto Halted = [this](const FVector& At) { return Wagon->GetSpeed() < 1.0f && FVector::Dist2D(Wagon->GetActorLocation(), At) < 320.0; };
    const auto Wear = [this]()
    {
        ATNWKGreyboxSet* Bag = Thing(TEXT("E_Satchel"));
        ShowThing(TEXT("E_Satchel"), true);
        Bag->SetActorEnableCollision(false);
        Bag->AttachToComponent(Player()->GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
        Bag->SetActorRelativeLocation(FVector(-6, 25, -4));
        Bag->SetActorRelativeRotation(FRotator(0, 8, 0));
    };
    const auto Town = [this]()
    {
        Door->SetActorLocationAndRotation(FPlaces::Doorway + FVector(-44, 21, 0), FRotator(0, 176, 0));
        ShowPerson(TEXT("nathan"), FVector(-640, 740, 0), -120.0f);
        ShowPerson(TEXT("tom"), FPlaces::Fire + FVector(-120, 60, 0), 180.0f);
    };

    if (Stage == TEXT("arrive"))
    {
        StageMercy(false, true);
        SetTime(9, 10);
        Town();
        const FVector From = EpiRoad(11600);
        Wagon->SetActorLocationAndRotation(From, FRotator(0, (Stop - From).Rotation().Yaw, 0));
        ShowThing(TEXT("E_Sacks"), true);
        Rosa->SetActorHiddenInGame(false);
        Wagon->Seat(Rosa, 0);
        ShowPerson(TEXT("june"), EpiRoad(4120, 610), 200.0f);
        ShowPerson(TEXT("archie"), EpiRoad(3300, 1380), 200.0f);
        ClimbUp();

        const FText Ride = Home == 2 ? LOCTEXT("RideLark", "Ride home to Lark Siding with Rosa and the post") : LOCTEXT("RideMercy", "Ride home to Mercy with Rosa and the post");
        Add(Do([this, Drive, Stop, From]()
        {
            Drive({ From, EpiRoad(8000), Stop });
            Caption(LOCTEXT("NellNow", "[Nell Duarte is twenty-nine. She prints the paper, and brings in the post that complains about it.]"), 6.0f);
        }));
        Add(Until(Ride, [Waited = MakeShared<float>(0.0f)](float DeltaSeconds) { return (*Waited += DeltaSeconds) > 5.0f; }));
        Add(Say({ TEXT("e01_rosa_0010"), TEXT("e01_nell_0010"), TEXT("e01_rosa_0020"), TEXT("e01_nell_0020"), TEXT("e01_rosa_0030"), TEXT("e01_nell_0030"), TEXT("e01_rosa_0040") }));
        Add(Until(FText(), [Halted, Stop](float) { return Halted(Stop); }));
        const FText Post = LOCTEXT("PricePost", "The Prices' cottage. Take June her post");
        Add(UseOn(Post, Wagon, FVector(-20, 40, 110), LOCTEXT("FindPost", "Find June's letters in the sack"), 330.0f, 70.0));
        Add(Do([this, June]()
        {
            Escort = nullptr;
            const FVector Down = Wagon->GetActorTransform().TransformPosition(FVector(110, 175, 0));
            StandPlayer(FTNWKValleyShape::Get().On(Down.X, Down.Y), static_cast<float>((June->GetActorLocation() - Down).Rotation().Yaw));
            June->LookAt(Player());
        }));
        Add(TurnToPerson(TEXT("june")));
        Add(UseOn(Post, June, FVector(0, 0, 100), LOCTEXT("GiveJune", "Give June her post"), 200.0f, 125.0));
        Add(Say({ TEXT("e01_june_0010"), TEXT("e01_nell_0040"), TEXT("e01_june_0020"), TEXT("e01_nell_0050"), TEXT("e01_june_0030") }));
        Add(UseOn(LOCTEXT("BackUp", "Climb back up beside Rosa"), Wagon, FVector(110, 90, 100), LOCTEXT("ClimbUp", "Climb up"), 250.0f, 90.0));
        Add(Do([this, ClimbUp, Archie]()
        {
            ClimbUp();
            const FVector By = Wagon->GetActorTransform().TransformPosition(FVector(255, 175, 0));
            Archie->WalkTo(FTNWKValleyShape::Get().On(By.X, By.Y), 380.0f);
        }));
        Add(Until(FText(), [this, Archie, Waited = MakeShared<float>(0.0f)](float DeltaSeconds)
        {
            if (Archie->IsWalking() && (*Waited += DeltaSeconds) < 9.0f) { return false; }
            Archie->LookAt(Player());
            return true;
        }));
        Add(Say({ TEXT("e01_archie_0010"), TEXT("e01_nell_0060"), TEXT("e01_archie_0020"), TEXT("e01_nell_0070") }));
        Add(Do([this, Archie, Drive, Stop]()
        {
            Archie->Sit(FVector::ZeroVector, 0.0f, 40.0f);
            Archie->AttachToActor(Wagon, FAttachmentTransformRules::KeepRelativeTransform);
            Archie->SetActorRelativeLocation(FVector(-96, -44, 40));
            Archie->SetActorRelativeRotation(FRotator(0, 180, 0));
            Drive({ Wagon->GetActorLocation(), EpiRoad(1500), EpiRoad(0), EpiGate, FVector(-1600, 1500, 0), EpiWagonStop });
        }));
        Add(Until(Ride, [this](float) { return FVector::Dist2D(Wagon->GetActorLocation(), EpiGate) < 1500.0; }));
        Add(Say(Home == 2 ? TArray<FName>({ TEXT("e01_rosa_0070"), TEXT("e01_nell_0100") }) : Home == 1 ? TArray<FName>({ TEXT("e01_rosa_0060"), TEXT("e01_nell_0090") }) : TArray<FName>({ TEXT("e01_rosa_0050"), TEXT("e01_nell_0080") })));
        Add(Until(FText(), [Halted](float) { return Halted(EpiWagonStop); }));
        Add(Say({ TEXT("e01_rosa_0080"), TEXT("e01_nell_0110"), TEXT("e01_rosa_0090") }));
        Add(UseOn(LOCTEXT("GetPost", "Get down with the post"), Wagon, FVector(-40, 40, 110), LOCTEXT("TakeBag", "Take the post bag"), 330.0f, 70.0));
    }
    else if (Stage == TEXT("rounds"))
    {
        if (CoverApi->IsCovered())
        {
            StageMercy(false, true);
            SetTime(9, 40);
            Town();
            Wagon->SetActorLocationAndRotation(EpiWagonStop, FRotator(0, -90, 0));
            ShowThing(TEXT("E_Sacks"), true);
            Archie->SetActorHiddenInGame(false);
            Rosa->SetActorHiddenInGame(false);
            bCameraStale = true;
        }
        Add(Do([this, Rosa, Archie, Wear]()
        {
            Escort = nullptr;
            const FTransform Under = Wagon->GetActorTransform();
            StandPlayer(FVector(Under.TransformPosition(FVector(110, 190, 0)) * FVector(1, 1, 0)), 40.0f);
            FaceCamera();
            Rosa->Place(Under.TransformPosition(FVector(330, -130, 0)) * FVector(1, 1, 0), 0.0f);
            Archie->Place(Under.TransformPosition(FVector(-190, 90, 0)) * FVector(1, 1, 0), 60.0f);
            Archie->WalkTo(FVector(40, 760, 0), 170.0f);
            Wear();
        }));
        // Four calls, three of them in any order.
        struct FCall { FTNWKOpeningTarget Target; TArray<FName> Lines; FName Leaves; };
        const TSharedRef<TArray<FCall>> Calls = MakeShared<TArray<FCall>>();
        {
            FCall& Nathan = Calls->AddDefaulted_GetRef();
            Nathan.Target.On = Person(TEXT("nathan"));
            Nathan.Target.Location = FVector(0, 0, 100);
            Nathan.Target.Verb = LOCTEXT("GiveNathan", "Give Nathan his parcel");
            Nathan.Target.ArrowAbove = 125.0;
            Nathan.Lines = { TEXT("e01_nathan_0010"), TEXT("e01_nell_0120"), TEXT("e01_nathan_0020"), TEXT("e01_nell_0130") };
            Nathan.Leaves = TEXT("E_Parcel");
            FCall& Tom = Calls->AddDefaulted_GetRef();
            Tom.Target.On = Person(TEXT("tom"));
            Tom.Target.Location = FVector(0, 0, 100);
            Tom.Target.Verb = LOCTEXT("GiveTom", "Give Tom his letter");
            Tom.Target.ArrowAbove = 125.0;
            Tom.Lines = { TEXT("e01_nell_0140"), TEXT("e01_tom_0010"), TEXT("e01_nell_0150"), TEXT("e01_tom_0020") };
            FCall& Row = Calls->AddDefaulted_GetRef();
            Row.Target.Location = Thing(TEXT("E_PostBox"))->GetActorLocation() + FVector(0, 0, 120);
            Row.Target.Verb = Home == 1 ? LOCTEXT("TryBox", "Look in the box") : LOCTEXT("FillBox", "Put the letters in the box");
            Row.Lines = { Home == 2 ? FName(TEXT("e01_nell_0180")) : Home == 1 ? FName(TEXT("e01_nell_0170")) : FName(TEXT("e01_nell_0160")) };
        }
        const TSharedRef<TFunction<void()>> Next = MakeShared<TFunction<void()>>();
        *Next = [this, Calls, Archie, Weak = TWeakPtr<TFunction<void()>>(Next)]()
        {
            if (Calls->IsEmpty())
            {
                Add(Do([Archie]() { Archie->WalkTo(FVector(-310, 1180, 0), 170.0f); }));
                Add(Use(LOCTEXT("LastPost", "Take what is left to the reading room"), FVector(-150, 1190, 90), LOCTEXT("EmptyBag", "Empty the bag on the table"), 0.0f, 190.0f));
                Add(Do([this, Archie]()
                {
                    ShowThing(TEXT("E_Satchel"), false);
                    PlaceThing(TEXT("E_Papers"), FPlaces::TableHome + FVector(8, 6, 76), 30.0f);
                    Archie->Place(FVector(-310, 1190, 0), 0.0f);
                    Archie->LookAt(Player());
                }));
                Add(Say({ TEXT("e01_archie_0030"), TEXT("e01_nell_0190"), TEXT("e01_archie_0040"), TEXT("e01_nell_0200") }));
                Add(Use(LOCTEXT("PutAway", "Put the string back on the shelf"), EpiCupShelf + FVector(20, -40, 0), LOCTEXT("PutString", "Put the string away"), 0.0f, 170.0f));
                Add(Do([this]() { Caption(LOCTEXT("CupSeen", "[Amos's cup is on the shelf. Nobody has moved it, and nobody has made anything of it.]"), 5.0f); }));
                Add(Wait(4.0f));
                Add(Say({ TEXT("e01_archie_0050"), TEXT("e01_nell_0210") }));
                Add(Wait(1.0f));
                return;
            }
            TArray<FTNWKOpeningTarget> Targets;
            for (const FCall& Each : *Calls) { Targets.Add(Each.Target); }
            const FText Round = Calls->Num() == 3 ? LOCTEXT("RoundAll", "Deliver the post: Nathan at the print shop, Tom at the fire, and the houses") : LOCTEXT("RoundMore", "Deliver the rest of the post");
            Add(UseOneOf(Round, Targets, [this, Calls, Again = Weak.Pin()](int32 Option)
            {
                const FCall Done = (*Calls)[Option];
                Calls->RemoveAt(Option);
                if (!Done.Leaves.IsNone() && Done.Target.On.IsValid())
                {
                    const FVector By = Done.Target.Place() * FVector(1, 1, 0) + FVector(55, -35, 0);
                    PlaceThing(Done.Leaves, By, 20.0f);
                }
                Add(Say(Done.Lines));
                (*Again)();
            }));
        };
        (*Next)();
    }
}

// ---------------------------------------------------------------------------------------------------------------
// E02 The Whole Account

void ATNWKOpeningDirector::BuildE02(FName Stage)
{
    ATNWKGreyboxPerson* Bertha = Person(TEXT("bertha"));
    ATNWKGreyboxPerson* Archie = Person(TEXT("archie"));
    ATNWKGreyboxPerson* Tomas = Person(TEXT("tomas"));

    const auto InShop = [this](int32 Hour)
    {
        StageMercy(false, true);
        SetTime(Hour, 20);
        PlacePlayer(EpiShop + FVector(105, -40, 0), 118.0f);
        ShowPerson(TEXT("archie"), EpiShop + FVector(-20, -30, 0), 0.0f)->LookAt(Player());
    };
    // The line on the rail, and the proof on the wall.
    const auto SetRail = [this](const FText& Words) { if (UTextRenderComponent* Letters = Thing(TEXT("E_Setting"))->FindComponentByClass<UTextRenderComponent>()) { Letters->SetText(Words); } };
    const auto Pull = [this](int32 Version)
    {
        const bool bCore = FlagOf(TEXT("c4_05.provable")) == TEXT("core");
        const FText Head = LOCTEXT("ProofHead", "BLACK CREEK, 1891"), Ada = LOCTEXT("ProofAda", "ADA DUARTE"), Names = LOCTEXT("ProofNames", "Abel Kells · Rafael Ortega · Inés Ortega"), Order = LOCTEXT("ProofOrder", "Ordered by Gideon Harker.");
        const FText Foot = bCore ? LOCTEXT("ProofFootCore", "Space is kept for the names not yet proved.") : LOCTEXT("ProofFoot", "Rebuilt by Beatrice Ward and the people of Mercy.");
        const FText First[EpiProofLines] = { Head, Ada, Names, Order, LOCTEXT("Rescue1", "Amos Rook opened the east door."), LOCTEXT("Rescue2", "He went back through the smoke."), LOCTEXT("Rescue3", "He carried a child of ten out alive."), LOCTEXT("Bar1", "He had barred the door himself."), Foot };
        const FText Second[EpiProofLines] = { Head, Ada, Names, Order, LOCTEXT("Bar2", "The east door was barred by Amos Rook,"), LOCTEXT("Rescue4", "who later opened it."), FText(), FText(), Foot };
        ATNWKGreyboxSet* Proof = Thing(TEXT("E_Proof"));
        ShowThing(TEXT("E_Proof"), true);
        ShowThing(TEXT("E_Mark"), false);
        TInlineComponentArray<UTextRenderComponent*> Lines(Proof);
        for (int32 Line = 0; Line < Lines.Num() && Line < EpiProofLines; ++Line) { Lines[Line]->SetText(Version == 1 ? First[Line] : Second[Line]); }
        Sound->PlayAt(ETNWKSynthSound::Paper, EpiPress + FVector(0, 0, 110), 0.7f);
    };
    // Lines that wait to see what the player does.
    const auto SayOf = [this](TFunction<TArray<FName>()> Which)
    {
        FTNWKOpeningStep Step;
        const TSharedRef<FTNWKConversationHandle> Handle = MakeShared<FTNWKConversationHandle>();
        Step.Begin = [this, Handle, Which = MoveTemp(Which)]()
        {
            const TArray<FName> Lines = Which();
            if (!Lines.IsEmpty()) { *Handle = Talk(Lines); }
        };
        Step.Tick = [this, Handle](float) { return !IsTalking(*Handle); };
        return Step;
    };

    if (Stage == TEXT("interviews"))
    {
        StageMercy(false, true);
        Door->SetActorLocationAndRotation(FPlaces::Doorway + FVector(-44, 21, 0), FRotator(0, 176, 0));
        SetTime(10, 30);
        for (const TCHAR* Each : { TEXT("E_SheetA"), TEXT("E_SheetB"), TEXT("E_SheetC") }) { ShowThing(Each, false); }
        PlaceThing(TEXT("E_Basket"), EpiWashLine + FVector(-165, -240, 0), 0.0f);
        ShowPerson(TEXT("bertha"), EpiWashLine + FVector(-95, 60, 0), -140.0f)->LookAt(Player());
        Tomas->SetActorHiddenInGame(false);
        Tomas->Sit(FVector(335, 1300, 0), 180.0f);
        ShowPerson(TEXT("rosa"), FPlaces::MercyWagon + FVector(190, 120, 0), 0.0f);
        PlacePlayer(EpiWashLine + FVector(-260, -380, 0), 60.0f);

        const FText Wash = LOCTEXT("Wash", "Help Bertha Kells hang the washing, and hear her out");
        const FVector Basket = EpiWashLine + FVector(-165, -240, 30);
        const auto Hang = [this, Wash, Basket](const TCHAR* Linen, double Along)
        {
            Add(Use(Wash, Basket, LOCTEXT("TakeSheet", "Take a sheet"), 0.0f, 170.0f));
            Add(TakeUp(Thing(TEXT("E_Folded")), FVector(34, 0, 6)));
            Add(Use(Wash, EpiWashLine + FVector(-60, Along, 170), LOCTEXT("HangSheet", "Peg it out"), 1.2f, 170.0f));
            Add(Do([this, Linen]()
            {
                bCarrying = false;
                Thing(TEXT("E_Folded"))->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
                ShowThing(TEXT("E_Folded"), false);
                ShowThing(Linen, true);
                Sound->PlayAt(ETNWKSynthSound::Paper, Thing(Linen)->GetActorLocation() + FVector(0, 0, 150), 0.4f, 0.7f);
            }));
        };
        Add(Say({ TEXT("e02_nell_0010"), TEXT("e02_bertha_0010") }));
        Hang(TEXT("E_SheetA"), -168.0);
        Add(Say({ TEXT("e02_nell_0020"), TEXT("e02_bertha_0020"), TEXT("e02_nell_0030"), TEXT("e02_bertha_0030") }));
        Hang(TEXT("E_SheetC"), 152.0);
        Add(Say({ TEXT("e02_nell_0040"), TEXT("e02_bertha_0040"), TEXT("e02_nell_0050") }));
        Add(Use(LOCTEXT("ToTomas", "Tomás Ortega is waiting in the reading room. Go in to him"), FVector(230, 1290, 70), LOCTEXT("SitBy", "Take out your notebook"), 0.0f, 150.0f));
        Add(Do([this, Tomas]() { Tomas->LookAt(Player()); }));
        Add(TurnToPerson(TEXT("tomas")));
        Add(Say({ TEXT("e02_tomas_0010"), TEXT("e02_nell_0060"), TEXT("e02_tomas_0020") }));
        Add(Choose({ LOCTEXT("AskStood", "Ask where the cousin was standing"), LOCTEXT("AskSaw", "Ask what Tomás saw himself") }, [this](int32 Option)
        {
            Add(Option == 0 ? Say({ TEXT("e02_nell_0070"), TEXT("e02_tomas_0030") }) : Say({ TEXT("e02_nell_0080"), TEXT("e02_tomas_0040") }));
            Add(Say({ TEXT("e02_nell_0090"), TEXT("e02_tomas_0050"), TEXT("e02_nell_0100") }));
            Add(Wait(0.6f));
        }));
    }
    else if (Stage == TEXT("verify"))
    {
        if (CoverApi->IsCovered()) { InShop(15); }
        else
        {
            FTNWKCoverCard Card;
            Card.Kind = ETNWKCoverCardKind::Dated;
            Card.Title = LOCTEXT("ShopTitle", "The Print Shop");
            Card.Line = LOCTEXT("ShopLine", "What can be proved, that afternoon");
            Add(Cover(Card, [InShop]() { InShop(15); }));
        }
        Add(Do([this]() { Caption(LOCTEXT("ShopNow", "[Nell's own print shop, next door to the reading room. Archie is the apprentice.]"), 4.5f); }));
        Add(Wait(1.5f));
        const FVector Trial = EpiDesk + FVector(-46, 0, 80), Notes = EpiDesk + FVector(44, -4, 80), Book = EpiSide + FVector(4, -30, 80), Roster = EpiSide + FVector(0, 32, 80);
        const auto Read = [this](const FText& Objective, const FVector& At, const FText& Verb, const FText& Found)
        {
            Add(Use(Objective, At, Verb, 0.8f, 165.0f));
            Add(Do([this, At, Found]()
            {
                Sound->PlayAt(ETNWKSynthSound::Paper, At, 0.5f);
                Caption(Found, 4.6f);
            }));
            Add(Wait(3.8f));
        };
        const auto Slip = [this]()
        {
            Add(TakeUp(Thing(TEXT("E_Slip")), FVector(40, 0, 18)));
        };
        const TSharedRef<int32> Put = MakeShared<int32>(0);
        const auto Judge = [this, Put]()
        {
            FTNWKOpeningTarget Print, Leave;
            Print.Location = EpiDesk + FVector(0, 0, 84);
            Print.Verb = LOCTEXT("PutTray", "Put it in the tray, to print");
            Print.Range = 165.0f;
            Leave.Location = EpiSide + FVector(6, 0, 84);
            Leave.Verb = LOCTEXT("PutSpike", "Put it on the spike, to leave out");
            Leave.Range = 165.0f;
            Add(UseOneOf(LOCTEXT("Judge", "Does it go in? Print it from the tray, or leave it on the spike"), { Print, Leave }, [this, Put](int32 Option)
            {
                *Put = Option;
                bCarrying = false;
                PlaceThing(TEXT("E_Slip"), Option == 0 ? EpiDesk + FVector(0, 10, 81) : EpiSide + FVector(6, 2, 86), 60.0f);
            }));
        };
        const auto MoveTo = [this](bool bTray) // Where it belongs, if it went to the other.
        {
            Add(Do([this, bTray]() { PlaceThing(TEXT("E_Slip"), bTray ? EpiDesk + FVector(0, 10, 81) : EpiSide + FVector(6, 2, 86), 60.0f); }));
        };
        const FText Check = LOCTEXT("Check", "Check the first claim against the papers");
        Add(Say({ TEXT("e02_nell_0110"), TEXT("e02_archie_0010") }));
        Slip();
        Read(Check, Trial, LOCTEXT("ReadTrial", "Read the trial record"), LOCTEXT("TrialSays", "[The trial record, 1904. Asked who gave the order, Amos Rook said: \"Gideon Harker.\" Under oath.]"));
        Read(FText(), Book, LOCTEXT("ReadBook", "Read Moody's letter-book"), LOCTEXT("BookSays", "[Ezra Moody's copy of the company letter-book. The order to hold the doors is in it, over Harker's name.]"));
        Judge();
        MoveTo(true);
        Add(Say({ TEXT("e02_nell_0120"), TEXT("e02_archie_0020") }));
        Slip();
        Read(LOCTEXT("Check2", "Check the second claim against the papers"), Notes, LOCTEXT("ReadNotes", "Read your notes"), LOCTEXT("NotesSay", "[Your notes. Tomás's cousin says it, every Christmas. He was at the store with Tomás.]"));
        Read(FText(), Trial, LOCTEXT("ReadTrial", "Read the trial record"), LOCTEXT("TrialSilent", "[The trial record. Nobody else said it. Nobody was asked.]"));
        Judge();
        MoveTo(false);
        Add(Say({ TEXT("e02_nell_0130"), TEXT("e02_archie_0030") }));
        Slip();
        Read(LOCTEXT("Check3", "Check the third claim against the papers"), Roster, LOCTEXT("ReadRoster", "Read the duty roster"), LOCTEXT("RosterSays", "[Duty roster, the night of the fire. East door: A. Rook. The R is made like a four.]"));
        Read(FText(), Notes, LOCTEXT("ReadNotes", "Read your notes"), LOCTEXT("NotesBertha", "[Your notes. Bertha Kells saw him do it. So did he, and he said so under oath.]"));
        Judge();
        Add(SayOf([Put]() { return *Put == 0 ? TArray<FName>() : TArray<FName>({ TEXT("e02_archie_0040"), TEXT("e02_nell_0140") }); }));
        MoveTo(true);
        Add(Say({ TEXT("e02_archie_0050"), TEXT("e02_nell_0150") }));
    }
    else if (Stage == TEXT("typeset"))
    {
        if (CoverApi->IsCovered()) { InShop(16); }
        SetRail(FText());
        const FText Set = LOCTEXT("SetAda", "Set the first name in type, a letter at a time");
        const FVector CaseA = EpiCaseA + FVector(0, -40, 100), CaseB = EpiCaseB + FVector(0, -40, 100);
        const auto Letter = [this, Set, SetRail](const FVector& From, const FText& Verb, const FText& Shows)
        {
            Add(Use(Set, From, Verb, 0.5f, 118.0f));
            Add(Do([this, From, SetRail, Shows]()
            {
                SetRail(Shows);
                Sound->PlayAt(ETNWKSynthSound::Click, From, 0.5f);
            }));
        };
        Add(Do([this, Archie]()
        {
            ShowThing(TEXT("E_Slip"), false);
            Archie->WalkTo(EpiShop + FVector(-40, 62, 0), 130.0f);
        }));
        Letter(CaseA, LOCTEXT("TypeA", "Take the capital A"), FText::FromString(TEXT("A")));
        Add(Say({ TEXT("e02_archie_0060"), TEXT("e02_nell_0160") }));
        {
            FTNWKOpeningTarget Right, Wrong;
            Right.Location = CaseB;
            Right.Verb = LOCTEXT("TypeD", "Take the d");
            Wrong.Location = CaseA;
            Wrong.Verb = LOCTEXT("TypeB", "Take the b");
            Right.Range = Wrong.Range = 112.0f;
            const TSharedRef<bool> bWrong = MakeShared<bool>(false);
            Add(UseOneOf(LOCTEXT("SetD", "Now the d. Type lies in the case backwards, so look twice"), { Right, Wrong }, [this, bWrong, SetRail](int32 Option)
            {
                *bWrong = Option == 1;
                SetRail(FText::FromString(Option == 1 ? TEXT("Ab") : TEXT("Ad")));
                Sound->PlayAt(ETNWKSynthSound::Click, EpiCaseB + FVector(0, 0, 100), 0.5f);
            }));
            Add(SayOf([bWrong]() { return *bWrong ? TArray<FName>({ TEXT("e02_archie_0070"), TEXT("e02_nell_0170") }) : TArray<FName>(); }));
            Add(Do([SetRail]() { SetRail(FText::FromString(TEXT("Ad"))); }));
        }
        Letter(CaseA, LOCTEXT("TypeA2", "Take the a"), FText::FromString(TEXT("Ada")));
        Letter(CaseB, LOCTEXT("TypeDuarte", "Set Duarte"), FText::FromString(TEXT("Ada Duarte")));
        Add(Say({ TEXT("e02_archie_0080"), TEXT("e02_nell_0180") }));
        Add(Use(LOCTEXT("CutMark", "Cut a mark for the e in Inés"), EpiDesk + FVector(0, -30, 90), LOCTEXT("CutIt", "Cut it from a spare e"), 1.8f, 165.0f));
        Add(Do([this, SetRail]()
        {
            SetRail(LOCTEXT("RailInes", "Inés Ortega"));
            Sound->PlayAt(ETNWKSynthSound::Scrape, EpiDesk + FVector(0, 0, 80), 0.3f, 1.4f);
        }));
        const FText Proof = LOCTEXT("PullProof", "Pull a proof on the press");
        Add(Use(Proof, EpiPress + FVector(0, -45, 105), LOCTEXT("InkForme", "Ink the forme"), 1.4f, 165.0f));
        Add(Use(Proof, EpiPress + FVector(0, -45, 105), LOCTEXT("PullBar", "Pull the bar"), 1.2f, 165.0f));
        Add(Do([Pull]() { Pull(1); }));
        Add(Wait(1.2f));
    }
    else if (Stage == TEXT("revise"))
    {
        const auto Reading = [this, Pull, Archie, Bertha](bool bCovered)
        {
            if (bCovered) { Pull(1); }
            ShowPerson(TEXT("bertha"), EpiShop + FVector(275, 60, 0), 120.0f)->LookAt(Thing(TEXT("E_Proof")));
            Archie->Place(EpiShop + FVector(-50, 40, 0), 30.0f);
            PlacePlayer(EpiShop + FVector(130, -60, 0), 62.0f);
        };
        if (CoverApi->IsCovered())
        {
            InShop(10);
            Reading(true);
        }
        else
        {
            FTNWKCoverCard Card;
            Card.Kind = ETNWKCoverCardKind::Dated;
            Card.Title = LOCTEXT("ProofTitle", "The First Proof");
            Card.Line = LOCTEXT("ProofLine", "The next morning");
            Add(Cover(Card, [InShop, Reading]()
            {
                InShop(10);
                Reading(true);
            }));
        }
        Add(Use(LOCTEXT("ShowBertha", "Look at the proof with Bertha"), EpiDesk + FVector(0, 0, 100), LOCTEXT("LookProof", "Read it with her"), 0.0f, 190.0f));
        Add(Do([this]()
        {
            ShowThing(TEXT("E_Mark"), true); // Her pencil, down the side of it.
            Sound->PlayAt(ETNWKSynthSound::Paper, EpiDesk + FVector(0, 100, 150), 0.4f, 1.5f);
        }));
        Add(Wait(1.0f));
        Add(Do([Bertha, this]() { Bertha->LookAt(Player()); }));
        Add(Say({ TEXT("e02_bertha_0050"), TEXT("e02_nell_0190"), TEXT("e02_bertha_0060") }));
        const FText Cut = LOCTEXT("CutLines", "Take the lines that make too much of him out of the type");
        const auto Lift = [this, Cut](const FText& Verb, const FText& Line)
        {
            Add(Use(Cut, EpiPress + FVector(0, -45, 100), Verb, 1.1f, 165.0f));
            Add(Do([this, Line]()
            {
                Sound->PlayAt(ETNWKSynthSound::Click, EpiPress + FVector(0, 0, 100), 0.6f, 0.8f);
                Caption(Line, 3.5f);
            }));
            Add(Wait(1.6f));
        };
        Lift(LOCTEXT("LiftOne", "Lift out a line"), LOCTEXT("GoneOne", "[Out: \"He went back through the smoke.\"]"));
        Lift(LOCTEXT("LiftTwo", "Lift out another"), LOCTEXT("GoneTwo", "[Out: \"He carried a child of ten out alive.\" The child leaves it out herself.]"));
        Add(Say({ TEXT("e02_nell_0200") }));
        Add(Use(LOCTEXT("BarFirst", "Move the line about the bar to the top"), EpiPress + FVector(0, -45, 100), LOCTEXT("MoveBar", "Set it first"), 1.2f, 165.0f));
        Add(Say({ TEXT("e02_bertha_0070"), TEXT("e02_nell_0210"), TEXT("e02_bertha_0080") }));
        Add(Use(LOCTEXT("LockForme", "Lock the forme and print the page"), EpiPress + FVector(0, -45, 100), LOCTEXT("LockIt", "Lock the forme"), 1.4f, 165.0f));
        Add(Do([Pull]() { Pull(2); }));
        Add(TurnTo(EpiDesk + FVector(0, 100, 0)));
        Add(Say({ TEXT("e02_nell_0220") }));
        FTNWKCoverCard Out;
        Out.Kind = ETNWKCoverCardKind::Dated;
        Out.Title = LOCTEXT("ThursdayTitle", "Thursday");
        Out.Line = LOCTEXT("ThursdayLine", "The day the paper comes out");
        Add(Cover(Out, [this, Tomas]()
        {
            StageMercy(false, true);
            Door->SetActorLocationAndRotation(FPlaces::Doorway + FVector(-44, 21, 0), FRotator(0, 176, 0));
            SetTime(11, 0);
            PlacePlayer(FVector(215, 1215, 0), 82.0f);
            ShowPerson(TEXT("tomas"), FVector(140, 1395, 0), 20.0f)->LookAt(Player());
            ShowPerson(TEXT("bertha"), FVector(75, 1330, 0), 10.0f)->LookAt(Player());
            ShowPerson(TEXT("archie"), FVector(100, 1250, 0), 20.0f)->LookAt(Player());
            TakeUp(Thing(TEXT("E_Papers")), FVector(38, 0, 6)).Begin();
        }));
        Add(Use(LOCTEXT("PinUp", "Pin the page up where people can read it"), FVector(305, 1470, 140), LOCTEXT("PinIt", "Pin it up"), 1.4f, 180.0f));
        Add(Do([this, Tomas]()
        {
            bCarrying = false;
            ShowThing(TEXT("E_Papers"), false);
            ShowThing(TEXT("E_Issue"), true);
            Sound->PlayAt(ETNWKSynthSound::Paper, FVector(305, 1470, 150), 0.6f);
            Tomas->WalkTo(FVector(222, 1440, 0), 120.0f);
        }));
        Add(Wait(1.6f));
        Add(Do([this, Tomas]() { Tomas->LookAt(Thing(TEXT("E_Issue"))); }));
        Add(Say({ TEXT("e02_tomas_0060"), TEXT("e02_archie_0090"), TEXT("e02_bertha_0090") }));
        Add(Wait(1.5f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// E03 No Errand for the Dead

void ATNWKOpeningDirector::BuildE03(FName Stage)
{
    const FTNWKValleyShape& Land = FTNWKValleyShape::Get();
    const FVector Town = FPlaces::CountySeat;
    const FVector Meet = Town + FVector(-40, -7050, 0);
    ATNWKGreyboxPerson* Silas = Person(TEXT("silas"));
    ATNWKGreyboxPerson* Tomas = Person(TEXT("tomas"));
    ATNWKGreyboxPerson* Riders[] = { Person(TEXT("rider")), Person(TEXT("rider_b")) };
    const auto Carry = [this]()
    {
        ATNWKGreyboxSet* Bag = Thing(TEXT("E_Satchel"));
        ShowThing(TEXT("E_Satchel"), true);
        Bag->SetActorEnableCollision(false);
        Bag->AttachToComponent(Player()->GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
        Bag->SetActorRelativeLocation(FVector(-6, 25, -4));
        Bag->SetActorRelativeRotation(FRotator(0, 8, 0));
    };
    const auto Mounted = [this](ATNWKGreyboxPerson* Rider, const FVector& At, float Yaw)
    {
        Rider->SetActorHiddenInGame(false);
        Rider->Place(At, Yaw);
        Rider->SetOnHorse(true);
    };

    if (Stage == TEXT("silas"))
    {
        StageMercy(false, true);
        SetTime(16, 10);
        PlacePlayer(Meet + FVector(110, -760, 0), 100.0f);
        PlaceHorse(Meet + FVector(420, -900, 0), 90.0f);
        ShowPerson(TEXT("silas"), Meet, -80.0f)->LookAt(Player());
        PlaceThing(TEXT("E_SilasHorse"), Meet + FVector(-250, 190, 0), 40.0f);
        ShowThing(TEXT("E_Rifle"), true);
        Thing(TEXT("E_Rifle"))->AttachToActor(Silas, FAttachmentTransformRules::KeepRelativeTransform);
        Thing(TEXT("E_Rifle"))->SetActorRelativeLocation(FVector(20, 40, 0)); // Butt on the ground, his hand by it.
        Thing(TEXT("E_Rifle"))->SetActorRelativeRotation(FRotator(6, 0, 4));

        Add(UseOn(LOCTEXT("ToSilas", "Hear Silas out. He asked to meet on the Blackwater road"), Silas, FVector(0, 0, 100), LOCTEXT("TalkSilas", "Talk to Silas"), 230.0f, 125.0));
        Add(Say({ TEXT("e03_silas_0010"), TEXT("e03_nell_0010"), TEXT("e03_silas_0020"), TEXT("e03_nell_0020") }));
        Add(UseOn(LOCTEXT("ReadList", "Read the paper he is holding"), Silas, FVector(30, 0, 110), LOCTEXT("ReadIt", "Read it through"), 220.0f, 115.0));
        Add(Do([this]()
        {
            Sound->PlayAt(ETNWKSynthSound::Paper, PlayerLocation() + FVector(0, 0, 40), 0.6f);
            Caption(LOCTEXT("ListSays", "[A list of what the company took from Black Creek families, and who signed it over. She knows the names. One hand signed them all.]"), 6.5f);
        }));
        Add(Wait(4.5f));
        Add(Say({ TEXT("e03_nell_0030"), TEXT("e03_silas_0030"), TEXT("e03_nell_0040"), TEXT("e03_silas_0040"), TEXT("e03_nell_0050") }));
        Add(Choose({ LOCTEXT("Persuade", "Ask him to come with you"), LOCTEXT("Confront", "Tell him to hand it over") }, [this, Silas, Carry](int32 Option)
        {
            Missions->ChooseApproach(Option == 0 ? FName(TEXT("persuade")) : FName(TEXT("confront")));
            Add(Option == 0 ? Say({ TEXT("e03_nell_0060"), TEXT("e03_silas_0050"), TEXT("e03_nell_0070"), TEXT("e03_silas_0060") }) : Say({ TEXT("e03_nell_0080"), TEXT("e03_silas_0070"), TEXT("e03_nell_0090"), TEXT("e03_silas_0080") }));
            Add(UseOn(LOCTEXT("TakeList", "Take the paper from him"), Silas, FVector(30, 0, 110), LOCTEXT("TakeIt", "Take it"), 220.0f, 115.0));
            Add(Do([this, Carry]()
            {
                Carry();
                Sound->PlayAt(ETNWKSynthSound::Paper, PlayerLocation() + FVector(0, 0, 40), 0.5f);
            }));
            Add(Say({ TEXT("e03_silas_0090") }));
        }));
    }
    else if (Stage == TEXT("deliver"))
    {
        const bool bWithHer = FlagOf(TEXT("e03.approach")) != TEXT("confront");
        if (CoverApi->IsCovered())
        {
            StageMercy(false, true);
            SetTime(16, 20);
            PlacePlayer(Meet + FVector(150, -140, 0), 90.0f);
            PlaceHorse(Meet + FVector(420, -240, 0), 90.0f);
            ShowPerson(TEXT("silas"), Meet + FVector(-60, 0, 0), 0.0f)->LookAt(Player());
            Carry();
        }
        const FVector Street = Town + FVector(40, 500, 0);
        Add(MountUp(LOCTEXT("MountPapers", "Mount up. The people he took from have a lawyer in Blackwater")));
        Add(Do([this, bWithHer, Silas, Mounted, Riders0 = Riders[0], Riders1 = Riders[1]]()
        {
            const FVector Here = PlayerLocation() * FVector(1, 1, 0);
            ShowThing(TEXT("E_Rifle"), false);
            if (bWithHer)
            {
                ShowThing(TEXT("E_SilasHorse"), false);
                Mounted(Silas, Here + FVector(-330, -240, 0), 90.0f);
            }
            // Out of the brush behind her.
            Mounted(Riders0, Here + FVector(-620, -2350, 0), 80.0f);
            Mounted(Riders1, Here + FVector(520, -2600, 0), 95.0f);
            Sound->PlayAt(ETNWKSynthSound::Hoof, Here + FVector(0, -1200, 60), 0.6f, 1.2f);
        }));
        struct FChase { float Age = 0.0f; float Held = 0.0f; bool bShouted = false; bool bStood = false; bool bWarned = false; bool bLost = false; double StoodAt = 0.0; };
        const TSharedRef<FChase> Chase = MakeShared<FChase>();
        Add(Until(LOCTEXT("Outride", "Two of his men are behind you. Outride them to Blackwater"), [this, Chase, bWithHer, Silas, Street, Town, Riders0 = Riders[0], Riders1 = Riders[1]](float DeltaSeconds)
        {
            const FVector Here = PlayerLocation() * FVector(1, 1, 0);
            const double Pace = Horse->GetVelocity().Size2D();
            Chase->Age += DeltaSeconds;
            ShowMarker(0, Street + FVector(0, 0, 330));
            Goal.MoveTo = Street;
            Goal.StopWithin = 200.0f;
            if (!Chase->bShouted && Chase->Age > 2.4f)
            {
                Chase->bShouted = true;
                Talk({ TEXT("e03_rider_0010"), TEXT("e03_nell_0100") });
            }
            // Silas goes with her half the way, then turns his horse across theirs.
            if (bWithHer && !Chase->bStood)
            {
                Silas->WalkTo(Here + FVector(-300, -160, 0), static_cast<float>(FMath::Clamp(Pace + (Here.Y - 160 - Silas->GetActorLocation().Y) * 0.9, 120.0, 1300.0)));
                if (Here.Y > Town.Y - 3900.0)
                {
                    Chase->bStood = true;
                    Chase->StoodAt = Silas->GetActorLocation().Y;
                    Silas->WalkTo(FVector(Town.X - 60.0, Chase->StoodAt + 260.0, 0), 420.0f);
                    Talk({ TEXT("e03_silas_0100") });
                }
            }
            if (Chase->bStood && !Silas->IsWalking()) { Silas->LookAt(Riders0); }
            double Nearest = 1.0e6;
            int32 Index = 0;
            for (ATNWKGreyboxPerson* Rider : { Riders0, Riders1 })
            {
                const double Side = Index++ == 0 ? -170.0 : 190.0;
                const FVector At = Rider->GetActorLocation();
                // In the street, with people looking, they pull up; and a man on a horse in the road is a man on a horse in the road.
                const double Last = Chase->bStood ? Chase->StoodAt - 420.0 : Town.Y - 1300.0;
                if (At.Y > Last - 60.0)
                {
                    Rider->StandStill();
                    Rider->LookAt(Chase->bStood ? static_cast<const AActor*>(Silas) : Player());
                    continue;
                }
                const double Behind = FVector::Dist2D(Here, At);
                Nearest = FMath::Min(Nearest, Behind);
                const double Want = Pace > 420.0 ? Pace + (Behind - 760.0) * 0.55 : FMath::Clamp((Behind - 150.0) * 1.1, 0.0, 640.0);
                Rider->WalkTo(FVector(Here.X + Side, FMath::Min(Here.Y - 90.0, Last), 0), static_cast<float>(FMath::Clamp(Want, 90.0, 1350.0)));
            }
            Chase->Held = Nearest < 330.0 && Here.Y < Town.Y - 1200.0 ? Chase->Held + DeltaSeconds : FMath::Max(0.0f, Chase->Held - DeltaSeconds);
            if (Chase->Held > 0.6f && !Chase->bWarned)
            {
                Chase->bWarned = true;
                Caption(LOCTEXT("AtBridle", "[One of them has a hand out for her bridle. Ride!]"), 3.0f);
            }
            if (Chase->Held > 3.6f && !Chase->bLost)
            {
                Chase->bLost = true;
                HideMarkers();
                Missions->RaiseFailure(TEXT("nell_incapacitated")); // Out of the saddle, and the papers gone: again, from the road.
                return false;
            }
            if (Chase->bLost || FVector::Dist2D(Here, Street) > 380.0 || IsTalking(LatestTalk)) { return false; }
            HideMarkers();
            return true;
        }));
        Add(GetDown(LOCTEXT("DownPike", "Get down outside the lawyer's")));
        Add(Use(LOCTEXT("ToPike", "Take the paper in to Harriet Pike"), Town + FVector(-560, 900, 120), LOCTEXT("GoIn", "Go in"), 0.0f, 250.0f));
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("PikeTitle", "Harriet Pike");
        Card.Line = LOCTEXT("PikeLine", "Counsel for the Black Creek claimants");
        Add(Cover(Card, [this]()
        {
            StageMercy(false, true);
            SetTime(16, 50);
            const FVector In = FPlaces::PikeRoom;
            PlacePlayer(In + FVector(-95, -150, 0), 70.0f);
            ShowPerson(TEXT("pike"), In, 0.0f)->Sit(In + FVector(0, 172, 0), -90.0f);
            ShowPerson(TEXT("tomas"), In + FVector(150, -10, 0), 130.0f)->LookAt(Player());
        }));
        Add(Do([this]() { Caption(LOCTEXT("TomasThere", "[Tomás Ortega came in on the freight wagon. Rafael was his brother.]"), 4.5f); }));
        Add(Say({ TEXT("e03_pike_0010"), TEXT("e03_nell_0110"), TEXT("e03_pike_0020") }));
        Add(Choose({ LOCTEXT("ToTomasFirst", "Give the paper to Tomás first"), LOCTEXT("ToPikeFirst", "Give the paper to Pike first") }, [this](int32 Option)
        {
            const FVector In = FPlaces::PikeRoom;
            Add(Say({ Option == 0 ? FName(TEXT("e03_nell_0120")) : FName(TEXT("e03_nell_0130")) }));
            Add(Option == 0 ? UseOn(LOCTEXT("HandOver", "Hand the paper over"), Person(TEXT("tomas")), FVector(20, 0, 105), LOCTEXT("GiveIt", "Give it to him"), 210.0f, 120.0)
                : Use(LOCTEXT("HandOver", "Hand the paper over"), In + FVector(-40, 80, 85), LOCTEXT("LayIt", "Lay it on her desk"), 0.0f, 190.0f));
            Add(Do([this, In]()
            {
                PlaceThing(TEXT("E_Papers"), In + FVector(-30, 78, 77), 170.0f);
                Sound->PlayAt(ETNWKSynthSound::Paper, In + FVector(0, 80, 80), 0.6f);
            }));
            Add(Say({ TEXT("e03_tomas_0010"), TEXT("e03_pike_0030"), TEXT("e03_tomas_0020"), TEXT("e03_pike_0040") }));
            Add(Use(LOCTEXT("TakeOrder", "Take the order Pike has written out"), In + FVector(40, 70, 85), LOCTEXT("PickOrder", "Take it"), 0.0f, 200.0f));
            Add(Say({ TEXT("e03_pike_0050"), TEXT("e03_nell_0140"), TEXT("e03_pike_0060") }));
            Add(Use(LOCTEXT("GoGet", "Go and get his horses"), In + FVector(0, -245, 110), LOCTEXT("GoOut", "Go out"), 0.0f, 170.0f));
        }));
    }
    else if (Stage == TEXT("recover"))
    {
        const FVector Block = Land.On(9100, -3480);
        enum : int32 { Grazing, Following, Penned };
        const TSharedRef<TArray<FEpiMare>> Herd = MakeShared<TArray<FEpiMare>>();
        const TSharedRef<int32> Mode = MakeShared<int32>(Grazing);
        for (const FVector2D& At : { FVector2D(16300, -3080), FVector2D(15700, -3700), FVector2D(15050, -3260) })
        {
            FEpiMare& Mare = Herd->AddDefaulted_GetRef();
            Mare.At = Mare.Home = Land.On(At.X, At.Y);
            Mare.Yaw = static_cast<float>(FMath::Fmod(At.X * 0.7, 360.0));
        }
        // One rider beside another, over whatever the ground does.
        const auto Beside = [this](ATNWKGreyboxPerson* Rider, const FVector2D& Offset)
        {
            const float Yaw = static_cast<float>(Horse->GetActorRotation().Yaw);
            const FVector Want = PlayerLocation() + FRotator(0, Yaw, 0).RotateVector(FVector(Offset.X, Offset.Y, 0));
            const double Away = FVector::Dist2D(Want, Rider->GetActorLocation());
            if (Away > 130.0) { Rider->WalkTo(Want, static_cast<float>(FMath::Clamp(Away * 1.1, 150.0, 1250.0))); }
        };
        const auto Ground = [](ATNWKGreyboxPerson* Rider)
        {
            const FVector At = Rider->GetActorLocation();
            Rider->SetActorLocation(FVector(At.X, At.Y, FTNWKValleyShape::Get().HeightAt(At.X, At.Y)));
        };
        const auto MoveHerd = [this, Herd, Mode](float DeltaSeconds)
        {
            const FTNWKValleyShape& Valley = FTNWKValleyShape::Get();
            const FVector Here = PlayerLocation();
            const FRotator Heading(0, Horse->GetActorRotation().Yaw, 0);
            const double Pace = Horse->GetVelocity().Size2D();
            for (int32 Index = 0; Index < Herd->Num(); ++Index)
            {
                FEpiMare& Mare = (*Herd)[Index];
                TOptional<FVector> To;
                double Most = 0.0;
                const double Away = FVector::Dist2D(Here, Mare.At);
                if (*Mode == Penned)
                {
                    if (!Mare.Way.IsEmpty() && FVector::Dist2D(Mare.At, Mare.Way[0]) < 70.0) { Mare.Way.RemoveAt(0); }
                    if (!Mare.Way.IsEmpty()) { To = Mare.Way[0]; Most = 330.0; }
                }
                else if (Mare.bFollows)
                {
                    const FVector Slot = Here + Heading.RotateVector(Index == 0 ? FVector(170, 290, 0) : Index == 1 ? FVector(-70, 400, 0) : FVector(400, 360, 0));
                    const double Behind = FVector::Dist2D(Slot, Mare.At);
                    if (Behind > 150.0) { To = Slot; Most = FMath::Clamp(Behind * 1.0, 120.0, 1250.0); }
                }
                else if (Mare.Calm < 0.0f) // Shied: off a little way, but never far.
                {
                    Mare.Calm = FMath::Min(0.0f, Mare.Calm + DeltaSeconds);
                    const FVector Off = Mare.At + (Mare.At - Here).GetSafeNormal2D() * 400.0;
                    if (FVector::Dist2D(Off, Mare.Home) < 1500.0) { To = Off; Most = 520.0; }
                }
                else if (Away < 1000.0 && Pace > 640.0)
                {
                    Mare.Calm = -1.6f;
                    Caption(LOCTEXT("Shied", "[Too fast. They shy off. Walk the horse.]"), 3.0f);
                }
                else if (Away < 560.0 && (Mare.Calm += DeltaSeconds) > 0.7f)
                {
                    Mare.bFollows = true;
                    Sound->PlayAt(ETNWKSynthSound::Hoof, Mare.At, 0.4f, 0.8f);
                }
                Mare.Speed = FMath::FInterpConstantTo(Mare.Speed, static_cast<float>(To.IsSet() ? Most : 0.0), DeltaSeconds, 700.0f);
                if (To.IsSet())
                {
                    const FVector Way = (To.GetValue() - Mare.At).GetSafeNormal2D();
                    Mare.At += Way * FMath::Min<double>(Mare.Speed * DeltaSeconds, FVector::Dist2D(To.GetValue(), Mare.At));
                    Mare.Yaw = FMath::FixedTurn(Mare.Yaw, static_cast<float>(Way.Rotation().Yaw), 260.0f * DeltaSeconds);
                }
                Mare.At.Z = Valley.HeightAt(Mare.At.X, Mare.At.Y);
                Thing(FName(*FString::Printf(TEXT("E_Mare%d"), Index)))->SetActorLocationAndRotation(Mare.At, FRotator(0, Mare.Yaw, 0));
            }
        };

        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("RangeTitle", "Other People's Horses");
        Card.Line = LOCTEXT("RangeLine", "The open range, the next morning");
        Add(Cover(Card, [this, Tomas, Silas, Mounted, Ground, Block, MoveHerd, Riders0 = Riders[0], Riders1 = Riders[1]]()
        {
            const FTNWKValleyShape& Valley = FTNWKValleyShape::Get();
            StageMercy(false, true);
            SetTime(10, 0);
            Wagon->SetActorLocationAndRotation(FVector(-560, -2150, 0), FRotator(0, 90, 0)); // Out of the horses' way, by the office.
            for (const TCHAR* Mare : { TEXT("E_Mare0"), TEXT("E_Mare1"), TEXT("E_Mare2"), TEXT("E_CorralGate") }) { ShowThing(Mare, true); }
            Thing(TEXT("E_CorralGate"))->SetActorEnableCollision(false);
            Thing(TEXT("E_CorralGate"))->SetActorLocationAndRotation(EpiCorralGate, FRotator(0, 96, 0));
            PlaceHorse(Valley.On(20300, -3250), 180.0f);
            PlacePlayer(Valley.On(20450, -3480), 180.0f);
            Mounted(Tomas, Valley.On(20250, -3780), 180.0f);
            Tomas->LookAt(Player());
            Mounted(Riders0, Block + FVector(0, -230, 0), 0.0f);
            Mounted(Riders1, Block + FVector(-60, 190, 0), 0.0f);
            for (ATNWKGreyboxPerson* Rider : { Riders0, Riders1 }) { Ground(Rider); }
            MoveHerd(0.0f);
        }));
        Add(MountUp(LOCTEXT("MountRange", "Mount up. Tomás knows the brand")));
        Add(Do([this, Tomas, Silas, Beside, Ground, MoveHerd, Riders0 = Riders[0], Riders1 = Riders[1]]()
        {
            Escort = [this, Tomas, Silas, Beside, Ground, MoveHerd, Riders0, Riders1](float DeltaSeconds)
            {
                MoveHerd(DeltaSeconds);
                Beside(Tomas, FVector2D(30, -270));
                for (ATNWKGreyboxPerson* Rider : { Tomas, Silas, Riders0, Riders1 }) { if (!Rider->IsHidden()) { Ground(Rider); } }
            };
        }));
        Add(Say({ TEXT("e03_tomas_0030"), TEXT("e03_nell_0150") }));
        Add(Until(LOCTEXT("Gather", "Walk your horse up to each of the three greys, gently"), [this, Herd](float)
        {
            int32 Left = 0;
            int32 Nearest = INDEX_NONE;
            for (int32 Index = 0; Index < Herd->Num(); ++Index)
            {
                if ((*Herd)[Index].bFollows) { continue; }
                ++Left;
                if (Nearest == INDEX_NONE || FVector::Dist2D((*Herd)[Index].At, PlayerLocation()) < FVector::Dist2D((*Herd)[Nearest].At, PlayerLocation())) { Nearest = Index; }
            }
            HideMarkers();
            if (Left == 0) { return true; }
            ShowMarker(0, (*Herd)[Nearest].At + FVector(0, 0, 230));
            Goal.MoveTo = (*Herd)[Nearest].At;
            Goal.StopWithin = 420.0f;
            return false;
        }));
        Add(RideTo(LOCTEXT("HomeMares", "They will follow you. Take them home to the corral"), Block + FVector(620, -20, 0), 260.0f, {}));
        Add(Do([this, Riders0 = Riders[0], Riders1 = Riders[1]]() { for (ATNWKGreyboxPerson* Rider : { Riders0, Riders1 }) { Rider->LookAt(Player()); } }));
        Add(Say({ TEXT("e03_rider_0020") }));
        Add(Choose({ LOCTEXT("HoldOrder", "Hold out the order"), LOCTEXT("RideOn", "Keep riding") }, [this, Tomas, Silas, Mounted, Beside, Ground, MoveHerd, Herd, Mode, Block, Riders0 = Riders[0], Riders1 = Riders[1]](int32 Option)
        {
            const FTNWKValleyShape& Valley = FTNWKValleyShape::Get();
            Add(Option == 0 ? Say({ TEXT("e03_nell_0160") }) : Say({ TEXT("e03_nell_0170"), TEXT("e03_rider_0030"), TEXT("e03_tomas_0040") }));
            Add(Do([this, Silas, Mounted, Block]()
            {
                Mounted(Silas, FTNWKValleyShape::Get().On(Block.X - 900.0, Block.Y - 1500.0), 60.0f);
                Silas->WalkTo(Block + FVector(190, -40, 0), 760.0f);
                Sound->PlayAt(ETNWKSynthSound::Hoof, Silas->GetActorLocation(), 0.8f);
            }));
            Add(Say({ TEXT("e03_rider_0040") }));
            Add(Until(FText(), [Silas, Waited = MakeShared<float>(0.0f)](float DeltaSeconds) { return !Silas->IsWalking() || (*Waited += DeltaSeconds) > 8.0f; }));
            Add(Say({ TEXT("e03_silas_0110"), TEXT("e03_rider_0050") }));
            Add(Do([this, Block, Riders0, Riders1]()
            {
                for (ATNWKGreyboxPerson* Rider : { Riders0, Riders1 }) { Rider->LookAt(nullptr); }
                Riders0->WalkTo(Block + FVector(3800, 3400, 0), 520.0f);
                Riders1->WalkTo(Block + FVector(4300, 2900, 0), 480.0f);
                Caption(LOCTEXT("TheyGo", "[They turn their horses. Nobody has drawn anything but breath.]"), 4.0f);
            }));
            Add(Wait(2.2f));
            Add(Do([this, Tomas, Silas, Beside, Ground, MoveHerd, Riders0, Riders1]()
            {
                Escort = [this, Tomas, Silas, Beside, Ground, MoveHerd, Riders0, Riders1](float DeltaSeconds)
                {
                    MoveHerd(DeltaSeconds);
                    Beside(Tomas, FVector2D(30, -270));
                    Beside(Silas, FVector2D(-260, -200));
                    for (ATNWKGreyboxPerson* Rider : { Tomas, Silas, Riders0, Riders1 }) { Ground(Rider); }
                };
            }));
            const FText HomeWith = LOCTEXT("HomeWith", "Take the mares home to the corral at Mercy");
            Add(RideTo(HomeWith, Valley.On(4500, -2000), 420.0f, {}));
            Add(RideTo(HomeWith, Valley.On(3350, -660), 300.0f, {}));
            Add(RideTo(HomeWith, Valley.On(-1900, -600), 330.0f, {}));
            Add(Do([this, Tomas, Silas, MoveHerd, Herd, Mode]()
            {
                *Mode = Penned;
                const FVector Spots[] = { FVector(-3650, -2150, 0), FVector(-3150, -2250, 0), FVector(-2800, -1800, 0) };
                for (int32 Index = 0; Index < Herd->Num(); ++Index) { (*Herd)[Index].Way = { FVector(-2460, -900, 0), FVector(-2640, -1330, 0), Spots[Index] }; }
                Tomas->Place(FVector(-2230, -960, 0), 200.0f);
                Tomas->SetOnHorse(false);
                Silas->Place(FVector(-2170, -1140, 0), 180.0f);
                Silas->SetOnHorse(false);
                PlaceThing(TEXT("E_SilasHorse"), FVector(-1980, -1280, 0), 60.0f);
                for (ATNWKGreyboxPerson* Each : { Tomas, Silas }) { Each->LookAt(Thing(TEXT("E_Mare0"))); }
                Escort = [MoveHerd](float DeltaSeconds) { MoveHerd(DeltaSeconds); };
            }));
            Add(GetDown(LOCTEXT("DownCorral", "Get down. They know a gate when they see one")));
            Add(Until(LOCTEXT("SeeIn", "Let the mares go in"), [Herd, Waited = MakeShared<float>(0.0f)](float DeltaSeconds)
            {
                if ((*Waited += DeltaSeconds) > 25.0f) { return true; }
                for (const FEpiMare& Mare : *Herd) { if (Mare.Way.Num() > 1) { return false; } }
                return true;
            }));
            Add(Use(LOCTEXT("ShutGate", "Shut the gate behind them"), EpiCorralGate + FVector(-20, 560, 90), LOCTEXT("SwingGate", "Swing it to"), 0.8f, 210.0f));
            Add(Do([Tomas, Silas]()
            {
                Tomas->WalkTo(FVector(-2700, -760, 0), 150.0f);
                Silas->WalkTo(FVector(-2560, -900, 0), 150.0f);
            }));
            Add(Slide(Thing(TEXT("E_CorralGate")), FTransform(FRotator::ZeroRotator, EpiCorralGate), 1.8f));
            Add(Until(FText(), [Tomas, Waited = MakeShared<float>(0.0f)](float DeltaSeconds) { return !Tomas->IsWalking() || (*Waited += DeltaSeconds) > 6.0f; }));
            Add(Do([this, Tomas, Silas]()
            {
                Sound->PlayAt(ETNWKSynthSound::Knock, EpiCorralGate + FVector(660, 0, 90), 0.5f, 0.8f);
                Tomas->LookAt(Player());
                Silas->LookAt(Player());
            }));
            Add(TurnToPerson(TEXT("tomas")));
            Add(Say({ TEXT("e03_tomas_0050"), TEXT("e03_nell_0180"), TEXT("e03_nell_0190") }));
            // As outcomes.json freezes e03.silas when the mission is complete: his trust, and one more for having been asked.
            const EStoryCoreBand Trust = Story->GetJournalState()->World().Band(TEXT("trust"), TEXT("silas"));
            const int32 Score = (Trust == EStoryCoreBand::High ? 2 : Trust == EStoryCoreBand::Mid ? 1 : 0) + (FlagOf(TEXT("e03.approach")) == TEXT("persuade") ? 1 : 0);
            const bool bStays = Score >= 2;
            Add(bStays ? Say({ TEXT("e03_silas_0120"), TEXT("e03_nell_0200") }) : Say({ TEXT("e03_silas_0130"), TEXT("e03_nell_0210") }));
            Add(Do([this, Silas, bStays]()
            {
                Silas->LookAt(nullptr);
                if (bStays)
                {
                    Silas->WalkTo(FVector(-1420, -1760, 0), 140.0f);
                    Caption(LOCTEXT("SilasStays", "[He goes over to the freight office, and comes out with a mail bag on his shoulder.]"), 5.0f);
                }
                else
                {
                    ShowThing(TEXT("E_SilasHorse"), false);
                    Silas->SetOnHorse(true);
                    Silas->WalkTo(FVector(-5200, 900, 0), 330.0f);
                    Caption(LOCTEXT("SilasGoes", "[He touches his hat to the mares, and he rides. He leaves the rifle against the fence.]"), 5.0f);
                }
            }));
            Add(Wait(3.2f));
            Add(Do([this, Silas, bStays]()
            {
                if (!bStays) { return; }
                ATNWKGreyboxSet* Bag = Thing(TEXT("E_Satchel"));
                ShowThing(TEXT("E_Satchel"), true);
                Bag->SetActorEnableCollision(false);
                Bag->AttachToActor(Silas, FAttachmentTransformRules::KeepRelativeTransform);
                Bag->SetActorRelativeLocation(FVector(-6, 25, 84));
                Bag->SetActorRelativeRotation(FRotator(0, 8, 0));
            }));
            Add(Wait(2.6f));
        }));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// E04 A Table for Everyone

void ATNWKOpeningDirector::BuildE04(FName Stage)
{
    const int32 Home = EpiHomeOf(FlagOf(TEXT("c6_02.mercy_status")));
    const bool bSilas = FlagOf(TEXT("e03.silas")) == TEXT("courier");
    ATNWKGreyboxPerson* Archie = Person(TEXT("archie"));
    constexpr double Reach = 125.0; // From the table's middle to whoever has that end.
    const FVector Waiting(-140, -230, 0);

    /** The yard on the evening the table goes back in. */
    const auto Yard = [this]()
    {
        ShowPerson(TEXT("tom"), FPlaces::Fire + FVector(-120, 70, 0), 180.0f);
        ShowPerson(TEXT("rosa"), FPlaces::MercyWagon + FVector(190, 60, 0), 20.0f);
        ShowPerson(TEXT("june"), FVector(620, 420, 0), 200.0f);
        ShowPerson(TEXT("nathan"), FVector(560, 520, 0), 250.0f);
        ShowPerson(TEXT("bertha"), FVector(330, 700, 0), 220.0f);
    };
    /** Two people and a table, as in 1903; Archie has the far end. */
    const auto CarryIt = [this, Archie](const FText& Objective, const FVector& Destination, float Radius)
    {
        FTNWKOpeningStep Step;
        Step.Objective = Objective;
        const TSharedRef<FTNWKLocomotionIntent> Wanted = MakeShared<FTNWKLocomotionIntent>();
        Step.Begin = [this, Archie, Wanted, Destination]()
        {
            bCarrying = true;
            Archie->LookAt(nullptr);
            Player()->LocomotionIntentHandler.BindLambda([Wanted](const FTNWKLocomotionIntent& Intent) { *Wanted = Intent; });
            ShowMarker(0, Destination + FVector(0, 0, 190));
        };
        Step.Tick = [this, Archie, Wanted, Destination, Radius](float DeltaSeconds)
        {
            ATNWKPlayerCharacter* Nell = Player();
            const auto Along = [](float Yaw) { return FRotator(0, Yaw, 0).Vector(); };
            const auto Blocked = [this, Nell, &Along](const FVector& Feet, float Yaw)
            {
                FCollisionQueryParams Params(SCENE_QUERY_STAT(TNWKEpiCarry), false, Nell);
                return GetWorld()->OverlapBlockingTestByChannel(Feet + Along(Yaw) * (Reach + 30.0) + FVector(0, 0, 60), FRotator(0, Yaw, 0).Quaternion(), ECC_WorldStatic, FCollisionShape::MakeBox(FVector(105, 30, 40)), Params);
            };
            const FVector Feet = Nell->GetActorLocation() - FVector(0, 0, 88);
            if (Wanted->Magnitude > 0.0f)
            {
                const float Off = FMath::FindDeltaAngleDegrees(TableYaw, static_cast<float>(Wanted->WorldDirection.Rotation().Yaw));
                if (FMath::Abs(Off) < 125.0f)
                {
                    const float Turned = TableYaw + FMath::Clamp(Off, -95.0f * DeltaSeconds, 95.0f * DeltaSeconds);
                    if (!Blocked(Feet, Turned)) { TableYaw = Turned; }
                }
                const FVector Stride = Wanted->WorldDirection * 26.0;
                Nell->GetCharacterMovement()->MaxWalkSpeed = 185.0f;
                for (const FVector& Try : { Stride, FVector(Stride.X, 0, 0), FVector(0, Stride.Y, 0) })
                {
                    if (!Try.IsNearlyZero(4.0) && !Blocked(Feet + Try, TableYaw))
                    {
                        Nell->AddMovementInput(Try.GetSafeNormal(), 1.0f);
                        break;
                    }
                }
            }
            const FVector Middle = Feet + Along(TableYaw) * Reach;
            const double Bob = 24.0 + (Nell->GetVelocity().Size2D() > 20.0 ? 1.5 * FMath::Sin(GetWorld()->GetTimeSeconds() * 8.0) : 0.0);
            Table->SetActorLocationAndRotation(FVector(Middle.X, Middle.Y, Bob), FRotator(0, TableYaw, 0));
            const FVector Other = Middle + Along(TableYaw) * Reach;
            Archie->SetActorLocationAndRotation(FVector(Other.X, Other.Y, 0), FRotator(0, TableYaw + 180.0f, 0));
            Archie->GetFigure()->SetPose(ETNWKGreyPose::Carry);
            Goal.MoveTo = RouteTo(Feet, Destination - Along(90.0f) * Reach);
            Goal.StopWithin = 12.0f;
            if (FVector::Dist2D(Middle, Destination) > Radius) { return false; }
            Nell->LocomotionIntentHandler.Unbind();
            Nell->GetCharacterMovement()->StopMovementImmediately();
            HideMarkers();
            bCarrying = false;
            Archie->GetFigure()->SetPose(ETNWKGreyPose::Stand);
            return true;
        };
        return Step;
    };
    /** The room with the table in and level, its door leaning outside. */
    const auto Indoors = [this](int32 Hour, int32 Minute)
    {
        StageMercy(true, true);
        SetTime(Hour, Minute);
        ShowThing(TEXT("E_Shim"), true);
    };
    const auto PressRuns = [this](const FVector& At, float Loud)
    {
        // Next door: a creak, a knock, and a sheet laid down, about once in two and a half seconds.
        return [this, At, Loud, Age = MakeShared<float>(0.0f), Beat = MakeShared<int32>(0)](float DeltaSeconds)
        {
            *Age += DeltaSeconds;
            const float Due[] = { 0.0f, 0.75f, 1.35f };
            const int32 Now = *Beat % 3;
            if (*Age < 2.5f * (*Beat / 3) + Due[Now]) { return; }
            Sound->PlayAt(Now == 0 ? ETNWKSynthSound::Scrape : Now == 1 ? ETNWKSynthSound::Knock : ETNWKSynthSound::Paper, At, Loud * (Now == 1 ? 1.0f : 0.6f), Now == 1 ? 0.7f : 1.1f);
            ++*Beat;
        };
    };

    if (Stage == TEXT("doorway"))
    {
        StageMercy(false, false);
        SetTime(18, 20);
        Yard();
        Table->SetActorLocationAndRotation(Waiting, FRotator(0, 90, 0));
        ShowThing(TEXT("E_Shim"), false);
        PlacePlayer(Waiting + FVector(-70, -430, 0), 78.0f);
        ShowPerson(TEXT("archie"), Waiting + FVector(0, Reach, 0), -90.0f)->LookAt(Player());

        Add(Do([this, Home]()
        {
            Caption(Home == 2 ? LOCTEXT("TableOutLark", "[The reading room at Lark Siding, finished. The old table has spent a week in the yard while the floor dried.]")
                : LOCTEXT("TableOut", "[The reading room is finished. The old table has spent a week in the yard while the floor dried.]"), 6.0f);
        }));
        Add(Use(LOCTEXT("TakeEnd", "Take your end of the table"), Waiting + FVector(0, -100, 70), LOCTEXT("TakeEndVerb", "Take this end")));
        Add(Say({ TEXT("e04_nell_0010") }));
        Add(Do([this]() { StandPlayer(Table->GetActorLocation() * FVector(1, 1, 0) - FVector(0, Reach, 0), 90.0f); }));
        Add(CarryIt(LOCTEXT("CarryBack", "Carry the table back to the reading room with Archie"), FPlaces::TableAtDoor, 75.0f));
        // On its edge and into the frame, where it always sticks.
        Add(Do([this, Archie]()
        {
            Archie->WalkTo(FVector(230, 790, 0), 190.0f);
            Archie->LookAt(Player());
        }));
        Add(Slide(Table, FTransform(FRotator(0, 90, 64), FVector(30, 800, 22)), 1.2f));
        Add(Say({ TEXT("e04_archie_0010"), TEXT("e04_nell_0020") }));
        Add(Do([Archie]() { Archie->WalkTo(FVector(118, 745, 0), 150.0f); }));
        Add(Slide(Table, FTransform(FRotator(0, 90, 0), FPlaces::TableAtDoor - FVector(150, 60, 0)), 1.3f));
        Add(Do([Archie]() { Archie->GetFigure()->SetPose(ETNWKGreyPose::Carry); })); // The weight, where Amos stood.
        Add(Use(LOCTEXT("Pins", "Take the door off its pins"), FPlaces::Doorway + FVector(-42, -20, 175), LOCTEXT("TopPin", "Lift the top pin"), 0.8f, 230.0f));
        Add(Slide(Door, FTransform(FRotator(3, 88, 0), FPlaces::Doorway + FVector(-42, 6, 0)), 0.3f));
        Add(Use(FText(), FPlaces::Doorway + FVector(-42, -20, 45), LOCTEXT("BottomPin", "Lift the bottom pin"), 0.8f, 230.0f));
        Add(Slide(Door, FTransform(FRotator(0, 20, 0), FVector(-120, 800, 6)), 0.9f));
        Add(Slide(Door, FTransform(FRotator(0, 0, 6), FVector(-185, 861, 0)), 0.7f));
        Add(Do([Archie]() { Archie->GetFigure()->SetPose(ETNWKGreyPose::Stand); }));
        Add(TurnToPerson(TEXT("archie")));
        Add(Say({ TEXT("e04_archie_0020"), TEXT("e04_nell_0030") }));
        Add(Wait(0.8f));
        Add(Say({ TEXT("e04_archie_0030"), TEXT("e04_nell_0040"), TEXT("e04_archie_0040"), TEXT("e04_nell_0050") }));
        Add(Use(LOCTEXT("Again", "Bring the table in"), FPlaces::TableAtDoor + FVector(-150, -130, 70), LOCTEXT("TakeEndVerb2", "Take this end")));
        Add(Do([this, Archie]()
        {
            TableYaw = 90.0f;
            StandPlayer(FPlaces::TableAtDoor - FVector(0, Reach + 20.0, 0), 90.0f);
            Archie->WalkTo(FPlaces::TableAtDoor + FVector(0, Reach - 20.0, 0), 330.0f);
        }));
        Add(Slide(Table, FTransform(FRotator(0, 90, 0), FPlaces::TableAtDoor - FVector(0, 20, 0)), 0.8f));
        Add(CarryIt(FText(), FPlaces::Doorway + FVector(0, 200, 0), 80.0f));
        Add(Do([Archie, this]()
        {
            Archie->WalkTo(FVector(-10, 1370, 0));
            Archie->LookAt(Player());
        }));
        Add(Slide(Table, FTransform(FRotator(0, 90, 0), FPlaces::TableHome), 1.4f));
    }
    else if (Stage == TEXT("places"))
    {
        if (CoverApi->IsCovered())
        {
            Indoors(18, 30);
            ShowThing(TEXT("E_Shim"), false);
            PlacePlayer(FVector(20, 1010, 0), 100.0f);
            ShowPerson(TEXT("archie"), FVector(-10, 1370, 0), -90.0f)->LookAt(Player());
        }
        Add(Use(LOCTEXT("SetLevel", "Set the short leg on its shim"), FPlaces::TableHome + FVector(-2, 96, 30), LOCTEXT("SetShim", "Slide the shim in"), 1.0f, 170.0f));
        Add(Do([this, Archie]()
        {
            ShowThing(TEXT("E_Shim"), true);
            Sound->PlayAt(ETNWKSynthSound::Knock, FPlaces::TableHome + FVector(-31, 80, 5), 0.5f, 1.2f);
            Archie->LookAt(Player());
        }));
        Add(Say({ TEXT("e04_archie_0050"), TEXT("e04_nell_0060"), TEXT("e04_archie_0060"), TEXT("e04_nell_0070") }));
        const FText Lay = bSilas ? LOCTEXT("LayEight", "Lay places for who is here: eight tonight") : LOCTEXT("LaySeven", "Lay places for who is here: seven tonight");
        Add(Use(Lay, FVector(-262, 1435, 112), LOCTEXT("TakeBowls", "Take down the bowls"), 0.0f, 190.0f));
        Add(Do([this, Archie]()
        {
            ShowThing(TEXT("E_Bowls"), false);
            Archie->WalkTo(FVector(150, 1300, 0), 130.0f);
            Archie->LookAt(Player());
        }));
        Add(TakeUp(Thing(TEXT("E_BowlStack")), FVector(38, 0, 6)));
        const auto Place = [this, Lay](const FVector& At, const FText& Verb, TArray<int32> Seats)
        {
            Add(Use(Lay, At, Verb, 0.4f, 150.0f));
            Add(Do([this, Seats, At]()
            {
                for (const int32 Seat : Seats) { ShowThing(FName(*FString::Printf(TEXT("E_Place%d"), Seat)), true); }
                Sound->PlayAt(ETNWKSynthSound::Knock, At, 0.3f, 1.5f);
            }));
        };
        const FVector On = FPlaces::TableHome + FVector(0, 0, 85);
        Place(On + FVector(38, -60, 0), LOCTEXT("ForRosa", "Rosa, and Tom near the stove"), { 0, 3 });
        Place(On + FVector(0, -92, 0), LOCTEXT("ForJune", "June, and Bertha next to her"), { 6, 4 });
        if (bSilas) { Place(On + FVector(0, 92, 0), LOCTEXT("ForNathanSilas", "Nathan, and Silas, if Riggs was on time"), { 7, 5 }); }
        else { Place(On + FVector(0, 92, 0), LOCTEXT("ForNathan", "Nathan, where he can be interrupted"), { 7 }); }
        Place(On + FVector(38, 62, 0), LOCTEXT("ForArchie", "Archie"), { 2 });
        Place(On + FVector(38, 0, 0), LOCTEXT("ForNell", "And one for herself"), { 1 });
        Add(Do([this]()
        {
            bCarrying = false;
            Thing(TEXT("E_BowlStack"))->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
            ShowThing(TEXT("E_BowlStack"), false);
        }));
        Add(Use(LOCTEXT("OneCup", "Take down the last cup"), EpiCupShelf + FVector(10, -40, 0), LOCTEXT("ReachUp", "Reach up for it"), 0.0f, 175.0f));
        Add(TakeUp(Thing(TEXT("E_Cup")), FVector(36, 6, 24)));
        Add(Wait(1.2f));
        Add(Do([this]() { Caption(LOCTEXT("HisCup", "[It is Amos's cup. Her hand went to it before she did.]"), 5.0f); }));
        Add(Wait(3.8f));
        Add(Use(LOCTEXT("CupNextDoor", "Take the cup next door, to the press"), FVector(0, 960, 110), LOCTEXT("GoNextDoor", "Go through to the press"), 0.0f, 150.0f));
        Add(Cover(FTNWKCoverCard(), [this, PressRuns]()
        {
            StageMercy(true, true);
            ShowThing(TEXT("E_Shim"), true);
            SetTime(19, 30);
            if (UPointLightComponent* Light = Thing(TEXT("E_Shop"))->FindComponentByClass<UPointLightComponent>())
            {
                Light->SetIntensity(130.0f); // By lamp: it is evening, and the paper goes out on Thursday.
                Light->SetLightColor(FLinearColor(1.0f, 0.86f, 0.64f));
                Light->SetSourceRadius(12.0f);
            }
            ShowThing(TEXT("E_Notes"), false);
            PlacePlayer(EpiShop + FVector(110, -60, 0), 62.0f);
            ShowPerson(TEXT("tom"), EpiShop + FVector(-30, -430, 0), 90.0f); // Out of sight, within call.
            ShowPerson(TEXT("apprentice"), EpiPress + FVector(-95, -20, 0), 10.0f)->LookAt(Thing(TEXT("E_Press")));
            ATNWKGreyboxSet* Cup = Thing(TEXT("E_Cup"));
            TakeUp(Cup, FVector(36, 6, 24)).Begin();
            Escort = PressRuns(EpiPress + FVector(0, 0, 100), 0.55f);
        }));
        Add(Use(LOCTEXT("ByPress", "Find the cup a place by the press"), EpiDesk + FVector(-20, -30, 90), LOCTEXT("SetCup", "Set it down"), 0.0f, 165.0f));
        Add(Do([this]()
        {
            bCarrying = false;
            PlaceThing(TEXT("E_Cup"), EpiDesk + FVector(-20, -14, 76), 200.0f);
            Sound->PlayAt(ETNWKSynthSound::Knock, EpiDesk + FVector(-20, -14, 80), 0.3f, 1.8f);
        }));
        Add(Wait(1.0f));
        Add(Use(FText(), EpiDesk + FVector(-20, -30, 90), LOCTEXT("PencilsIn", "Put your pencils in it"), 0.8f, 165.0f));
        Add(Do([this]()
        {
            ShowThing(TEXT("E_Cup"), false);
            ShowThing(TEXT("E_PencilCup"), true);
            Sound->PlayAt(ETNWKSynthSound::Click, EpiDesk + FVector(-20, -14, 80), 0.4f, 0.8f);
        }));
        Add(Wait(2.2f));
        Add(Say({ TEXT("e04_tom_0010") }));
        Add(Use(LOCTEXT("ToSupper", "Go in to supper"), EpiShop + FVector(0, -265, 110), LOCTEXT("GoIn2", "Go in"), 0.0f, 180.0f));
    }
    else if (Stage == TEXT("supper"))
    {
        const auto Seated = [this, Indoors, PressRuns, bSilas]()
        {
            Indoors(20, 10);
            ShowThing(TEXT("E_Cup"), false);
            ShowThing(TEXT("E_PencilCup"), true);
            ShowThing(TEXT("E_Bowls"), false);
            ShowThing(TEXT("E_Pot"), true);
            for (int32 Place = 0; Place < UE_ARRAY_COUNT(EpiSeats); ++Place)
            {
                const FEpiSeat& Seat = EpiSeats[Place];
                const FName Who(Seat.Who);
                if (Who == FName(TEXT("silas")) && !bSilas) { continue; }
                ShowThing(FName(*FString::Printf(TEXT("E_Place%d"), Place)), true);
                if (Who == Lead) { continue; }
                ATNWKGreyboxPerson* Someone = Person(Who);
                Someone->SetActorHiddenInGame(false);
                Someone->Sit(Seat.At, Seat.Yaw, Who == FName(TEXT("archie")) ? 43.0f : 46.0f);
                Someone->LookAt(Player());
            }
            PlacePlayer(FVector(95, 1085, 0), 150.0f);
            Escort = PressRuns(FVector(-470, 1240, 130), 0.30f);
        };
        if (CoverApi->IsCovered()) { Seated(); }
        else { Add(Cover(FTNWKCoverCard(), Seated)); }
        Add(Say({ TEXT("e04_june_0010"), TEXT("e04_nathan_0010") }));
        Add(Use(LOCTEXT("SitDown", "Sit down"), FPlaces::AmosSeat + FVector(0, 0, 60), LOCTEXT("Sit", "Sit down with them"), 0.0f, 210.0f));
        Add(Do([this]()
        {
            SeatPlayer(FPlaces::AmosSeat, 180.0f);
            FaceCamera();
            Hud->ClearObjective();
        }));
        Add(Say({ TEXT("e04_rosa_0010"), TEXT("e04_nathan_0020"), TEXT("e04_june_0020") }));
        Add(Do([this]() { ShowCredits(); }));
        TArray<FName> Talking = { TEXT("e04_tom_0020"), TEXT("e04_nell_0080"), TEXT("e04_tom_0030"), TEXT("e04_bertha_0010"), TEXT("e04_tom_0040"), TEXT("e04_bertha_0020") };
        Talking.Append(bSilas ? TArray<FName>({ TEXT("e04_silas_0010"), TEXT("e04_rosa_0020") }) : TArray<FName>({ TEXT("e04_rosa_0030"), TEXT("e04_nell_0090"), TEXT("e04_rosa_0040") }));
        Talking.Append(Home == 2 ? TArray<FName>({ TEXT("e04_nathan_0030"), TEXT("e04_june_0060") }) : Home == 1 ? TArray<FName>({ TEXT("e04_june_0050"), TEXT("e04_rosa_0060") }) : TArray<FName>({ TEXT("e04_june_0030"), TEXT("e04_rosa_0050"), TEXT("e04_june_0040") }));
        Talking.Append({ TEXT("e04_archie_0070"), TEXT("e04_nell_0100"), TEXT("e04_rosa_0070"), TEXT("e04_nell_0110"), TEXT("e04_june_0070"), TEXT("e04_rosa_0080"), TEXT("e04_tom_0050"), TEXT("e04_june_0080") });
        Add(Say(Talking));
        Add(Until(FText(), [](float) { return !EpiCredits.IsValid() || EpiCredits->IsOver(); }));
        // Nothing is cut short: the evening goes on until she gets up.
        Add(Use(LOCTEXT("StayOn", "Stay as long as you like"), FPlaces::AmosSeat + FVector(0, 0, 60), LOCTEXT("GetUp", "Leave the table"), 0.0f, 260.0f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// The credits, over the table while the talk goes on

void ATNWKOpeningDirector::ShowCredits()
{
    UGameViewportClient* Screen = GetWorld()->GetGameViewport();
    if (EpiCredits.IsValid() && EpiCredits->Widget.IsValid() && Screen) { Screen->RemoveViewportWidgetContent(EpiCredits->Widget.ToSharedRef()); }
    const TSharedRef<FEpiCredits> Told = MakeShared<FEpiCredits>();
    EpiCredits = Told;
    Told->Cards = {
        { FText(), LOCTEXT("CreditTitle", "The Names We Keep"), true },
        { FText(), LOCTEXT("CreditMade", "Story, code, art and sound\nmade for The Names We Keep"), false },
        { LOCTEXT("CreditPlayedSmall", "The people of Mercy"), LOCTEXT("CreditPlayed", "Nell Duarte    Rosa Salcedo\nTom Bellamy    Silas Finch\nJune, Nathan and Archie Price\nBertha Kells    Beatrice Ward\nAmos Rook"), false },
        { LOCTEXT("CreditDeadSmall", "The dead of Black Creek"), LOCTEXT("CreditDead", "Ada Duarte\nAbel Kells\nRafael Ortega\nInés Ortega"), false },
        { LOCTEXT("CreditRestSmall", "and everyone whose name"), LOCTEXT("CreditRest", "is still being looked for"), false },
        { FText(), LOCTEXT("CreditThanks", "Thank you for playing"), false } };
    Told->Told = FApp::GetCurrentTime();

    const auto Colour = [Told](float Red, float Green, float Blue) { return TAttribute<FSlateColor>::CreateLambda([Told, Red, Green, Blue]() { return FSlateColor(FLinearColor(Red, Green, Blue, Told->Opacity())); }); };
    const auto Shadow = [Told]() { return TAttribute<FLinearColor>::CreateLambda([Told]() { return FLinearColor(0.0f, 0.0f, 0.0f, 0.85f * Told->Opacity()); }); };
    const TSharedRef<SWidget> Widget = SNew(SBox).Visibility(EVisibility::HitTestInvisible).HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(FMargin(0.0f, 118.0f, 56.0f, 0.0f))
    [
        SNew(SBox).WidthOverride(640.0f)
        [
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 10.0f)
        [
            SNew(STextBlock).Justification(ETextJustify::Center).ShadowOffset(FVector2D(1.5, 1.5)).ColorAndOpacity(Colour(0.80f, 0.74f, 0.62f)).ShadowColorAndOpacity(Shadow())
            .Font(FCoreStyle::GetDefaultFontStyle("Italic", 21)).Text_Lambda([Told]() { return Told->Cards[Told->Now()].Small; })
            .Visibility_Lambda([Told]() { return Told->Cards[Told->Now()].Small.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
        [
            SNew(STextBlock).Justification(ETextJustify::Center).LineHeightPercentage(1.12f).ShadowOffset(FVector2D(2, 2)).ColorAndOpacity(Colour(0.93f, 0.90f, 0.82f)).ShadowColorAndOpacity(Shadow())
            .Font_Lambda([Told]() { return FCoreStyle::GetDefaultFontStyle(Told->Cards[Told->Now()].bTitle ? "Regular" : "Light", Told->Cards[Told->Now()].bTitle ? 46 : 28); })
            .Text_Lambda([Told]() { return Told->Cards[Told->Now()].Large; })
        ]
        ]
    ];
    Told->Widget = Widget;
    if (Screen) { Screen->AddViewportWidgetContent(Widget, UTNWKPlayHudSubsystem::HudZOrder - 10); }

    // Told by the scene itself, on top of whatever it was already doing each frame.
    Escort = [this, Told, Before = MoveTemp(Escort)](float DeltaSeconds)
    {
        if (Before) { Before(DeltaSeconds); }
        if (Told->IsOver())
        {
            if (Told->Widget.IsValid())
            {
                if (UGameViewportClient* View = GetWorld()->GetGameViewport()) { View->RemoveViewportWidgetContent(Told->Widget.ToSharedRef()); }
                Told->Widget.Reset();
            }
            return;
        }
        if (Hud->IsMenuOpen()) { return; } // The page fades while a menu is up, and goes on from there.
        Told->Told = FApp::GetCurrentTime();
        Told->Age += DeltaSeconds;
    };
}

#undef LOCTEXT_NAMESPACE
