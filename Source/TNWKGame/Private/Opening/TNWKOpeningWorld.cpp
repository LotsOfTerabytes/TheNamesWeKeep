// The Names We Keep: unofficial fan concept. What lives and sounds in the early playable's valley: animals, the horse's own
// mind, the paper map and notebook, weather, music and the outdoors. Every system here belongs to its own department; this
// file only tells each one where things stand.

#include "Opening/TNWKOpeningDirector.h"

#include "Atmosphere/TNWKAtmosphereDirector.h"
#include "Barks/TNWKTalkDirector.h"
#include "Behaviour/TNWKHorseBehaviourComponent.h"
#include "Behaviour/TNWKHorseSenses.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "FreeRoam/TNWKFreeRoamDirector.h"
#include "Horse/TNWKHorse.h"
#include "Kismet/GameplayStatics.h"
#include "Music/TNWKMusicDirector.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "FrontEnd/TNWKFrontEndSubsystem.h"
#include "Opening/TNWKOpeningSound.h"
#include "Opening/TNWKOpeningValley.h"
#include "Paper/TNWKPaperSubsystem.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"
#include "Soundscape/TNWKSoundscape.h"
#include "Subtitles/TNWKSubtitleSubsystem.h"
#include "Weather/TNWKWeatherController.h"
#include "Wildlife/TNWKWildlifeDirector.h"
#include "WorldState/StoryWorld.h"
#include "Wiring/TNWKPlayerOptions.h"
#include "WorldState/TNWKStorySubsystem.h"

#define LOCTEXT_NAMESPACE "TNWKOpeningWorld"

using FPlaces = FTNWKOpeningPlaces;

void ATNWKOpeningDirector::SetupLiving()
{
    using FLand = FTNWKValleyShape;
    const FLand& Land = FLand::Get();
    if (UTNWKWildlifeDirector* Animals = UTNWKWildlifeDirector::Get(this))
    {
        Animals->SetGroundHeight([](double X, double Y)
        {
            return X > FLand::MinX && X < FLand::MaxX && Y > FLand::MinY && Y < FLand::MaxY ? TOptional<double>(FLand::Get().HeightAt(X, Y)) : TOptional<double>();
        });
        Animals->AddArea(ETNWKWildlifeHabitat::Pool, FVector(FLand::Pool(), FLand::WaterAt(FLand::Pool())), 2100.0);
        TArray<FVector> Bed;
        for (const FVector2D& Point : FLand::Creek()) { Bed.Add(FVector(Point, FLand::WaterAt(Point))); }
        Animals->AddCreek(Bed, 600.0);
        for (const FTNWKValleyPlace& Place : FLand::Places())
        {
            // Nothing grazes in the yard, or walks through the few buildings further out.
            if (Place.Id == FName(TEXT("sunday_pool"))) { continue; }
            Animals->SetExclusion(Place.Id, Land.On(Place.At.X, Place.At.Y), Place.Id == FName(TEXT("mercy")) ? 7000.0 : 1800.0);
        }
        Animals->SetPlayerHorse(Horse);
        Animals->OnWildlifeEvent.AddUObject(this, &ATNWKOpeningDirector::HandleWildlife);
        Animals->Start(FTNWKWildlifeSettings());
    }
    if (UTNWKPaperSubsystem* Paper = GetGameInstance()->GetSubsystem<UTNWKPaperSubsystem>())
    {
        FTNWKSurveyMapModel& Map = Paper->GetMap();
        Map.SetMarks(FTNWKMapMarks());
        Map.Frames = { FTNWKMapFrame::Ground(FBox2D(FVector2D(FLand::MinX, FLand::MinY), FVector2D(FLand::MaxX, FLand::MaxY)), FVector2D::ZeroVector, FVector2f(215.0f, 275.0f), 0.0f) };
        Map.SetSurvey(Map.Frames[0], FLand::Roads(), FLand::Creek());
    }
    if (UTNWKTalkDirector* Talkers = UTNWKTalkDirector::Get(this))
    {
        for (const TPair<FName, TObjectPtr<ATNWKGreyboxPerson>>& Each : People) { Talkers->AddResident(Each.Key); }
        Talkers->SetPlayer(TEXT("amos"));
    }
}

void ATNWKOpeningDirector::EndLiving()
{
    if (UTNWKWildlifeDirector* Animals = UTNWKWildlifeDirector::Get(this))
    {
        Animals->OnWildlifeEvent.RemoveAll(this);
        Animals->Stop();
    }
    UTNWKPaperSubsystem* Paper = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTNWKPaperSubsystem>() : nullptr;
    if (Paper && Paper->IsOpen()) { Paper->Close(); }
}

void ATNWKOpeningDirector::HandleWildlife(const FTNWKWildlifeEvent& Event)
{
    if (Event.Kind == ETNWKWildlifeEventKind::PredatorNearHorse)
    {
        if (UTNWKHorseSenseSubsystem* Senses = UTNWKHorseSenseSubsystem::Get(this)) { Senses->ReportSudden(ETNWKHorseStimulus::Predator, Event.Location, 0.5f, 30.0f); }
    }
    else if (Sound && Event.Kind == ETNWKWildlifeEventKind::TookOff)
    {
        for (int32 Beat = 0; Beat < 3; ++Beat) { Sound->PlayAt(ETNWKSynthSound::Paper, Event.Location, 0.22f, 0.8f + 0.15f * Beat); }
    }
    else if (Sound && Event.Kind == ETNWKWildlifeEventKind::Ran)
    {
        Sound->PlayAt(ETNWKSynthSound::Hoof, Event.Location, 0.3f, 1.3f);
    }
}

/** The horse has a mind of its own on a free day; a mission has it held, so nothing it does can upset a scene. */
void ATNWKOpeningDirector::TickLiving(float DeltaSeconds)
{
    ATNWKPlayerCharacter* Amos = Player();
    if (!Amos || !Horse) { return; }
    UTNWKHorseBehaviourComponent* Mind = Horse->GetBehaviour();
    const bool bRiding = Amos->GetHorse() == Horse;
    if (Mind)
    {
        if (bHorseHeld == bRoaming)
        {
            bHorseHeld = !bRoaming;
            if (bHorseHeld) { Mind->Stay(); }
            Mind->SetHeldByScene(bHorseHeld);
        }
        if (bRoaming && bWasRiding && !bRiding) { Mind->Graze(5.0f); }
    }
    bWasRiding = bRiding;

    const FVector At = PlayerLocation();
    const bool bIndoors = FMath::Abs(At.X) < 400.0 && FMath::Abs(At.Y - 1200.0) < 300.0;
    UTNWKWeatherController* Weather = UTNWKWeatherController::Get(GetWorld());
    if (Weather) { Weather->SetSheltered(bIndoors); }

    if ((LivingIn -= DeltaSeconds) > 0.0f) { return; }
    LivingIn = 0.2f;
    if (UTNWKPaperSubsystem* Paper = GetGameInstance()->GetSubsystem<UTNWKPaperSubsystem>())
    {
        Paper->UpdatePlayer(At, static_cast<float>(bRiding ? Horse->GetActorRotation().Yaw : Amos->GetActorRotation().Yaw));
        if (Roam.IsValid())
        {
            for (const FTNWKValleyPlace& Place : FTNWKValleyShape::Places())
            {
                const ETNWKPlaceMemory Known = Roam->GetMemory(Place.Id);
                if (Known == ETNWKPlaceMemory::Found) { Paper->GetMap().MarkVisited(Place.Id); }
                else if (Known == ETNWKPlaceMemory::Heard) { Paper->GetMap().HearOf(Place.Id); }
            }
        }
    }
    if (UTNWKTalkDirector* Talkers = UTNWKTalkDirector::Get(this))
    {
        Talkers->SetMission(RunningMission);
        Talkers->SetQuiet(!bRoaming || CoverApi->IsCovered());
    }

    const bool bCovered = CoverApi->IsCovered();
    const bool bMemory = At.X < -200000.0;
    const bool bAway = FMath::Abs(At.X) > 200000.0;
    const double Water = bAway ? -1.0 : FMath::Max(0.0, FTNWKValleyShape::CreekDistance(FVector2D(At)));
    const bool bInMercy = !bAway && At.Size2D() < 6500.0;
    const float Hour = Atmosphere.IsValid() ? Atmosphere->GetClockMinutes() / 60.0f : 12.0f;
    const ETNWKSoundPlace Outside = bMemory ? ETNWKSoundPlace::Memory1891 : bInMercy ? ETNWKSoundPlace::Mercy : Water >= 0.0 && Water < 2500.0 ? ETNWKSoundPlace::Creek : ETNWKSoundPlace::Valley;
    const ETNWKSoundSeason Season = bMemory ? ETNWKSoundSeason::Winter : ETNWKSoundSeason::Spring;
    const float Volume = TNWKPlayerOptions::WorldVolume(FrontEnd->GetSettings());
    if (UTNWKSoundscape* Outdoors = UTNWKSoundscape::Get(this))
    {
        FTNWKSoundscapeContext Context;
        Context.Place = bIndoors ? ETNWKSoundPlace::Interior : Outside;
        Context.Season = Season;
        Context.Hour = Hour;
        Context.WaterDistanceCm = static_cast<float>(Water);
        Context.bCovered = bCovered;
        if (Weather) { Context.SetWeather(FName(TNWKAtmosphere::LexWeather(static_cast<ETNWKAtmosphereWeather>(Weather->GetNow().State)))); }
        Outdoors->SetContext(Context);
        Outdoors->SetVolume(Volume);
    }
    if (UTNWKMusicDirector* Music = UTNWKMusicDirector::Get(this))
    {
        FTNWKMusicContext Context;
        Context.Mission = RunningMission;
        Context.Stage = RunningStage;
        Context.Place = Outside;
        Context.Season = Season;
        Context.Activity = bPlayerSeated ? ETNWKMusicActivity::AtTheTable : bRiding ? ETNWKMusicActivity::Riding : bCarrying ? ETNWKMusicActivity::Working : ETNWKMusicActivity::OnFoot;
        Context.Hour = Hour;
        Context.RideSpeed = bRiding ? static_cast<float>(Horse->GetVelocity().Size2D() / 100.0) : 0.0f;
        Context.bCovered = bCovered;
        Music->SetContext(Context);
        Music->SetVolume(TNWKPlayerOptions::MusicVolume(FrontEnd->GetSettings()));
    }
}

void ATNWKOpeningDirector::Whistle()
{
    ATNWKPlayerCharacter* Amos = Player();
    if (!bRoaming || !bHasControl || !Amos || !Horse || CoverApi->IsCovered() || Hud->IsMenuOpen() || Amos->GetHorse()) { return; }
    if (Sound) { Sound->PlayFlat(ETNWKSynthSound::Whistle, 0.4f); }
    UTNWKHorseSenseSubsystem* Senses = UTNWKHorseSenseSubsystem::Get(this);
    if (!Senses || !Horse->GetBehaviour()) { return; }
    // Until Amos has ridden this horse nobody has told it whose it is.
    if (Senses->FindLastRidden(Amos)) { Senses->Whistle(Amos); }
    else { Horse->GetBehaviour()->ComeTo(Amos); }
}

void ATNWKOpeningDirector::OpenMap() { OpenPaper(true); }
void ATNWKOpeningDirector::OpenNotebook() { OpenPaper(false); }

void ATNWKOpeningDirector::OpenPaper(bool bMap)
{
    UTNWKPaperSubsystem* Paper = GetGameInstance()->GetSubsystem<UTNWKPaperSubsystem>();
    if (!Paper || Paper->IsOpen() || !bHasControl || Hud->IsMenuOpen() || FrontEnd->IsOpen() || Subtitles->IsChoiceOpen() || CoverApi->GetPhase() != ETNWKCoverPhase::Clear) { return; }
    if (bRoaming && Roam.IsValid() && !Roam->GetActiveActivity().IsNone()) { return; }
    const FStoryJournalState* Journal = Story->GetJournalState();
    FTNWKPaperStory Page;
    Page.Protagonist = Journal->Protagonist();
    Page.Mission = RunningMission;
    Page.Objective = Hud->GetObjective();
    if (const FStoryVariantDef* Mercy = Journal->Resolve(TEXT("mercy.layer"))) { Page.MercyState = Mercy->Id; }
    for (const FName Mission : { FName(TEXT("P01")), FName(TEXT("P02")), FName(TEXT("C1_01")) })
    {
        FStoryMissionView View;
        if (Journal->GetMission(Mission, View) && View.IsComplete()) { Page.Completed.Add(Mission); }
    }
    for (const FStoryEvent& Event : Journal->World().Journal())
    {
        if (Event.Type != EStoryEventType::FundEntry) { continue; }
        FTNWKFundLine& Line = Page.Fund.AddDefaulted_GetRef();
        Line.Kind = Event.Fund.Kind;
        Line.Amount = Event.Fund.Amount;
        Line.Source = Event.Source;
    }
    if (Sound) { Sound->PlayFlat(ETNWKSynthSound::Paper, 0.35f); }
    UGameplayStatics::SetGamePaused(this, true);
    Paper->Open(Page, bMap ? ETNWKPaperTab::Map : ETNWKPaperTab::Notebook, FSimpleDelegate::CreateWeakLambda(this, [this]()
    {
        UGameplayStatics::SetGamePaused(this, false);
        CaptureIn = 0.0f;
    }));
}

bool ATNWKOpeningDirector::IsReading() const
{
    const UTNWKPaperSubsystem* Paper = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTNWKPaperSubsystem>() : nullptr;
    return Paper && Paper->IsOpen();
}

#undef LOCTEXT_NAMESPACE
