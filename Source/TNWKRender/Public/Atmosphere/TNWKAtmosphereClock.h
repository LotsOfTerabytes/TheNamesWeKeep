#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "Atmosphere/TNWKAtmosphereTypes.h"

class UCurveFloat;

/** What a save stores for the clock (D-WS-06); US-NAR-03 calls the director's save hooks. */
struct TNWKRENDER_API FTNWKAtmosphereClockSaveState
{
	double Minutes = 720.0;
	double RealMinutesPerGameDay = 48.0;
};

/**
 * The director's time of day (§3): game minutes since midnight at 48 real minutes per game day by
 * default (2 real minutes per game hour). Missions lock it to a range, fix it, or script it
 * (CLAUDE.md item 5). US-REN-02's `UTNWKGameClock` takes this over; the director then reads it.
 * Game thread only; no allocation.
 */
class TNWKRENDER_API FTNWKAtmosphereClock
{
public:
	static constexpr double MinutesPerDay = 1440.0;
	static constexpr double DefaultRealMinutesPerGameDay = 48.0;

	void SetRealMinutesPerGameDay(double RealMinutes);
	double GetRealMinutesPerGameDay() const { return RealMinutesPerGameDay; }

	/** Game minutes per real second (0.5 at the default rate). */
	double GetRate() const { return MinutesPerDay / (RealMinutesPerGameDay * 60.0); }

	/** Advances by real (world) seconds, honouring the active lock. */
	void Advance(double RealSeconds);

	/** Jumps the clock (behind cover, or the debug command). Inside a lock the time is clamped into its range. */
	void SetMinutes(double Minutes);
	double GetMinutes() const { return Minutes; }

	/** Total game minutes advanced since construction, for rate tests and the debug view. */
	double GetTotalAdvancedMinutes() const { return TotalAdvancedMinutes; }

	/** Applies a lock's clock part behind the start fade: Range jumps inside, Fixed and Scripted jump to Start. */
	void ApplyLock(const FTNWKMissionLockSpec& Spec, const UCurveFloat* Curve);
	void ReleaseLock();

	ETNWKAtmosphereClockMode GetMode() const { return Mode; }
	bool IsLocked() const { return Mode != ETNWKAtmosphereClockMode::Free; }

	/** True if Value lies on the lock's arc [Start, Start + Span]; always true when free. */
	bool IsInsideLock(double Value) const;

	FTNWKAtmosphereClockSaveState GetSaveState() const;
	void RestoreSaveState(const FTNWKAtmosphereClockSaveState& State);

private:
	double ClampIntoLock(double Value) const;

	double Minutes = 720.0;
	double RealMinutesPerGameDay = DefaultRealMinutesPerGameDay;
	double TotalAdvancedMinutes = 0.0;

	ETNWKAtmosphereClockMode Mode = ETNWKAtmosphereClockMode::Free;
	double LockStart = 0.0;
	double LockSpan = 0.0;
	double ScriptElapsedRealSeconds = 0.0;
	TWeakObjectPtr<const UCurveFloat> ScriptCurve;
};
