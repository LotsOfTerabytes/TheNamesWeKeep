// The Names We Keep: unofficial fan concept. Automation `TNWK.Audio.Music` (US-AUD-05). Headless: no audio device.
#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Music/TNWKMusicMind.h"
#include "Music/TNWKScorePlayer.h"
#include "Music/TNWKSpeechWatch.h"
#include "Music/Tests/TNWKPcmProbe.h"
#include "UObject/UnrealType.h"

#define TNWK_MUSIC_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace TNWKMusicTests
{
    constexpr float MusicFrame = 1.f / 30.f;

    FTNWKScoreCommand Command(uint32 Play, TNWKScore::EPiece Piece, uint8 Stems = 0x0F)
    {
        FTNWKScoreCommand Out;
        Out.Play = Play;
        Out.Piece = Piece;
        Out.Stems = Stems;
        return Out;
    }

    FTNWKMusicContext Riding(float Speed)
    {
        FTNWKMusicContext Context;
        Context.Activity = ETNWKMusicActivity::Riding;
        Context.Place = ETNWKSoundPlace::Valley;
        Context.RideSpeed = Speed;
        return Context;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// What the music may know (criterion 1): the same moment always resolves the same way, and no choice can reach it.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKMusicResolveTest, "TNWK.Audio.Music.Resolve", TNWK_MUSIC_TEST_FLAGS)

bool FTNWKMusicResolveTest::RunTest(const FString& Parameters)
{
    using namespace TNWKMusicTests;
    using namespace TNWKPcmProbe;
    for (TFieldIterator<FProperty> It(FTNWKMusicContext::StaticStruct()); It; ++It)
    {
        const FString Name = It->GetName();
        for (const TCHAR* Banned : { TEXT("Choice"), TEXT("Outcome"), TEXT("Fact"), TEXT("Band"), TEXT("Conduct"), TEXT("Bond"), TEXT("Honour"), TEXT("Trust") })
        {
            TestFalse(FString::Printf(TEXT("%s: the music is never told about %s"), *Name, Banned), Name.Contains(Banned));
        }
    }

    const auto At = [](const TCHAR* Mission, const TCHAR* Stage)
    {
        FTNWKMusicContext Context;
        Context.Mission = FName(Mission);
        Context.Stage = FName(Stage);
        return FTNWKMusicMind::Resolve(Context);
    };
    TestTrue(TEXT("P01's carry is work"), At(TEXT("P01"), TEXT("carry")) == ETNWKMusicState::Work);
    TestTrue(TEXT("Stage names ignore case, as packaged builds do"), At(TEXT("p01"), TEXT("Supper")) == ETNWKMusicState::Supper);
    TestTrue(TEXT("The 1891 memory has its own music"), At(TEXT("P02"), TEXT("memory")) == ETNWKMusicState::Memory1891);
    TestTrue(TEXT("C2_01's corral is silent"), At(TEXT("C2_01"), TEXT("night")) == ETNWKMusicState::Silence);
    TestTrue(TEXT("Every stage of C2_05 is silent"), At(TEXT("C2_05"), TEXT("answer")) == ETNWKMusicState::Silence);
    TestTrue(TEXT("C4_04's meeting is silent"), At(TEXT("C4_04"), TEXT("meeting")) == ETNWKMusicState::Silence);
    TestTrue(TEXT("C6_05's folded cloth is silent"), At(TEXT("C6_05"), TEXT("fold")) == ETNWKMusicState::Silence);

    FTNWKMissionMusicRow Row;
    Row.Mission = TEXT("P01");
    Row.Stage = TEXT("carry");
    Row.State = ETNWKMusicState::Silence;
    FTNWKMusicContext Context;
    Context.Mission = TEXT("P01");
    Context.Stage = TEXT("carry");
    const TArray<FTNWKMissionMusicRow> Rows = { Row };
    TestTrue(TEXT("A data row wins over the one in code"), FTNWKMusicMind::Resolve(Context, Rows) == ETNWKMusicState::Silence);

    FTNWKMusicContext Free;
    TestTrue(TEXT("Free roam by day"), FTNWKMusicMind::Resolve(Free) == ETNWKMusicState::Explore);
    Free.Hour = 22.f;
    TestTrue(TEXT("Free roam by night"), FTNWKMusicMind::Resolve(Free) == ETNWKMusicState::NightFire);
    Free.Activity = ETNWKMusicActivity::UnderThreat;
    TestTrue(TEXT("Somebody means harm"), FTNWKMusicMind::Resolve(Free) == ETNWKMusicState::Danger);
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Scheduling: an hour of riding (criterion 6), covers (criterion 4), a death (criterion 3), and somebody talking.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKMusicScheduleTest, "TNWK.Audio.Music.Schedule", TNWK_MUSIC_TEST_FLAGS)

bool FTNWKMusicScheduleTest::RunTest(const FString& Parameters)
{
    using namespace TNWKMusicTests;
    using namespace TNWKPcmProbe;
    {
        FTNWKMusicMind Mind;
        double Sounding = 0.0;
        double StoppedAt = -1.0;
        double LastPaceChange = -100.0;
        double SpeedSince = 0.0;
        int32 LastPace = 0;
        int32 LastWant = 0;
        int32 Starts = 0;
        bool bWas = false;
        static constexpr float Speeds[] = { 1.6f, 3.6f, 6.5f, 11.f, 3.6f };
        static constexpr int32 Paces[] = { 0, 1, 2, 2, 1 };
        for (int32 Tick = 0; Tick < 60 * 60 * 30; ++Tick)
        {
            const double Now = Tick / 30.0;
            const int32 Gait = static_cast<int32>(Now / 19.0) % static_cast<int32>(UE_ARRAY_COUNT(Speeds));
            Mind.Tick(MusicFrame, Riding(Speeds[Gait]));
            if (Paces[Gait] != LastWant) { LastWant = Paces[Gait]; SpeedSince = Now; }
            if (Mind.GetPace() != LastPace)
            {
                if (Now - LastPaceChange < 3.9) { AddError(FString::Printf(TEXT("Parts changed twice in %.1f s"), Now - LastPaceChange)); }
                LastPace = Mind.GetPace();
                LastPaceChange = Now;
            }
            if (Mind.GetPace() != LastWant && Now - SpeedSince > 0.5) { AddError(FString::Printf(TEXT("At %.1f s the parts had not followed the horse"), Now)); break; }
            if (Mind.IsSounding())
            {
                Sounding += MusicFrame;
                if (!bWas)
                {
                    ++Starts;
                    if (StoppedAt >= 0.0) { TestTrue(FString::Printf(TEXT("A rest of %.0f s is 90 to 240"), Now - StoppedAt), Now - StoppedAt > 89.0 && Now - StoppedAt < 241.0); }
                }
            }
            else if (bWas) { StoppedAt = Now; }
            bWas = Mind.IsSounding();
        }
        const double Fill = Sounding / 3600.0;
        AddInfo(FString::Printf(TEXT("An hour's ride: %d pieces, music %.0f%% of the time"), Starts, Fill * 100.0));
        TestTrue(TEXT("There is some music"), Fill > 0.10);
        TestTrue(TEXT("The valley is quiet at least 60% of the time"), Fill <= 0.40);
    }
    {
        // A cover: down with its 0.3 s fade, nothing under the card, and the new place's music within a second.
        FTNWKMusicMind Mind;
        FTNWKMusicContext Context;
        Context.Mission = TEXT("P01");
        Context.Stage = TEXT("carry");
        for (int32 Tick = 0; Tick < 30 * 40; ++Tick) { Mind.Tick(MusicFrame, Context); }
        TestTrue(TEXT("Music has begun"), Mind.IsSounding());
        Context.bCovered = true;
        Mind.Tick(MusicFrame, Context);
        TestTrue(TEXT("A cover takes the music down at once"), !Mind.IsSounding() && Mind.GetCommand().CutSeconds > 0.f && Mind.GetCommand().CutSeconds <= 0.3f);
        Context.Mission = TEXT("P02");
        Context.Stage = TEXT("memory");
        for (int32 Tick = 0; Tick < 300; ++Tick) { Mind.Tick(MusicFrame, Context); TestFalse(TEXT("Nothing scores a card"), Mind.IsSounding()); }
        Context.bCovered = false;
        for (int32 Tick = 0; Tick < 30 && !Mind.IsSounding(); ++Tick) { Mind.Tick(MusicFrame, Context); }
        TestTrue(TEXT("The new scene's music is in within a second of the reveal"), Mind.IsSounding() && Mind.GetCommand().Piece == TNWKScore::EPiece::Memory1891);
    }
    {
        // A death during a fight.
        FTNWKMusicMind Mind;
        FTNWKMusicContext Context;
        Context.Mission = TEXT("C4_03");
        Context.Stage = TEXT("gate");
        for (int32 Tick = 0; Tick < 60; ++Tick) { Mind.Tick(MusicFrame, Context); }
        TestTrue(TEXT("The fight has music"), Mind.IsSounding());
        Mind.MarkDeath();
        int32 Ticks = 0;
        while (Mind.IsSounding() && Ticks < 60) { Mind.Tick(MusicFrame, Context); ++Ticks; }
        TestTrue(TEXT("A death brings silence within 2 s, fade included"), Ticks * MusicFrame + Mind.GetCommand().CutSeconds <= 2.f && Mind.GetCommand().CutSeconds > 0.f);
        const uint32 Play = Mind.GetCommand().Play;
        for (int32 Tick = 0; Tick < 30 * 120; ++Tick) { Mind.Tick(MusicFrame, Context); }
        TestTrue(TEXT("It stays silent while the scene lasts"), Mind.GetCommand().Play == Play);
    }
    {
        // Talk: down by the class of the speaker, held between lines, and nothing starts across a line.
        FTNWKMusicMind Mind;
        const FTNWKMusicContext Context = Riding(3.6f);
        for (int32 Tick = 0; Tick < 30 * 60; ++Tick) { Mind.SetSpeech(-9.f, true, false); Mind.Tick(MusicFrame, Context); }
        TestFalse(TEXT("No piece starts while people talk"), Mind.IsSounding());
        TestEqual(TEXT("The score is down 9 dB under a story line"), Mind.GetCommand().DuckDb, -9.f);
        for (int32 Tick = 0; Tick < 15; ++Tick) { Mind.Tick(MusicFrame, Context); }
        TestEqual(TEXT("It stays down between two lines"), Mind.GetCommand().DuckDb, -9.f);
        for (int32 Tick = 0; Tick < 60; ++Tick) { Mind.Tick(MusicFrame, Context); }
        TestTrue(TEXT("Then it may begin"), Mind.IsSounding() && Mind.GetCommand().DuckDb == 0.f);
        for (int32 Tick = 0; Tick < 30; ++Tick) { Mind.SetSpeech(-9.f, true, true); Mind.Tick(MusicFrame, Context); }
        TestFalse(TEXT("The score is silent while somebody sings"), Mind.IsSounding());
    }
    {
        FTNWKSpeechWatch Watch;
        FTNWKConversationHandle One;
        One.Index = 1;
        FTNWKConversationHandle Two;
        Two.Index = 2;
        Watch.Started(One, ETNWKPriorityClass::Bark, false);
        TestTrue(TEXT("A bark ducks nothing"), Watch.ScoreDuckDb() == 0.f && !Watch.HoldsPhrases());
        Watch.Started(Two, ETNWKPriorityClass::Companion, false);
        TestEqual(TEXT("A companion ducks 6 dB"), Watch.ScoreDuckDb(), -6.f);
        Watch.Ended(Two);
        Watch.Ended(One);
        TestFalse(TEXT("Then nobody is speaking"), Watch.IsAnyoneSpeaking());
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// The sound itself: level, clipping, bar lines, joins and cost.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKMusicSoundTest, "TNWK.Audio.Music.Sound", TNWK_MUSIC_TEST_FLAGS)

bool FTNWKMusicSoundTest::RunTest(const FString& Parameters)
{
    using namespace TNWKMusicTests;
    using namespace TNWKPcmProbe;
    using namespace TNWKScore;
    {
        FTNWKScorePlayer Idle;
        TArray<int16> Out;
        Render(Idle, Out, 0.5f);
        TestEqual(TEXT("With nothing asked for it is exactly silent"), Peak(Out), 0.f);
    }

    double Spent = 0.0;
    double Made = 0.0;
    for (int32 Which = 1; Which < static_cast<int32>(EPiece::Count); ++Which)
    {
        const EPiece Id = static_cast<EPiece>(Which);
        const FPiece* Piece = Find(Id);
        if (!TestNotNull(TEXT("Every piece exists"), Piece)) { return false; }
        FTNWKScorePlayer Player;
        TArray<FTNWKScorePlayer::FTrace> Trace;
        Player.SetTrace(&Trace);
        Player.Send(Command(1, Id));
        TArray<int16> Out;
        const float Length = FMath::Min(static_cast<float>(FormBars(*Piece)) * SecondsPerBar(*Piece), 30.f);
        const double Before = FPlatformTime::Seconds();
        Render(Player, Out, Length);
        Spent += FPlatformTime::Seconds() - Before;
        Made += Length;
        const float Loudest = Peak(Out);
        const float Level = Rms(Out, 2.f, Length);
        AddInfo(FString::Printf(TEXT("%s: peak %.3f, rms %.4f, kink %.3f"), Piece->Name, Loudest, Level, Kink(Out, 0.f, Length)));
        TestTrue(FString::Printf(TEXT("%s can be heard and stays a background"), Piece->Name), Level > 0.004f && Level < 0.045f);
        TestTrue(FString::Printf(TEXT("%s does not clip"), Piece->Name), Loudest < 0.6f);

        // Parts come in on their bar (or half-bar) line, to the sample.
        const double Quantum = SecondsPerBar(*Piece) * TNWKSynthKit::Rate * Piece->Quantum / Piece->StepsPerBar;
        for (const FTNWKScorePlayer::FTrace& Each : Trace)
        {
            if (Each.What != FTNWKScorePlayer::ETrace::StemIn && Each.What != FTNWKScorePlayer::ETrace::PhraseStart) { continue; }
            const double Off = FMath::Abs(Each.Frame / Quantum - FMath::RoundToDouble(Each.Frame / Quantum)) * Quantum;
            if (Off > 40.0) { AddError(FString::Printf(TEXT("%s: a part came in %.0f samples off the bar"), Piece->Name, Off)); }
        }
    }
    const double Share = Spent / Made;
    AddInfo(FString::Printf(TEXT("Cost: %.2f ms for each second of music, %.3f ms a 1,024-frame buffer"), Share * 1000.0, Share * 1024.0 / 48.0));
    TestTrue(TEXT("A second of music costs under 40 ms (0.85 ms a buffer)"), Share < 0.040);

    {
        // Changing piece and parts, then leaving: no join is rougher than the plucks themselves.
        FTNWKScorePlayer Player;
        TArray<FTNWKScorePlayer::FTrace> Trace;
        Player.SetTrace(&Trace);
        TArray<int16> Out;
        Player.Send(Command(1, EPiece::Road, Bit(EStem::Drone)));
        Render(Player, Out, 6.f);
        const float Bowed = Kink(Out, 0.f, 6.f);
        Player.Send(Command(2, EPiece::Tension, Bit(EStem::Drone)));
        Render(Player, Out, 6.f);
        FTNWKScoreCommand Ducked = Command(2, EPiece::Tension, Bit(EStem::Drone));
        Ducked.DuckDb = -9.f;
        Player.Send(Ducked);
        Render(Player, Out, 4.f);
        FTNWKScoreCommand Cut = Command(2, EPiece::None, 0);
        Cut.CutSeconds = 0.3f;
        Player.Send(Cut);
        Render(Player, Out, 1.f);
        AddInfo(FString::Printf(TEXT("Joins under the bow alone: %.4f, steady %.4f"), Kink(Out, 6.f, 17.f), Bowed));
        TestTrue(TEXT("No click where one piece takes over, ducks or is cut"), Kink(Out, 6.f, 17.f) < Bowed * 1.6f + 0.002f);
        TestTrue(TEXT("The new piece waited for the bar"), Trace.ContainsByPredicate([](const FTNWKScorePlayer::FTrace& Each)
        {
            return Each.What == FTNWKScorePlayer::ETrace::PieceEnd && Each.Frame > 6 * TNWKSynthKit::Rate;
        }));
        TestEqual(TEXT("A cover's fade is complete in 0.35 s"), Rms(Out, 16.36f, 17.f), 0.f);
        const float Up = Rms(Out, 10.f, 12.f);
        const float Down = Rms(Out, 14.f, 16.f);
        const float Db = ToDb(Down) - ToDb(Up);
        TestTrue(FString::Printf(TEXT("A duck of 9 dB is about that (%.1f)"), Db), Db < -6.f && Db > -12.f);
    }
    {
        // Phrases wait for whoever is talking.
        FTNWKScorePlayer Player;
        TArray<FTNWKScorePlayer::FTrace> Trace;
        Player.SetTrace(&Trace);
        TArray<int16> Out;
        FTNWKScoreCommand Talking = Command(1, EPiece::Mercy);
        Talking.bHoldPhrases = true;
        Player.Send(Talking);
        Render(Player, Out, 12.f);
        const auto IsPhrase = [](const FTNWKScorePlayer::FTrace& Each) { return Each.What == FTNWKScorePlayer::ETrace::PhraseStart; };
        TestFalse(TEXT("No phrase starts across a line"), Trace.ContainsByPredicate(IsPhrase));
        Player.Send(Command(1, EPiece::Mercy));
        Render(Player, Out, 3.f);
        TestTrue(TEXT("The next bar after it does"), Trace.ContainsByPredicate(IsPhrase));
    }
    {
        // In tune: strike A3 and count how long eight turns of the string take.
        TNWKSynthKit::FNoise Noise(11);
        TNWKSynthKit::FPluck String;
        String.Strike(TNWKSynthKit::MidiToHz(57.f), 0.8f, 4.f, 0.5f, 0.f, Noise);
        TArray<float> Heard;
        for (int32 Index = 0; Index < TNWKSynthKit::Rate / 2; ++Index) { Heard.Add(String.Next()); }
        const float Turn = TNWKSynthKit::RateF / 220.f;
        int32 Best = 0;
        double Most = -1.0;
        for (int32 Lag = FMath::FloorToInt32(Turn * 8.f * 0.98f); Lag < FMath::CeilToInt32(Turn * 8.f * 1.02f); ++Lag)
        {
            double Sum = 0.0;
            for (int32 Index = 4800; Index < 16000; ++Index) { Sum += Heard[Index] * Heard[Index + Lag]; }
            if (Sum > Most) { Most = Sum; Best = Lag; }
        }
        TestTrue(FString::Printf(TEXT("A3 sounds at %.2f Hz"), 8.f * TNWKSynthKit::RateF / Best), FMath::Abs(8.f * TNWKSynthKit::RateF / Best - 220.f) < 0.3f);
    }
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
