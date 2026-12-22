#include "Weather/TNWKWeatherSimulation.h"

#include "Math/RandomStream.h"

namespace TNWKWeatherSim
{
    /** Longest single step: short enough that wetness and transitions don't depend on the caller's frame rate. */
    constexpr double MaxStepMinutes = 5.0;
    constexpr float Falling = 0.02f;

    /** 0 to 1 as Alpha crosses [From, To], eased. */
    float Phase(double Alpha, double From, double To)
    {
        return static_cast<float>(FMath::SmoothStep(From, To, Alpha));
    }
}

FTNWKWeatherSimulation::FTNWKWeatherSimulation()
{
    BeginSpell(ETNWKWeather::Clear, 19030418);
}

FTNWKWeatherSimulation::FDraws FTNWKWeatherSimulation::Draw(int32 FromSeed)
{
    const FRandomStream Stream(FromSeed);
    // A stream's first number barely changes between neighbouring seeds.
    Stream.GetFraction();
    FDraws Draws;
    Draws.Spell = Stream.GetFraction();
    Draws.Choice = Stream.GetFraction();
    Draws.Change = Stream.GetFraction();
    Draws.Wind = Stream.GetFraction();
    return Draws;
}

int32 FTNWKWeatherSimulation::NextSeed(int32 FromSeed)
{
    // A 32-bit mix (murmur3's finaliser) over a counter: no short cycles, and the same on every machine.
    uint32 Hash = static_cast<uint32>(FromSeed) + 0x9E3779B9u;
    Hash ^= Hash >> 16;
    Hash *= 0x85EBCA6Bu;
    Hash ^= Hash >> 13;
    Hash *= 0xC2B2AE35u;
    Hash ^= Hash >> 16;
    return static_cast<int32>(Hash);
}

double FTNWKWeatherSimulation::LengthOfSpell(ETNWKWeather Weather, const FDraws& Draws)
{
    // Spell lengths don't differ by season or region, so a spell never changes length as the player crosses a ridge.
    const FTNWKClimateTable& Table = TNWKClimate::GetTable(ETNWKWorldSeason::Spring, ETNWKWeatherRegion::ValleyFloor);
    const int32 Index = static_cast<int32>(Weather);
    return FMath::Lerp(static_cast<double>(Table.MinMinutes[Index]), static_cast<double>(Table.MaxMinutes[Index]), static_cast<double>(Draws.Spell));
}

double FTNWKWeatherSimulation::LengthOfChange(ETNWKWeather Into, const FDraws& Draws)
{
    const double Shortest = Into == ETNWKWeather::Thunderstorm ? MinStormBuildMinutes : MinChangeMinutes;
    return FMath::Lerp(Shortest, MaxChangeMinutes, static_cast<double>(Draws.Change));
}

ETNWKWeather FTNWKWeatherSimulation::Choose(ETNWKWeather From, const FDraws& Draws, const FTNWKWeatherContext& Context, bool bMayStay)
{
    const FTNWKClimateTable& Table = TNWKClimate::GetTable(Context.Season, Context.Region);
    float Total = 0.0f;
    float Weights[TNWKWeatherCount] = {};
    for (int32 Index = 0; Index < TNWKWeatherCount; ++Index)
    {
        const ETNWKWeather Candidate = static_cast<ETNWKWeather>(Index);
        if ((Context.Allowed & TNWKClimate::Bit(Candidate)) != 0 && (bMayStay || Candidate != From))
        {
            Weights[Index] = Table.Weights[Index];
            Total += Weights[Index];
        }
    }
    float Remaining = Draws.Choice * Total;
    for (int32 Index = 0; Index < TNWKWeatherCount; ++Index)
    {
        if (Weights[Index] > 0.0f)
        {
            Remaining -= Weights[Index];
            if (Remaining < 0.0f)
            {
                return static_cast<ETNWKWeather>(Index);
            }
        }
    }
    for (int32 Index = TNWKWeatherCount - 1; Index >= 0; --Index)
    {
        if (Weights[Index] > 0.0f)
        {
            return static_cast<ETNWKWeather>(Index); // Rounding ate the last of Remaining.
        }
    }
    return From;
}

void FTNWKWeatherSimulation::BeginSpell(ETNWKWeather Weather, int32 WithSeed)
{
    Seed = WithSeed;
    State = Weather;
    Target = Weather;
    bChanging = false;
    Elapsed = 0.0;
    SpellLength = LengthOfSpell(Weather, Draw(WithSeed));
    ChangeLength = 0.0;
}

void FTNWKWeatherSimulation::BeginChange(ETNWKWeather Into, double Minutes)
{
    Target = Into;
    bChanging = true;
    Elapsed = 0.0;
    ChangeLength = FMath::Max(Minutes, 0.01);
}

void FTNWKWeatherSimulation::Start(int32 InSeed, const FTNWKWeatherContext& Context)
{
    bPlanned = false;
    const int32 First = NextSeed(InSeed);
    // Clear is only the fallback, for a context that allows nothing its season can bring.
    BeginSpell(Choose(ETNWKWeather::Clear, Draw(InSeed), Context, true), First);
}

void FTNWKWeatherSimulation::SetNow(ETNWKWeather Weather)
{
    bPlanned = false;
    BeginSpell(Weather, NextSeed(Seed));
}

void FTNWKWeatherSimulation::Approach(ETNWKWeather Weather, double InMinutes, double ChangeMinutes)
{
    const double Shortest = Weather == ETNWKWeather::Thunderstorm ? MinStormBuildMinutes : 1.0;
    bPlanned = true;
    Planned = Weather;
    PlannedChange = FMath::Max(ChangeMinutes, Shortest);
    PlannedIn = FMath::Max(InMinutes, 0.0);
}

void FTNWKWeatherSimulation::SetHeld(bool bInHeld)
{
    if (bHeld && !bInHeld && !bChanging)
    {
        Elapsed = 0.0; // The same spell from its start, so the wind doesn't jump.
    }
    bHeld = bInHeld;
}

void FTNWKWeatherSimulation::Advance(double GameMinutes, const FTNWKWeatherContext& Context)
{
    FTNWKWeatherContext Now = Context;
    double Left = FMath::Max(GameMinutes, 0.0);
    while (Left > 0.0)
    {
        const double Minutes = FMath::Min(Left, TNWKWeatherSim::MaxStepMinutes);
        Step(Minutes, Now);
        StepSurface(Minutes, Now);
        Left -= Minutes;
        if (Now.bClockRuns)
        {
            Now.ClockMinutes = FMath::Fmod(Now.ClockMinutes + Minutes, 1440.0);
        }
    }
}

void FTNWKWeatherSimulation::Step(double Minutes, const FTNWKWeatherContext& Context)
{
    Elapsed += Minutes;
    PlannedIn -= Minutes;
    // At most a few turns: a step is shorter than any spell or change the climate makes.
    for (int32 Guard = 0; Guard < 4; ++Guard)
    {
        if (bChanging)
        {
            if (Elapsed < ChangeLength)
            {
                return;
            }
            const double Over = Elapsed - ChangeLength;
            BeginSpell(Target, NextSeed(Seed));
            Elapsed = Over;
            continue;
        }
        if (bPlanned)
        {
            if (PlannedIn > 0.0)
            {
                return;
            }
            bPlanned = false;
            if (Planned == State)
            {
                return;
            }
            const double Late = FMath::Min(-PlannedIn, Elapsed);
            BeginChange(Planned, PlannedChange);
            Elapsed = Late;
            continue;
        }
        if (bHeld || Elapsed < SpellLength)
        {
            return;
        }
        const double Over = Elapsed - SpellLength;
        const FDraws Draws = Draw(Seed);
        // If nothing else is allowed this turns into itself: the same weather, with the next spell's wind.
        const ETNWKWeather Into = Choose(State, Draws, Context, false);
        BeginChange(Into, LengthOfChange(Into, Draws));
        Elapsed = Over;
    }
}

FTNWKWeatherNow FTNWKWeatherSimulation::GetNow(const FTNWKWeatherContext& Context) const
{
    using namespace TNWKWeatherSim;
    const FTNWKWeatherValues& From = TNWKClimate::GetValues(State);
    const FTNWKWeatherValues& To = TNWKClimate::GetValues(Target);
    const double Alpha = bChanging ? FMath::Clamp(Elapsed / ChangeLength, 0.0, 1.0) : 0.0;
    const float Clouds = Phase(Alpha, 0.0, 0.4);
    const float Wind = Phase(Alpha, 0.3, 0.7);
    const float Falls = Phase(Alpha, 0.6, 1.0);

    FTNWKWeatherNow Now;
    Now.State = State;
    Now.Target = Target;
    Now.Transition = static_cast<float>(Alpha);
    Now.CloudCover = FMath::Lerp(From.CloudCover, To.CloudCover, Clouds);
    Now.FogDensity = FMath::Lerp(From.FogDensity, To.FogDensity, Clouds);
    Now.WindStrength = FMath::Lerp(From.WindStrength, To.WindStrength, Wind);
    Now.DustAmount = FMath::Lerp(From.DustAmount, To.DustAmount, Wind);
    Now.RainRate = FMath::Lerp(From.RainRate, To.RainRate, Falls);
    Now.SnowRate = FMath::Lerp(From.SnowRate, To.SnowRate, Falls);

    // Each spell has its wind; a change swings from this spell's to the next, the short way round.
    const float WindFrom = Draw(Seed).Wind * 360.0f;
    const float WindTo = Draw(NextSeed(Seed)).Wind * 360.0f;
    Now.WindDirectionDeg = FRotator3f::ClampAxis(WindFrom + FMath::FindDeltaAngleDegrees(WindFrom, WindTo) * Wind);

    float Temperature = TNWKClimate::GetTemperature(Context.Season, Context.Region, static_cast<float>(Context.ClockMinutes))
        + FMath::Lerp(From.TemperatureOffset, To.TemperatureOffset, Clouds);
    if (Now.SnowRate > Falling)
    {
        Temperature = FMath::Min(Temperature, FMath::Lerp(-1.0f, -7.0f, Now.SnowRate));
    }
    Now.TemperatureC = Temperature;
    Now.Wetness = Wetness;
    Now.SnowAmount = SnowAmount;
    return Now;
}

void FTNWKWeatherSimulation::StepSurface(double Minutes, const FTNWKWeatherContext& Context)
{
    const FTNWKWeatherNow Now = GetNow(Context);
    const float Span = static_cast<float>(Minutes);

    if (Now.RainRate > TNWKWeatherSim::Falling)
    {
        // Rain at its usual rate soaks dry ground to 0.8 in about a quarter of an hour; drizzle never soaks it.
        const float Most = FMath::Min(1.0f, 0.45f + 0.75f * Now.RainRate);
        if (Wetness < Most)
        {
            Wetness = Most - (Most - Wetness) * FMath::Exp(-0.16f * Now.RainRate * Span);
        }
    }
    else
    {
        // From soaked to 0.1 in two hours of sun at 15 degrees, four with none (US-WLD-06).
        const bool bDay = Context.ClockMinutes > 360.0 && Context.ClockMinutes < 1140.0;
        const float Sun = bDay ? 1.0f - FMath::Clamp((Now.CloudCover - 0.2f) / 0.65f, 0.0f, 1.0f) : 0.0f;
        const float Warmth = FMath::Clamp(0.5f + Now.TemperatureC / 30.0f, 0.4f, 1.1f);
        Wetness *= FMath::Exp(-0.0192f * (0.5f + 0.5f * Sun) * Warmth * Span);
        if (Wetness < 0.002f)
        {
            Wetness = 0.0f;
        }
    }

    if (Now.SnowRate > TNWKWeatherSim::Falling)
    {
        // Heavy snow covers the ground in about four hours, light snow in eleven.
        SnowAmount = FMath::Min(1.0f, SnowAmount + Now.SnowRate * Span / 240.0f);
    }
    else if (SnowAmount > 0.0f && Now.TemperatureC > 0.0f)
    {
        // Eight hours at five degrees. What melts wets the ground.
        const float Melted = FMath::Min(SnowAmount, Now.TemperatureC * Span / 2400.0f);
        SnowAmount -= Melted;
        Wetness = FMath::Min(1.0f, Wetness + Melted * 2.0f);
    }
}

void FTNWKWeatherSimulation::SetSurface(float InWetness, float InSnowAmount)
{
    Wetness = FMath::Clamp(InWetness, 0.0f, 1.0f);
    SnowAmount = FMath::Clamp(InSnowAmount, 0.0f, 1.0f);
}

FTNWKWeatherSave FTNWKWeatherSimulation::Save() const
{
    FTNWKWeatherSave Saved;
    Saved.State = State;
    Saved.Target = Target;
    Saved.Seed = Seed;
    Saved.Wetness = Wetness;
    Saved.SnowAmount = SnowAmount;
    // A spell turning into itself saves as a spell that has just ended.
    Saved.Progress = bChanging ? (Target == State ? 1.0 : FMath::Clamp(Elapsed / ChangeLength, 0.0, 1.0))
        : FMath::Clamp(Elapsed / SpellLength, 0.0, 1.0);
    return Saved;
}

void FTNWKWeatherSimulation::Restore(const FTNWKWeatherSave& Saved)
{
    bPlanned = false;
    bHeld = false;
    BeginSpell(Saved.State, Saved.Seed);
    const double Progress = FMath::Clamp(Saved.Progress, 0.0, 1.0);
    if (Saved.Target != Saved.State)
    {
        BeginChange(Saved.Target, LengthOfChange(Saved.Target, Draw(Saved.Seed)));
        Elapsed = Progress * ChangeLength;
    }
    else
    {
        Elapsed = Progress * SpellLength;
    }
    SetSurface(static_cast<float>(Saved.Wetness), static_cast<float>(Saved.SnowAmount));
}
