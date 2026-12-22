#pragma once

#include "CoreMinimal.h"
#include "Weather/TNWKClimate.h"
#include "Weather/TNWKWeatherTypes.h"

/** What the climate depends on, read when the weather next picks a state. */
struct TNWKWORLD_API FTNWKWeatherContext
{
    ETNWKWorldSeason Season = ETNWKWorldSeason::Spring;
    ETNWKWeatherRegion Region = ETNWKWeatherRegion::ValleyFloor;
    FTNWKWeatherMask Allowed = TNWKClimate::AllStates;
    /** Game minutes since midnight at the start of the step. */
    double ClockMinutes = 720.0;
    /** False while a lock holds the clock still: then only the weather moves. */
    bool bClockRuns = true;
};

/**
 * The weather as a deterministic simulation over game minutes (US-WLD-06). A spell of one state, then a change of 20 to
 * 40 minutes (30 or more into a storm) in which clouds lead, then wind, then precipitation, then the next spell. Every
 * length, direction and choice comes from the spell's seed, so a copy run ahead is a true forecast and a save needs
 * only FTNWKWeatherSave. No world access and no allocation.
 */
class TNWKWORLD_API FTNWKWeatherSimulation
{
public:
    FTNWKWeatherSimulation();

    /** Starts a fresh forecast in a state the context allows. */
    void Start(int32 InSeed, const FTNWKWeatherContext& Context);

    /** Moves the weather, the wetness and the snow forward. Large steps are split. */
    void Advance(double GameMinutes, const FTNWKWeatherContext& Context);

    /** Cuts to a settled state: a mission lock, or a mission's own choice behind a cover. */
    void SetNow(ETNWKWeather Weather);

    /** Keeps the current weather until InMinutes from now, then turns it into Weather over ChangeMinutes. Not saved. */
    void Approach(ETNWKWeather Weather, double InMinutes, double ChangeMinutes);

    /** While held, a spell never ends by itself; an Approach still happens. Letting go starts the spell again. Not saved. */
    void SetHeld(bool bInHeld);
    bool IsHeld() const { return bHeld; }

    /** The blended weather. */
    FTNWKWeatherNow GetNow(const FTNWKWeatherContext& Context) const;

    ETNWKWeather GetState() const { return State; }
    ETNWKWeather GetTarget() const { return Target; }
    double GetSpellLength() const { return SpellLength; }
    double GetChangeLength() const { return ChangeLength; }
    bool IsChanging() const { return bChanging; }

    float GetWetness() const { return Wetness; }
    float GetSnowAmount() const { return SnowAmount; }
    void SetSurface(float InWetness, float InSnowAmount);

    FTNWKWeatherSave Save() const;
    void Restore(const FTNWKWeatherSave& Saved);

    static constexpr double MinChangeMinutes = 20.0;
    static constexpr double MaxChangeMinutes = 40.0;
    static constexpr double MinStormBuildMinutes = 30.0;

private:
    /** One spell's random numbers, always drawn in the same order. */
    struct FDraws
    {
        float Spell = 0.0f;
        float Choice = 0.0f;
        float Change = 0.0f;
        float Wind = 0.0f;
    };

    static FDraws Draw(int32 FromSeed);
    static int32 NextSeed(int32 FromSeed);
    static double LengthOfSpell(ETNWKWeather Weather, const FDraws& Draws);
    static double LengthOfChange(ETNWKWeather Into, const FDraws& Draws);
    static ETNWKWeather Choose(ETNWKWeather From, const FDraws& Draws, const FTNWKWeatherContext& Context, bool bMayStay);

    void BeginSpell(ETNWKWeather Weather, int32 WithSeed);
    void BeginChange(ETNWKWeather Into, double Minutes);
    void Step(double Minutes, const FTNWKWeatherContext& Context);
    void StepSurface(double Minutes, const FTNWKWeatherContext& Context);

    ETNWKWeather State = ETNWKWeather::Clear;
    ETNWKWeather Target = ETNWKWeather::Clear;
    bool bChanging = false;
    bool bHeld = false;
    /** An Approach that hasn't begun. */
    bool bPlanned = false;
    ETNWKWeather Planned = ETNWKWeather::Clear;
    double PlannedIn = 0.0;
    double PlannedChange = 0.0;

    int32 Seed = 0;
    double SpellLength = 0.0;
    double ChangeLength = 0.0;
    /** Minutes into the spell or the change. */
    double Elapsed = 0.0;

    float Wetness = 0.0f;
    float SnowAmount = 0.0f;
};
