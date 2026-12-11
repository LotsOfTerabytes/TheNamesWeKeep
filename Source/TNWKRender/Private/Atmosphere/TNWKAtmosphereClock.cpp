#include "Atmosphere/TNWKAtmosphereClock.h"

#include "Curves/CurveFloat.h"

void FTNWKAtmosphereClock::SetRealMinutesPerGameDay(double RealMinutes)
{
	// Guard against zero and absurd values; a slower clock inside Mercy is a rate change (US-REN-02).
	RealMinutesPerGameDay = FMath::Clamp(RealMinutes, 1.0, 24.0 * 60.0 * 10.0);
}

void FTNWKAtmosphereClock::Advance(double RealSeconds)
{
	if (RealSeconds <= 0.0)
	{
		return;
	}
	const double Before = Minutes;
	const double Step = RealSeconds * GetRate();

	switch (Mode)
	{
	case ETNWKAtmosphereClockMode::Free:
		Minutes = TNWKAtmosphere::WrapMinutes(Minutes + Step);
		TotalAdvancedMinutes += Step;
		return;

	case ETNWKAtmosphereClockMode::Fixed:
		Minutes = LockStart;
		return;

	case ETNWKAtmosphereClockMode::Range:
	{
		double Offset = TNWKAtmosphere::WrapMinutes(Minutes - LockStart);
		if (Offset > LockSpan)
		{
			Offset = 0.0;
		}
		const double NewOffset = FMath::Min(Offset + Step, LockSpan);
		TotalAdvancedMinutes += NewOffset - Offset;
		Minutes = TNWKAtmosphere::WrapMinutes(LockStart + NewOffset);
		return;
	}

	case ETNWKAtmosphereClockMode::Scripted:
	{
		ScriptElapsedRealSeconds += RealSeconds;
		double Offset = ScriptElapsedRealSeconds * GetRate();
		if (const UCurveFloat* Curve = ScriptCurve.Get())
		{
			Offset = Curve->GetFloatValue(static_cast<float>(ScriptElapsedRealSeconds));
		}
		Offset = FMath::Clamp(Offset, 0.0, LockSpan);
		Minutes = TNWKAtmosphere::WrapMinutes(LockStart + Offset);
		TotalAdvancedMinutes += TNWKAtmosphere::WrapMinutes(Minutes - Before);
		return;
	}

	default:
		return;
	}
}

void FTNWKAtmosphereClock::SetMinutes(double NewMinutes)
{
	const double Wrapped = TNWKAtmosphere::WrapMinutes(NewMinutes);
	Minutes = ClampIntoLock(Wrapped);
	if (Mode == ETNWKAtmosphereClockMode::Scripted)
	{
		// Restart the script from the jumped-to point so the curve does not snap back.
		ScriptElapsedRealSeconds = TNWKAtmosphere::WrapMinutes(Minutes - LockStart) / GetRate();
	}
}

void FTNWKAtmosphereClock::ApplyLock(const FTNWKMissionLockSpec& Spec, const UCurveFloat* Curve)
{
	Mode = Spec.ClockMode;
	LockStart = TNWKAtmosphere::WrapMinutes(Spec.ClockStartMinutes);
	LockSpan = Mode == ETNWKAtmosphereClockMode::Fixed
		? 0.0
		: TNWKAtmosphere::WrapMinutes(static_cast<double>(Spec.ClockEndMinutes) - Spec.ClockStartMinutes);
	ScriptElapsedRealSeconds = 0.0;
	ScriptCurve = Curve;

	switch (Mode)
	{
	case ETNWKAtmosphereClockMode::Range:
		Minutes = ClampIntoLock(Minutes);
		break;
	case ETNWKAtmosphereClockMode::Fixed:
	case ETNWKAtmosphereClockMode::Scripted:
		Minutes = LockStart;
		break;
	default:
		break;
	}
}

void FTNWKAtmosphereClock::ReleaseLock()
{
	Mode = ETNWKAtmosphereClockMode::Free;
	LockSpan = 0.0;
	ScriptElapsedRealSeconds = 0.0;
	ScriptCurve.Reset();
}

bool FTNWKAtmosphereClock::IsInsideLock(double Value) const
{
	if (Mode == ETNWKAtmosphereClockMode::Free)
	{
		return true;
	}
	return TNWKAtmosphere::WrapMinutes(Value - LockStart) <= LockSpan + KINDA_SMALL_NUMBER;
}

double FTNWKAtmosphereClock::ClampIntoLock(double Value) const
{
	if (Mode == ETNWKAtmosphereClockMode::Free)
	{
		return Value;
	}
	return IsInsideLock(Value) ? Value : LockStart;
}

FTNWKAtmosphereClockSaveState FTNWKAtmosphereClock::GetSaveState() const
{
	FTNWKAtmosphereClockSaveState State;
	State.Minutes = Minutes;
	State.RealMinutesPerGameDay = RealMinutesPerGameDay;
	return State;
}

void FTNWKAtmosphereClock::RestoreSaveState(const FTNWKAtmosphereClockSaveState& State)
{
	SetRealMinutesPerGameDay(State.RealMinutesPerGameDay);
	Minutes = TNWKAtmosphere::WrapMinutes(State.Minutes);
}
