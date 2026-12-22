// The Names We Keep: unofficial fan concept. Automation `TNWK.Audio.Soundscape` (US-AUD-01). Headless: no audio device.
#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Music/Tests/TNWKPcmProbe.h"
#include "Soundscape/TNWKSoundscapeModel.h"
#include "Soundscape/TNWKSoundscapeSynth.h"

#define TNWK_SOUNDSCAPE_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace TNWKSoundscapeTests
{
    using ELayer = ETNWKSoundLayer;

    FTNWKSoundscapeContext Outdoors(ETNWKSoundPlace Place, ETNWKSoundSeason Season, float Hour, const TCHAR* Weather)
    {
        FTNWKSoundscapeContext Out;
        Out.Place = Place;
        Out.Season = Season;
        Out.Hour = Hour;
        Out.SetWeather(FName(Weather));
        return Out;
    }

    FTNWKSoundscapeCommand Hear(const FTNWKSoundscapeContext& Context)
    {
        FTNWKSoundscapeCommand Out;
        Out.Mix = TNWKSoundscapeModel::Resolve(Context);
        Out.bQuick = Context.bCovered;
        return Out;
    }

    /** P01's yard on a clear spring morning, and C4_04's in the rain. */
    FTNWKSoundscapeContext Before() { return Outdoors(ETNWKSoundPlace::Mercy, ETNWKSoundSeason::Spring, 7.5f, TEXT("Clear")); }
    FTNWKSoundscapeContext After() { return Outdoors(ETNWKSoundPlace::Mercy, ETNWKSoundSeason::Autumn, 10.f, TEXT("Rain")); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSoundscapeLayersTest, "TNWK.Audio.Soundscape.Layers", TNWK_SOUNDSCAPE_TEST_FLAGS)

bool FTNWKSoundscapeLayersTest::RunTest(const FString&)
{
    using namespace TNWKSoundscapeTests;
    using TNWKSoundscapeModel::Resolve;

    const FTNWKSoundscapeMix Morning = Resolve(Before());
    TestTrue(TEXT("Birds sing on P01's morning"), Morning[ELayer::Songbirds] > 0.5f);
    TestEqual(TEXT("No rain on P01's morning"), Morning[ELayer::Rain], 0.f);
    TestEqual(TEXT("No crickets by day"), Morning[ELayer::Crickets], 0.f);

    const FTNWKSoundscapeMix Wet = Resolve(After());
    TestEqual(TEXT("No birdsong in C4_04's rain"), Wet[ELayer::Songbirds], 0.f);
    TestTrue(TEXT("Rain in C4_04"), Wet[ELayer::Rain] > 0.5f);
    TestEqual(TEXT("No roof over the yard"), Wet[ELayer::RainRoof], 0.f);

    FTNWKSoundscapeContext Indoors = After();
    Indoors.Place = ETNWKSoundPlace::Interior;
    const FTNWKSoundscapeMix Under = Resolve(Indoors);
    TestTrue(TEXT("Indoors the rain is on the roof"), Under[ELayer::RainRoof] > 0.5f && Under[ELayer::Rain] == 0.f);
    TestEqual(TEXT("And the rest is through the wall"), Under.Muffle, 1.f);

    const FTNWKSoundscapeMix SummerNight = Resolve(Outdoors(ETNWKSoundPlace::Valley, ETNWKSoundSeason::Summer, 23.5f, TEXT("Clear")));
    TestTrue(TEXT("Crickets, an owl and coyotes at night"), SummerNight[ELayer::Crickets] > 0.8f && SummerNight[ELayer::Owl] > 0.8f && SummerNight[ELayer::Coyote] > 0.8f);
    TestTrue(TEXT("No songbirds or day insects at night"), SummerNight[ELayer::Songbirds] == 0.f && SummerNight[ELayer::Insects] == 0.f);
    TestTrue(TEXT("Insects on a hot afternoon"), Resolve(Outdoors(ETNWKSoundPlace::Valley, ETNWKSoundSeason::Summer, 14.f, TEXT("Clear")))[ELayer::Insects] > 0.8f);

    const FTNWKSoundscapeMix Winter = Resolve(Outdoors(ETNWKSoundPlace::Mercy, ETNWKSoundSeason::Winter, 23.5f, TEXT("HeavySnow")));
    TestTrue(TEXT("Winter is wind and little else"), Winter[ELayer::Wind] > 0.2f && Winter[ELayer::Crickets] == 0.f && Winter[ELayer::Songbirds] == 0.f && Winter[ELayer::Owl] == 0.f);

    const FTNWKSoundscapeMix Memory = Resolve(Outdoors(ETNWKSoundPlace::Memory1891, ETNWKSoundSeason::Summer, 23.5f, TEXT("Clear")));
    TestTrue(TEXT("Nothing calls over 1891"), Memory[ELayer::Owl] == 0.f && Memory[ELayer::Coyote] == 0.f && Memory[ELayer::Songbirds] == 0.f && Memory[ELayer::Raven] == 0.f);

    FTNWKSoundscapeContext Walk = Before();
    float Last = 1.1f;
    bool bFalls = true;
    for (float Metres = 0.f; Metres <= 70.f; Metres += 5.f)
    {
        Walk.WaterDistanceCm = Metres * 100.f;
        const float Heard = Resolve(Walk)[ELayer::Creek];
        bFalls &= Heard <= Last;
        Last = Heard;
    }
    TestTrue(TEXT("The creek fades as the player walks away, and is gone by 70 m"), bFalls && Last == 0.f);

    // A day at two real minutes an hour, looked at every real second.
    bool bSmooth = true;
    for (int32 Season = 0; Season < 4; ++Season)
    {
        FTNWKSoundscapeContext Day = Outdoors(ETNWKSoundPlace::Valley, static_cast<ETNWKSoundSeason>(Season), 0.f, TEXT("Clear"));
        FTNWKSoundscapeMix Was = Resolve(Day);
        for (int32 Second = 1; Second <= 24 * 120; ++Second)
        {
            Day.Hour = FMath::Fmod(static_cast<float>(Second) / 120.f, 24.f);
            const FTNWKSoundscapeMix Is = Resolve(Day);
            for (int32 Layer = 0; Layer < FTNWKSoundscapeMix::LayerCount; ++Layer)
            {
                bSmooth &= FMath::Abs(Is.Gain[Layer] - Was.Gain[Layer]) < 0.05f;
            }
            Was = Is;
        }
    }
    TestTrue(TEXT("No hour of any day arrives with a step"), bSmooth);

    FTNWKSoundscapeContext Unknown;
    TestFalse(TEXT("Weather nobody has heard of is refused"), Unknown.SetWeather(FName(TEXT("Hail"))));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSoundscapeSoundTest, "TNWK.Audio.Soundscape.Sound", TNWK_SOUNDSCAPE_TEST_FLAGS)

bool FTNWKSoundscapeSoundTest::RunTest(const FString&)
{
    using namespace TNWKSoundscapeTests;
    using namespace TNWKPcmProbe;

    struct FScene
    {
        const TCHAR* Name;
        FTNWKSoundscapeContext Context;
        float Quietest;
        float Loudest;
    };
    FTNWKSoundscapeContext Inside = After();
    Inside.Place = ETNWKSoundPlace::Interior;
    FTNWKSoundscapeContext Water = Before();
    Water.WaterDistanceCm = 300.f;
    const FScene Scenes[] =
    {
        { TEXT("Spring morning, Mercy"), Before(), 0.0015f, 0.02f },
        { TEXT("Rain, Mercy"), After(), 0.008f, 0.05f },
        { TEXT("Rain, indoors"), Inside, 0.003f, 0.03f },
        { TEXT("By the creek"), Water, 0.004f, 0.03f },
        { TEXT("Summer noon, valley"), Outdoors(ETNWKSoundPlace::Valley, ETNWKSoundSeason::Summer, 14.f, TEXT("Clear")), 0.0015f, 0.02f },
        { TEXT("Summer night, valley"), Outdoors(ETNWKSoundPlace::Valley, ETNWKSoundSeason::Summer, 23.5f, TEXT("Clear")), 0.0015f, 0.02f },
        { TEXT("Storm, valley"), Outdoors(ETNWKSoundPlace::Valley, ETNWKSoundSeason::Summer, 14.f, TEXT("Thunderstorm")), 0.015f, 0.08f }
    };
    TArray<int16> Pcm;
    for (const FScene& Scene : Scenes)
    {
        FTNWKSoundscapeSynth Synth;
        Synth.Send(Hear(Scene.Context));
        Pcm.Reset();
        const double Start = FPlatformTime::Seconds();
        Render(Synth, Pcm, 30.f);
        const double Share = (FPlatformTime::Seconds() - Start) / 30.0;
        const float Level = Rms(Pcm, 3.f, 30.f);
        const float Top = Peak(Pcm);
        AddInfo(FString::Printf(TEXT("%s: rms %.4f, peak %.3f, %.2f%% of a core"), Scene.Name, Level, Top, Share * 100.0));
        TestTrue(FString::Printf(TEXT("%s sits at a sensible level"), Scene.Name), Level > Scene.Quietest && Level < Scene.Loudest);
        TestTrue(FString::Printf(TEXT("%s never comes near clipping"), Scene.Name), Top < 0.5f);
        TestTrue(FString::Printf(TEXT("%s has no offset"), Scene.Name), FMath::Abs(Mean(Pcm)) < 0.002f);
        TestTrue(FString::Printf(TEXT("%s comes up from nothing"), Scene.Name), Rms(Pcm, 0.f, 0.02f) < 0.5f * Level);
        // Wide of the real figure: a shared build machine is slow, and the laptop budget is measured there.
        TestTrue(FString::Printf(TEXT("%s is cheap"), Scene.Name), Share < 0.05);
    }

    // The yard turning from P01 to C4_04 behind a card: over inside the 0.6 s that reports ready.
    {
        FTNWKSoundscapeSynth Synth;
        Synth.Send(Hear(Before()));
        Pcm.Reset();
        Render(Synth, Pcm, 20.f);
        TestTrue(TEXT("Birds were heard"), Synth.GetCallCount(ELayer::Songbirds) >= 3);
        FTNWKSoundscapeContext Card = After();
        Card.bCovered = true;
        Synth.Send(Hear(Card));
        Render(Synth, Pcm, 0.6f);
        TestTrue(TEXT("Birdsong has gone before the card lifts"), Synth.GetLevel(ELayer::Songbirds) < 0.01f);
        TestTrue(TEXT("The rain has arrived before the card lifts"), FMath::IsNearlyEqual(Synth.GetLevel(ELayer::Rain), 0.65f, 0.01f));
        const int32 Birds = Synth.GetCallCount(ELayer::Songbirds);
        Synth.Send(Hear(After()));
        Render(Synth, Pcm, 30.f);
        TestEqual(TEXT("No bird calls in the rain"), Synth.GetCallCount(ELayer::Songbirds), Birds);
        TestTrue(TEXT("Rain holds a steady level"), FMath::Abs(ToDb(Rms(Pcm, 22.f, 27.f)) - ToDb(Rms(Pcm, 40.f, 45.f))) < 3.f);
    }

    // Weather turning in the open comes on over seconds, not at once.
    {
        FTNWKSoundscapeSynth Synth;
        Synth.Send(Hear(Before()));
        Pcm.Reset();
        Render(Synth, Pcm, 5.f);
        Synth.Send(Hear(After()));
        Render(Synth, Pcm, 0.5f);
        TestTrue(TEXT("Rain comes on slowly in view"), Synth.GetLevel(ELayer::Rain) < 0.2f);
        Render(Synth, Pcm, 12.f);
        TestTrue(TEXT("And arrives"), Synth.GetLevel(ELayer::Rain) > 0.6f);
    }

    // Animals at night: some, not many; and none begins over somebody speaking.
    {
        FTNWKSoundscapeSynth Synth;
        FTNWKSoundscapeCommand Night = Hear(Outdoors(ETNWKSoundPlace::Valley, ETNWKSoundSeason::Summer, 23.5f, TEXT("Clear")));
        Night.bSpeech = true;
        Synth.Send(Night);
        Pcm.Reset();
        Render(Synth, Pcm, 120.f);
        TestTrue(TEXT("Nothing far off calls over a voice"), Synth.GetCallCount(ELayer::Owl) + Synth.GetCallCount(ELayer::Coyote) == 0);
        const float Under = Rms(Pcm, 60.f, 90.f);
        Night.bSpeech = false;
        Synth.Send(Night);
        Pcm.Reset();
        Render(Synth, Pcm, 600.f);
        const int32 Owls = Synth.GetCallCount(ELayer::Owl);
        const int32 Coyotes = Synth.GetCallCount(ELayer::Coyote);
        AddInfo(FString::Printf(TEXT("Ten minutes of night: %d owls, %d coyotes"), Owls, Coyotes));
        TestTrue(TEXT("Owls now and then"), Owls >= 8 && Owls <= 34);
        TestTrue(TEXT("Coyotes rarely"), Coyotes >= 2 && Coyotes <= 9);
        TestTrue(TEXT("The night sits back under a voice"), Rms(Pcm, 60.f, 90.f) > Under);
    }

    // Volume to nothing, and back.
    {
        FTNWKSoundscapeSynth Synth;
        FTNWKSoundscapeCommand Quiet = Hear(After());
        Synth.Send(Quiet);
        Pcm.Reset();
        Render(Synth, Pcm, 3.f);
        Quiet.Volume = 0.f;
        Synth.Send(Quiet);
        Render(Synth, Pcm, 6.f);
        TestEqual(TEXT("Silent when turned off"), Rms(Pcm, 8.f, 9.f), 0.f);
        Quiet.Volume = 1.f;
        Synth.Send(Quiet);
        Render(Synth, Pcm, 3.f);
        TestTrue(TEXT("And back when turned up"), Rms(Pcm, 11.f, 12.f) > 0.005f);
    }
    return true;
}

#undef TNWK_SOUNDSCAPE_TEST_FLAGS

#endif // WITH_DEV_AUTOMATION_TESTS
