// The whole story as the early playable tells it: which missions there are, who offers them, who the player is, and the plain
// tools every chapter's file is written with. How to write a mission: docs/MISSION_SCRIPTING.md.

#include "Opening/TNWKOpeningDirector.h"

#include "Atmosphere/TNWKAtmosphereDirector.h"
#include "Barks/TNWKTalkDirector.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Conversation/TNWKConversationDirector.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Opening/TNWKArt.h"
#include "Opening/TNWKGreybox.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Script/TNWKMissionDirector.h"
#include "Weather/TNWKWeatherController.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

#define LOCTEXT_NAMESPACE "TNWKOpeningStory"

using TNWKGreybox::EShape;

// ---------------------------------------------------------------------------------------------------------------
// The table

const TArray<ATNWKOpeningDirector::FStoryMission>& ATNWKOpeningDirector::StoryMissions()
{
    static const TArray<FStoryMission> All = []()
    {
        TArray<FStoryMission> Out;
        ChapterOneMissions(Out); // With the prologue.
        ChapterTwoMissions(Out);
        ChapterThreeMissions(Out);
        ChapterFourMissions(Out);
        ChapterFiveMissions(Out);
        ChapterSixMissions(Out);
        EpilogueMissions(Out);
        return Out;
    }();
    return All;
}

const ATNWKOpeningDirector::FStoryMission* ATNWKOpeningDirector::FindStoryMission(FName Id)
{
    return StoryMissions().FindByPredicate([Id](const FStoryMission& Each) { return Each.Id == Id; });
}

TArrayView<const FName> ATNWKOpeningDirector::PlayableMissions()
{
    static const TArray<FName> Ids = []()
    {
        TArray<FName> Out;
        for (const FStoryMission& Each : StoryMissions()) { Out.Add(Each.Id); }
        return Out;
    }();
    return MakeArrayView(Ids);
}

bool ATNWKOpeningDirector::IsDone(FName Mission) const
{
    return Story->GetJournalState()->World().Status(Mission) == EStoryMissionStatus::Complete;
}

FString ATNWKOpeningDirector::FlagOf(FName Flag) const
{
    return Story->GetJournalState()->World().Flag(Flag).ToJsString();
}

bool ATNWKOpeningDirector::IsEpilogue() const
{
    return IsDone(TEXT("C6_05"));
}

bool ATNWKOpeningDirector::IsAround(FName Who) const
{
    if (Who == Lead) { return false; }
    static const TSet<FName> Prices = { FName(TEXT("nathan")), FName(TEXT("june")), FName(TEXT("archie")) };
    if (IsEpilogue()) { return Prices.Contains(Who) || Who == FName(TEXT("rosa")) || Who == FName(TEXT("tom")); }
    if (Prices.Contains(Who)) { return !IsDone(TEXT("C1_02")); } // They live by Riggs now.
    if (Who == FName(TEXT("bea"))) { return !IsDone(TEXT("C4_03")); }
    if (Who == FName(TEXT("tom"))) { return !IsDone(TEXT("C5_02")); }
    return Who == FName(TEXT("rosa")) || Who == FName(TEXT("nell")) || Who == FName(TEXT("silas"));
}

/** A mission nobody has staged yet. The story still goes through it: its choices take their first option, and it says what it is. */
void ATNWKOpeningDirector::BuildUnstaged(FName Mission, FName Stage)
{
    const FStoryMissionDef* Record = Story->GetJournalState()->World().Content().FindMission(Mission);
    const FStoryMission* Told = FindStoryMission(Mission);
    if (!Record || !Told) { return; }
    StageMercy(true, true);
    SetTime(11, 0);
    PlacePlayer(FVector(0, 690, 0), -90.0f);
    if (Record->Stages.Num() > 0 && Record->Stages[0].Id == Stage && Record->Approaches.Num() > 0) { Add(Do([this, Way = Record->Approaches[0].Id]() { Missions->ChooseApproach(Way); })); }
    for (const TPair<FName, FName>& Choice : Told->Choices)
    {
        const FStoryChoiceDef* Def = Record->Choices.FindByPredicate([&Choice](const FStoryChoiceDef& Each) { return Each.Id == Choice.Key; });
        if (Choice.Value != Stage || !Def || Def->Options.IsEmpty()) { continue; }
        const FString First = Def->Options[0].ToJsString();
        const bool bMulti = Def->bMulti;
        Add(Do([this, Flag = Choice.Key, First, bMulti]()
        {
            Commit(Flag, bMulti ? FTNWKChoiceValue::MakeList({ First }) : First == TEXT("true") || First == TEXT("false") ? FTNWKChoiceValue::MakeBool(First == TEXT("true")) : FTNWKChoiceValue::MakeString(First));
        }));
    }
    Add(Do([this, Told, Stage]() { Caption(FText::Format(LOCTEXT("Unstaged", "[{0}: {1}]"), Told->Title, FText::FromName(Stage)), 1.2f); }));
    Add(Wait(1.4f));
}

// ---------------------------------------------------------------------------------------------------------------
// Who the player is

void ATNWKOpeningDirector::SetLead(FName Who)
{
    const TObjectPtr<UTNWKGreyboxFigure>* Figure = LeadFigures.Find(Who);
    if (Lead == Who || !Figure) { return; }
    if (PlayerFigure) { PlayerFigure->SetVisibility(false, true); }
    PlayerFigure = *Figure;
    PlayerFigure->SetVisibility(true, true);
    if (ATNWKGreyboxPerson* Self = People.FindRef(Who))
    {
        Self->SetActorHiddenInGame(true); // Nobody meets themself.
        Self->Place(FVector(0, -90000, 0), 0.0f);
    }
    const FName Was = Lead;
    Lead = Who;
    Conversations->RegisterParticipant(Who, Player());
    if (ATNWKGreyboxPerson* Before = People.FindRef(Was)) { Conversations->RegisterParticipant(Was, Before); }
    if (UTNWKTalkDirector* Talkers = UTNWKTalkDirector::Get(this)) { Talkers->SetPlayer(Who); }
}

// ---------------------------------------------------------------------------------------------------------------
// The days: what is open, and who to talk to about it

/**
 * The later chapters are drafts: staged from start to end, not yet polished. The owner asked for the finished missions to be made
 * good first, so a player's story stops at the last polished one. -AllChapters goes on (for tests and for looking at the drafts).
 */
bool ATNWKOpeningDirector::IsDraft(FName Mission)
{
    static const FName LastPolished(TEXT("C1_05"));
#if !UE_BUILD_SHIPPING
    static const bool bAll = FParse::Param(FCommandLine::Get(), TEXT("AllChapters"));
    if (bAll) { return false; }
#endif
    const TArrayView<const FName> Told = PlayableMissions();
    return Told.Find(Mission) > Told.Find(LastPolished);
}

TArray<FName> ATNWKOpeningDirector::OpenMissions() const
{
    const FStoryWorld& World = Story->GetJournalState()->World();
    TArray<FName> Out;
    for (const FName Mission : PlayableMissions())
    {
        const FStoryMissionDef* Record = World.Content().FindMission(Mission);
        if (!Record || IsDraft(Mission) || World.Status(Mission) == EStoryMissionStatus::Complete) { continue; }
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
        const FStoryMission& Told = *FindStoryMission(Mission);
        ATNWKGreyboxPerson* Someone = Told.Giver.IsNone() ? nullptr : Person(Told.Giver);
        // By the story, not by who can be seen: the day is laid out behind its card, before anyone has come out.
        const bool bHere = Someone && IsAround(Told.Giver) && !ChatHeldBy.Contains(Told.Giver);
        FTNWKOpeningTarget& Target = Targets.AddDefaulted_GetRef();
        if (bHere)
        {
            Target.On = Someone;
            Target.Location = FVector(0, 0, 100);
            Target.Verb = ChatVerb(Told.Giver);
            Target.Range = 220.0f;
            Target.ArrowAbove = 125.0;
            ChatHeldBy.Add(Told.Giver);
        }
        else
        {
            // Nobody to ask: a place that says it (the reading room's door, if the mission names none).
            Target.Location = Told.GiverAt.IsZero() ? FVector(0, 760, 100) : Told.GiverAt;
            Target.Verb = Told.Ready.IsEmpty() ? Told.Title : Told.Ready;
            Target.Range = 220.0f;
        }
        Which.Add(Mission);
    }
    const auto Has = [&Open](const TCHAR* Mission) { return Open.Contains(FName(Mission)); };
    const FText Line = Open.Num() == 1 ? FindStoryMission(Open[0])->DayLine
        : Open.Num() == 3 && Has(TEXT("C1_02")) ? LOCTEXT("DayThree", "Three things want doing, in any order. Nathan is moving out, Bea has a receipt to show a lawyer, and you promised Nell a day for her press")
        : Has(TEXT("C1_04")) ? LOCTEXT("DayPromise", "The Saturday you promised Nell has come round. Her press is waiting, and so is the other errand")
        : FText::Format(LOCTEXT("DayTwoThings", "{0}. Or: {1}"), FindStoryMission(Open[0])->DayLine, FindStoryMission(Open[1])->DayLine);
    Add(UseOneOf(Line, Targets, [this, Completed, Which, Targets](int32 Option)
    {
        const FName Mission = Which[Option];
        const FStoryMission& Told = *FindStoryMission(Mission);
        const auto SetOut = [this, Mission, Completed, bNotice = !Told.Notice.IsEmpty()]()
        {
            if (bNotice) { AddNotice(Mission, Completed); }
            else { Add(Do([this, Mission]() { RequestMission(Mission); })); }
        };
        if (AutoOption != INDEX_NONE || !Targets[Option].On.IsValid())
        {
            SetOut(); // An automated run has nothing else to say to anyone.
            return;
        }
        const FName Giver = Told.Giver;
        if (ATNWKGreyboxPerson* Someone = Person(Giver))
        {
            Someone->StandStill();
            Someone->LookAt(Player());
        }
        Add(Choose({ Told.Ready, LOCTEXT("JustChat", "Not yet. Just passing the time.") }, [this, Completed, SetOut, Giver](int32 Answer)
        {
            if (Answer == 0)
            {
                SetOut();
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

// ---------------------------------------------------------------------------------------------------------------
// Things, rooms, wagons and weather

ATNWKGreyboxSet* ATNWKOpeningDirector::MakeThing(FName Id, const FVector& At, float Yaw, EShape Shape, const FVector& Size, const FLinearColor& Colour, const TCHAR* Mesh, bool bSolid)
{
    ATNWKGreyboxSet* Out = NewSet(At, Yaw);
    Out->Add(Shape, FVector(0, 0, Size.Z * 0.5), Size, Colour, FRotator::ZeroRotator, bSolid);
    if (Mesh) { Out->Cover(0, Mesh); }
    Things.Add(Id, Out);
    return Out;
}

ATNWKGreyboxSet* ATNWKOpeningDirector::Thing(FName Id)
{
    const TObjectPtr<ATNWKGreyboxSet>* Found = Things.Find(Id);
    if (!Found) { Problem(FString::Printf(TEXT("no thing called %s"), *Id.ToString())); }
    return Found ? Found->Get() : nullptr;
}

void ATNWKOpeningDirector::ShowThing(FName Id, bool bShow)
{
    if (ATNWKGreyboxSet* One = Thing(Id))
    {
        One->SetActorHiddenInGame(!bShow);
        One->SetActorEnableCollision(bShow);
    }
}

void ATNWKOpeningDirector::PlaceThing(FName Id, const FVector& At, float Yaw)
{
    if (ATNWKGreyboxSet* One = Thing(Id))
    {
        One->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
        One->SetActorLocationAndRotation(At, FRotator(0, Yaw, 0));
        ShowThing(Id, true);
    }
}

ATNWKGreyboxSet* ATNWKOpeningDirector::MakeRoom(FName Id, const FVector& At, const FVector& Inner, const TCHAR* Mesh, bool bLamp)
{
    using namespace TNWKGreybox;
    ATNWKGreyboxSet* Set = NewSet(At);
    Set->SetFixed();
    Set->Add(EShape::Cube, FVector(0, 0, -10), FVector(Inner.X + 80, Inner.Y + 80, 20), Wood, FRotator::ZeroRotator, true);
    for (const double Side : { -1.0, 1.0 })
    {
        Set->Add(EShape::Cube, FVector(0, Side * (Inner.Y * 0.5 + 6), Inner.Z * 0.5), FVector(Inner.X + 24, 12, Inner.Z), PaleWood, FRotator::ZeroRotator, true);
        Set->Add(EShape::Cube, FVector(Side * (Inner.X * 0.5 + 6), 0, Inner.Z * 0.5), FVector(12, Inner.Y, Inner.Z), PaleWood, FRotator::ZeroRotator, true);
    }
    Set->Add(EShape::Cube, FVector(0, 0, Inner.Z + 6), FVector(Inner.X + 40, Inner.Y + 40, 12), Wood, FRotator::ZeroRotator, true);
    if (Mesh) { Set->Cover(0, Mesh); }
    else { Set->Add(EShape::Cube, FVector(0, -Inner.Y * 0.5 + 1, 105), FVector(100, 4, 210), DarkWood); } // Its door.
    UPointLightComponent* Light = NewObject<UPointLightComponent>(Set);
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetupAttachment(Set->GetRootComponent());
    Light->SetRelativeLocation(FVector(Inner.X * 0.22, -Inner.Y * 0.08, Inner.Z - 35));
    Light->SetIntensityUnits(ELightUnits::Candelas);
    Light->SetIntensity(bLamp ? 420.0f : 9500.0f); // By day the eye is set for outdoors; by lamp for the dark.
    Light->SetLightColor(bLamp ? FLinearColor(1.0f, 0.86f, 0.64f) : FLinearColor(0.93f, 0.96f, 1.0f));
    Light->SetAttenuationRadius(static_cast<float>(FMath::Max(700.0, Inner.Size2D())));
    Light->SetSourceRadius(bLamp ? 12.0f : 120.0f);
    Light->SetSpecularScale(bLamp ? 0.4f : 0.0f);
    Light->SetCastShadows(false);
    Light->RegisterComponent();
    Things.Add(Id, Set);
    return Set;
}

ATNWKGreyboxWagon* ATNWKOpeningDirector::MakeWagon(FName Id, const FVector& At, float Yaw)
{
    ATNWKGreyboxWagon* Out = GetWorld()->SpawnActor<ATNWKGreyboxWagon>(At, FRotator(0, Yaw, 0));
    Out->Build(false);
    Wagons.Add(Id, Out);
    return Out;
}

ATNWKGreyboxWagon* ATNWKOpeningDirector::OtherWagon(FName Id)
{
    const TObjectPtr<ATNWKGreyboxWagon>* Found = Wagons.Find(Id);
    if (!Found) { Problem(FString::Printf(TEXT("no wagon called %s"), *Id.ToString())); }
    return Found ? Found->Get() : nullptr;
}

void ATNWKOpeningDirector::SetSky(int32 Hour, int32 Minute, ETNWKAtmosphereWeather Sky, float Wet, float Snow)
{
    if (UTNWKWeatherController* Weather = UTNWKWeatherController::Get(GetWorld()))
    {
        FTNWKWeatherSave Now;
        Now.State = static_cast<ETNWKWeather>(Sky);
        Now.Target = Now.State;
        Now.Progress = 1.0;
        Now.Wetness = Wet;
        Now.SnowAmount = Snow;
        Weather->RestoreSaveState(Now);
    }
    if (UTNWKAtmosphereDirector* Air = Atmosphere.Get())
    {
        FTNWKMissionLockSpec Spec;
        Spec.MissionId = RunningMission.IsNone() ? PendingMission : RunningMission;
        Spec.ClockMode = ETNWKAtmosphereClockMode::Fixed;
        Spec.ClockStartMinutes = Hour * 60 + Minute;
        Spec.ClockEndMinutes = Spec.ClockStartMinutes;
        Spec.bLockWeather = true;
        Spec.Weather = Sky;
        Spec.Notes = TEXT("TEMP early playable");
        Air->ApplyMissionLockSpec(Spec);
    }
    DressForHour(Hour);
}

// ---------------------------------------------------------------------------------------------------------------
// Steps with people

FTNWKOpeningStep ATNWKOpeningDirector::LiftPerson(FName Who)
{
    return Do([this, Who]()
    {
        ATNWKGreyboxPerson* Someone = Person(Who);
        if (!Someone || !Player()) { return; }
        Someone->SetActorHiddenInGame(false);
        Someone->Place(PlayerLocation(), 0.0f);
        Someone->LookAt(nullptr);
        Someone->GetFigure()->SetPose(ETNWKGreyPose::Sit);
        // Cradled: sitting, tipped back, the hips in the crook of his arms whatever their height.
        const double Hips = 88.0 * Someone->GetFigure()->GetRelativeScale3D().Z;
        Someone->AttachToComponent(Player()->GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
        Someone->SetActorRelativeLocation(FVector(30, 8.0 + 0.616 * Hips, 18.0 - 0.788 * Hips));
        Someone->SetActorRelativeRotation(FRotator(38, 90, 0));
        bCarrying = true;
    });
}

FTNWKOpeningStep ATNWKOpeningDirector::SetPersonDown(FName Who, const FVector& At, float Yaw)
{
    return Do([this, Who, At, Yaw]()
    {
        bCarrying = false;
        if (ATNWKGreyboxPerson* Someone = Person(Who))
        {
            Someone->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
            Someone->SetActorRotation(FRotator(0, Yaw, 0));
            Someone->Sit(At, Yaw, 16.0f);
        }
    });
}

FTNWKOpeningStep ATNWKOpeningDirector::WaitFor(FName Who, const FVector& At, float Speed, float Patience)
{
    FTNWKOpeningStep Step;
    const TSharedRef<float> Waited = MakeShared<float>(0.0f);
    Step.Begin = [this, Who, At, Speed]() { if (ATNWKGreyboxPerson* Someone = Person(Who)) { Someone->WalkTo(At, Speed); } };
    Step.Tick = [this, Who, Waited, Patience](float DeltaSeconds)
    {
        const ATNWKGreyboxPerson* Someone = Person(Who);
        return !Someone || !Someone->IsWalking() || (*Waited += DeltaSeconds) > Patience;
    };
    return Step;
}

FTNWKOpeningStep ATNWKOpeningDirector::TurnToPerson(FName Who)
{
    FTNWKOpeningStep Step;
    const TSharedRef<TOptional<FTNWKOpeningStep>> Inner = MakeShared<TOptional<FTNWKOpeningStep>>();
    Step.Begin = [this, Who, Inner]() { if (const ATNWKGreyboxPerson* Someone = Person(Who)) { *Inner = TurnTo(Someone->GetActorLocation()); } };
    Step.Tick = [Inner](float DeltaSeconds) { return !Inner->IsSet() || (*Inner)->Tick(DeltaSeconds); };
    return Step;
}

#undef LOCTEXT_NAMESPACE
