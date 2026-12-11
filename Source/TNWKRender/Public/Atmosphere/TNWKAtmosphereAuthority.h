#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectKey.h"
#include "UObject/WeakObjectPtrTemplates.h"

/**
 * Runtime half of `REN.SoleAuthority` (US-REN-01 criteria 1 and 6). The content lint is the other half
 * and lives with tools-pipeline's lint framework.
 *
 * Reporting: a violation fires an ensure in Development builds, a logged error in Test builds and only
 * counts in Shipping. Tests that provoke violations on purpose wrap them in FScopedQuietViolations.
 */
namespace TNWKAtmosphereAuthority
{
	/** Reports a write by anything other than the director. Domain is the world (or a test object). */
	TNWKRENDER_API void ReportViolation(const UObject* Domain, const TCHAR* Rule, const FString& Detail);

	/** Violations reported since start-up (all domains). */
	TNWKRENDER_API int32 GetViolationCount();

	/** While alive, violations are counted and logged at Display instead of ensuring. Test use only. */
	struct TNWKRENDER_API FScopedQuietViolations
	{
		FScopedQuietViolations();
		~FScopedQuietViolations();
		FScopedQuietViolations(const FScopedQuietViolations&) = delete;
		FScopedQuietViolations& operator=(const FScopedQuietViolations&) = delete;
	};
}

/**
 * One writer per world for sun, moon, sky, clouds, fog, sky light, exposure, grade and `MPC_World`.
 * The Atmosphere Director claims it at world begin play; any second claim is rejected and reported.
 * Game thread only.
 */
class TNWKRENDER_API FTNWKAtmosphereWriterRegistry
{
public:
	/** Returns true if Writer now holds (or already held) the domain. A different live writer is rejected. */
	static bool ClaimSoleWriter(const UObject* Domain, const UObject* Writer);
	static void ReleaseWriter(const UObject* Domain, const UObject* Writer);
	static bool IsSoleWriter(const UObject* Domain, const UObject* Writer);
	static const UObject* GetWriter(const UObject* Domain);

private:
	static TMap<TObjectKey<UObject>, TWeakObjectPtr<const UObject>>& Writers();
};

/**
 * §4's override registry: an override runs only in the missions on its list. Today it holds one entry,
 * `LO_Memory1891`, allowed in P02 and C2_01 (the reused insert). US-REN-04 moves the table into
 * `DA_LookOverrideRegistry`; a new entry needs art-direction sign-off and an approved mission list.
 */
class TNWKRENDER_API FTNWKLookOverrideRegistry
{
public:
	static const FName& Memory1891();
	static bool IsRegistered(FName OverrideName);
	static bool IsApproved(FName OverrideName, FName MissionId);
	static TConstArrayView<FName> GetApprovedMissions(FName OverrideName);
};

/**
 * The ten `MPC_World` parameters and the write path. A sink abstracts the collection instance so the
 * guard logic is testable without an asset.
 */
enum class ETNWKWorldParameter : uint8
{
	Wetness,
	SnowAmount,
	SnowLine,
	WindDir,
	WindStrength,
	Temperature,
	FoliageSeason,
	AspenGold,
	DustAmount,
	FireGlow,
	Count
};

inline constexpr int32 TNWKWorldParameterCount = static_cast<int32>(ETNWKWorldParameter::Count);
/** `MPC_World` reserves 20 slots (US-REN-01 capacity headroom). */
inline constexpr int32 TNWKWorldParameterReservedSlots = 20;
static_assert(TNWKWorldParameterCount <= TNWKWorldParameterReservedSlots, "MPC_World reserves 20 slots.");

namespace TNWKWorldParameters
{
	TNWKRENDER_API const FName& GetName(ETNWKWorldParameter Parameter);
	/** WindDir is a vector parameter (X, Y unit direction the wind blows toward; Z, W zero); the rest are scalars. */
	TNWKRENDER_API bool IsVector(ETNWKWorldParameter Parameter);
}

class TNWKRENDER_API ITNWKWorldParameterSink
{
public:
	virtual ~ITNWKWorldParameterSink() = default;
	virtual bool HasParameter(ETNWKWorldParameter Parameter) const = 0;
	/** Scalars travel in R. */
	virtual bool Read(ETNWKWorldParameter Parameter, FLinearColor& OutValue) const = 0;
	virtual void Write(ETNWKWorldParameter Parameter, const FLinearColor& Value) = 0;
};

/**
 * Writes the parameter block once per frame. Before writing it reads the sink back; a value that differs
 * from what the director last wrote means another writer touched `MPC_World` and is reported as
 * `REN.SoleAuthority`. It writes only values that changed, then re-asserts its own value.
 */
class TNWKRENDER_API FTNWKWorldParameterWriter
{
public:
	/** Returns the number of foreign writes found this call. */
	int32 Write(ITNWKWorldParameterSink& Sink, const FLinearColor (&Values)[TNWKWorldParameterCount], const UObject* Domain);
	void Reset();

	int32 GetForeignWriteCount() const { return ForeignWrites; }
	int32 GetWritesIssued() const { return WritesIssued; }

private:
	FLinearColor LastWritten[TNWKWorldParameterCount];
	bool bWritten[TNWKWorldParameterCount] = {};
	int32 ForeignWrites = 0;
	int32 WritesIssued = 0;
};
