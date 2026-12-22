// The Names We Keep: unofficial fan concept.
#include "Music/TNWKMusicMind.h"

namespace TNWKMusicMind
{
    /** A change has to last this long before the music follows it, so nothing the player just did gets a sting. */
    constexpr float SettleSeconds = 10.f;
    constexpr float UrgentSettleSeconds = 0.4f;
    constexpr float CoverCut = 0.3f;
    constexpr float SilenceCut = 1.5f;
    constexpr float DeathSeconds = 30.f;
    /** Lines in one conversation are a third of a second apart; stay down between them. */
    constexpr float SpeechTail = 1.2f;
    constexpr float PaceHold = 4.f;

    bool IsQuiet(ETNWKMusicState State) { return State == ETNWKMusicState::Silence || State == ETNWKMusicState::Hold; }

    bool IsUrgent(ETNWKMusicState State)
    {
        return IsQuiet(State) || State == ETNWKMusicState::Tension || State == ETNWKMusicState::Danger || State == ETNWKMusicState::Memory1891;
    }

    bool IsNight(float Hour) { return Hour >= 20.f || Hour < 5.f; }

    const FTNWKMissionMusicRow* FindRow(TConstArrayView<FTNWKMissionMusicRow> In, FName Mission, FName Stage)
    {
        const FTNWKMissionMusicRow* Whole = nullptr;
        for (const FTNWKMissionMusicRow& Row : In)
        {
            if (Row.Mission != Mission) { continue; }
            if (Row.Stage == Stage) { return &Row; }
            if (Row.Stage.IsNone()) { Whole = &Row; }
        }
        return Whole;
    }

    TArray<FTNWKMissionMusicRow> MakeRows()
    {
        TArray<FTNWKMissionMusicRow> Rows;
        const auto Row = [&Rows](const TCHAR* Mission, const TCHAR* Stage, ETNWKMusicState State)
        {
            FTNWKMissionMusicRow& Each = Rows.AddDefaulted_GetRef();
            Each.Mission = FName(Mission);
            Each.Stage = Stage != nullptr ? FName(Stage) : NAME_None;
            Each.State = State;
        };
        Row(TEXT("P01"), TEXT("carry"), ETNWKMusicState::Work);
        Row(TEXT("P01"), TEXT("doorway"), ETNWKMusicState::Work);
        Row(TEXT("P01"), TEXT("level"), ETNWKMusicState::Work);
        Row(TEXT("P01"), TEXT("supper"), ETNWKMusicState::Supper);
        Row(TEXT("P01"), TEXT("promise"), ETNWKMusicState::Supper);
        Row(TEXT("P02"), TEXT("ride"), ETNWKMusicState::Ride);
        Row(TEXT("P02"), TEXT("roadside"), ETNWKMusicState::Tension);
        Row(TEXT("P02"), TEXT("notice"), ETNWKMusicState::Hold);
        Row(TEXT("P02"), TEXT("memory"), ETNWKMusicState::Memory1891);
        Row(TEXT("C1_01"), TEXT("ride"), ETNWKMusicState::Ride);
        Row(TEXT("C1_01"), TEXT("stop_coach"), ETNWKMusicState::Tension);
        Row(TEXT("C1_01"), TEXT("allocate"), ETNWKMusicState::Hold);
        Row(TEXT("C1_01"), TEXT("supper"), ETNWKMusicState::Supper);
        // Silences the dialogue draft asks for by name.
        Row(TEXT("C2_01"), TEXT("night"), ETNWKMusicState::Silence);
        Row(TEXT("C2_05"), nullptr, ETNWKMusicState::Silence);
        Row(TEXT("C4_04"), nullptr, ETNWKMusicState::Silence);
        Row(TEXT("C6_05"), TEXT("fold"), ETNWKMusicState::Silence);
        // The only music at this supper is what people sing.
        Row(TEXT("C2_03"), TEXT("supper"), ETNWKMusicState::Silence);
        Row(TEXT("C3_03"), TEXT("ambush"), ETNWKMusicState::Danger);
        Row(TEXT("C4_03"), nullptr, ETNWKMusicState::Danger);
        Row(TEXT("C5_04"), TEXT("arrive"), ETNWKMusicState::Tension);
        Row(TEXT("C5_04"), nullptr, ETNWKMusicState::Danger);
        return Rows;
    }
}

FTNWKMusicMind::FTNWKMusicMind(int32 Seed)
    : Random(Seed)
{
}

TConstArrayView<FTNWKMissionMusicRow> FTNWKMusicMind::BuiltInRows()
{
    static const TArray<FTNWKMissionMusicRow> Built = TNWKMusicMind::MakeRows();
    return Built;
}

ETNWKMusicState FTNWKMusicMind::Resolve(const FTNWKMusicContext& Context, TConstArrayView<FTNWKMissionMusicRow> InRows)
{
    if (!Context.Mission.IsNone())
    {
        const FTNWKMissionMusicRow* Row = TNWKMusicMind::FindRow(InRows, Context.Mission, Context.Stage);
        if (Row == nullptr) { Row = TNWKMusicMind::FindRow(BuiltInRows(), Context.Mission, Context.Stage); }
        if (Row != nullptr) { return Row->State; }
    }
    if (Context.Place == ETNWKSoundPlace::Memory1891) { return ETNWKMusicState::Memory1891; }
    const bool bNight = TNWKMusicMind::IsNight(Context.Hour);
    switch (Context.Activity)
    {
    case ETNWKMusicActivity::UnderThreat: return ETNWKMusicState::Danger;
    case ETNWKMusicActivity::Riding: return ETNWKMusicState::Ride;
    case ETNWKMusicActivity::Working: return ETNWKMusicState::Work;
    case ETNWKMusicActivity::AtTheTable: return bNight && Context.Place != ETNWKSoundPlace::Interior ? ETNWKMusicState::NightFire : ETNWKMusicState::Supper;
    case ETNWKMusicActivity::OnFoot:
    default: return bNight && Context.Place != ETNWKSoundPlace::Interior ? ETNWKMusicState::NightFire : ETNWKMusicState::Explore;
    }
}

void FTNWKMusicMind::Cue(ETNWKMusicState InState, const FTNWKMusicContext& Context, int32 InPace, TNWKScore::EPiece& OutPiece, uint8& OutStems)
{
    using namespace TNWKScore;
    OutPiece = EPiece::None;
    OutStems = 0;
    const uint8 LeadBit = Bit(EStem::Lead);
    const uint8 RollBit = Bit(EStem::Roll);
    const uint8 DroneBit = Bit(EStem::Drone);
    const uint8 DrumBit = Bit(EStem::Drum);
    const bool bHome = Context.Place == ETNWKSoundPlace::Mercy || Context.Place == ETNWKSoundPlace::Interior;
    switch (InState)
    {
    case ETNWKMusicState::Explore:
        OutPiece = bHome ? EPiece::Mercy : EPiece::Road;
        // Winter thins it to one string.
        OutStems = static_cast<uint8>(LeadBit | (Context.Season == ETNWKSoundSeason::Winter ? 0 : DroneBit));
        break;
    case ETNWKMusicState::Ride:
        OutPiece = EPiece::Road;
        OutStems = static_cast<uint8>(LeadBit | DroneBit | (InPace >= 1 ? RollBit : 0) | (InPace >= 2 ? DrumBit : 0));
        break;
    case ETNWKMusicState::Work:
        OutPiece = EPiece::Mercy;
        OutStems = static_cast<uint8>(LeadBit | RollBit);
        break;
    case ETNWKMusicState::Supper:
        OutPiece = EPiece::Mercy;
        OutStems = static_cast<uint8>(LeadBit | RollBit | DroneBit);
        break;
    case ETNWKMusicState::NightFire:
        OutPiece = EPiece::NightFire;
        OutStems = static_cast<uint8>(LeadBit | RollBit | DroneBit);
        break;
    case ETNWKMusicState::Tension:
        OutPiece = EPiece::Tension;
        OutStems = static_cast<uint8>(LeadBit | DroneBit);
        break;
    case ETNWKMusicState::Danger:
        OutPiece = EPiece::Tension;
        OutStems = static_cast<uint8>(LeadBit | DroneBit | DrumBit);
        break;
    case ETNWKMusicState::Memory1891:
        OutPiece = EPiece::Memory1891;
        OutStems = static_cast<uint8>(LeadBit | DroneBit);
        break;
    default:
        break;
    }
}

void FTNWKMusicMind::SetSpeech(float DuckDb, bool bHoldsPhrases, bool bInSung)
{
    if (DuckDb < 0.f || bHoldsPhrases || bInSung)
    {
        SpeechDuck = DuckDb;
        bSpeechHolds = bHoldsPhrases;
        bSung = bInSung;
        SinceSpeech = 0.f;
    }
}

void FTNWKMusicMind::SetHold(FName Reason, bool bHold)
{
    if (bHold) { Holds.AddUnique(Reason); }
    else { Holds.Remove(Reason); }
}

void FTNWKMusicMind::MarkDeath()
{
    bDeath = true;
    bDeathStageKnown = false;
    DeathLeft = TNWKMusicMind::DeathSeconds;
}

float FTNWKMusicMind::UsualRest()
{
    // Free roam: 90 to 240 s, and never less than one and a half times what was just heard, so the valley is quiet
    // at least 60% of the time. In a mission the story sets the pace, so the rests are shorter.
    return bInMission
        ? FMath::Max(static_cast<float>(Random.FRandRange(60.f, 120.f)), Heard * 1.2f)
        : FMath::Max(static_cast<float>(Random.FRandRange(90.f, 240.f)), Heard * 1.55f);
}

void FTNWKMusicMind::Start()
{
    using namespace TNWKScore;
    const FPiece* Music = Find(Piece);
    if (Music == nullptr) { return; }
    ++Command.Play;
    Command.Piece = Piece;
    Command.CutSeconds = 0.f;
    bSounding = true;
    Heard = 0.f;
    LeftInPiece = static_cast<float>(FormBars(*Music)) * SecondsPerBar(*Music);
}

void FTNWKMusicMind::Leave(float CutSeconds, float Rest)
{
    Command.Piece = TNWKScore::EPiece::None;
    Command.CutSeconds = CutSeconds;
    bSounding = false;
    RestLeft = Rest;
}

void FTNWKMusicMind::UpdatePace(float DeltaSeconds, const FTNWKMusicContext& Context)
{
    // Walk 1.6, trot 3.6, canter 6 and up, in metres a second, with a gap between going up and coming down.
    static constexpr float Up[] = { 2.6f, 5.2f };
    static constexpr float Down[] = { 2.0f, 4.4f };
    PaceHeldFor += DeltaSeconds;
    int32 Next = Pace;
    while (Next < 2 && Context.RideSpeed > Up[Next]) { ++Next; }
    while (Next > 0 && Context.RideSpeed < Down[Next - 1]) { --Next; }
    if (Next != Pace && PaceHeldFor >= TNWKMusicMind::PaceHold)
    {
        Pace = Next;
        PaceHeldFor = 0.f;
    }
}

void FTNWKMusicMind::Tick(float DeltaSeconds, const FTNWKMusicContext& Context)
{
    using namespace TNWKMusicMind;
    using namespace TNWKScore;
    DeltaSeconds = FMath::Clamp(DeltaSeconds, 0.f, 1.f);
    bInMission = !Context.Mission.IsNone();
    UpdatePace(DeltaSeconds, Context);

    SinceSpeech += DeltaSeconds;
    const bool bSpeaking = SinceSpeech < SpeechTail;
    Command.DuckDb = bSpeaking ? SpeechDuck : 0.f;
    Command.bHoldPhrases = bSpeaking && bSpeechHolds;

    // A death: the moment it is marked, whatever else is going on.
    if (bDeath)
    {
        if (!bDeathStageKnown)
        {
            bDeathStageKnown = true;
            DeathMission = Context.Mission;
            DeathStage = Context.Stage;
        }
        DeathLeft -= DeltaSeconds;
        const bool bMovedOn = Context.Mission != DeathMission || Context.Stage != DeathStage;
        if (DeathLeft <= 0.f && (bMovedOn || Context.Mission.IsNone())) { bDeath = false; }
    }

    if (Context.bCovered)
    {
        if (!bWasCovered)
        {
            bWasCovered = true;
            StateBeforeCover = State;
            Leave(CoverCut, bSounding ? UsualRest() : RestLeft);
        }
        // Follow the story while nobody can see: the new place is already settled when the cover lifts.
        State = bDeath ? ETNWKMusicState::Silence : Resolve(Context, Rows);
        Candidate = State;
        CandidateFor = 0.f;
        Cue(State, Context, Pace, Piece, Stems);
        return;
    }
    if (bWasCovered)
    {
        bWasCovered = false;
        if (State != StateBeforeCover) { RestLeft = FMath::Min(RestLeft, 0.2f); }
    }

    ETNWKMusicState Next = Resolve(Context, Rows);
    if (bDeath || (bSung && bSpeaking) || Holds.Num() > 0) { Next = ETNWKMusicState::Silence; }
    if (Next != Candidate)
    {
        Candidate = Next;
        CandidateFor = 0.f;
    }
    CandidateFor += DeltaSeconds;
    if (Candidate != State && CandidateFor >= (IsUrgent(Candidate) ? UrgentSettleSeconds : SettleSeconds))
    {
        // A threat ends its music when it ends. Anything gentler is allowed to finish what it was saying.
        const bool bLeaveNow = IsUrgent(Candidate) || IsUrgent(State);
        State = Candidate;
        const EPiece Before = Piece;
        Cue(State, Context, Pace, Piece, Stems);
        if (IsQuiet(State))
        {
            Leave(SilenceCut, UsualRest());
        }
        else if (Piece != Before)
        {
            if (bSounding && bLeaveNow) { Leave(0.f, bInMission ? 20.f : UsualRest()); }
            if (IsUrgent(State)) { RestLeft = 0.f; }
        }
    }
    else
    {
        // Same state: the parts may still change with the horse's pace.
        Cue(State, Context, Pace, Piece, Stems);
    }

    if (bSounding)
    {
        // Out of step with the place while an earlier piece finishes: only its tune and the bow stay.
        Command.Stems = Command.Piece == Piece ? Stems : static_cast<uint8>(Command.Stems & (Bit(EStem::Lead) | Bit(EStem::Drone)));
        Heard += DeltaSeconds;
        LeftInPiece -= DeltaSeconds;
        if (LeftInPiece <= 0.f && !Find(Command.Piece)->bLoops) { Leave(0.f, UsualRest()); }
        return;
    }
    Command.Stems = Stems;
    RestLeft -= DeltaSeconds;
    // Never begin across somebody's line. Threats do not wait for manners.
    const bool bWait = Command.bHoldPhrases && State != ETNWKMusicState::Danger;
    if (RestLeft <= 0.f && Piece != EPiece::None && !IsQuiet(State) && !bWait) { Start(); }
}
