#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "Atmosphere/TNWKAtmosphereAuthority.h"
#include "Atmosphere/TNWKAtmosphereClock.h"
#include "Atmosphere/TNWKAtmosphereState.h"
#include "Atmosphere/TNWKAtmosphereTypes.h"
#include "Grading/TNWKGrade.h"
#include "TNWKAtmosphereDirector.generated.h"

class ATNWKAtmosphereRig;
class ATNWKLocationVolume;
class FOutputDevice;
class ITNWKStoryDateSource;
class ITNWKWeatherSource;
class UCurveFloat;
class UMaterialInstanceDynamic;
class UMaterialParameterCollection;
class UMaterialParameterCollectionInstance;
class UTNWKAtmosphereStack;
class UTNWKExposureProfile;
class UTNWKLookOverrideRegistryAsset;
class UTNWKMissionAtmosphereLock;
class UTNWKSeasonProfile;
struct FTNWKColourScriptTile;
struct FTNWKLookOverrideEntry;

/**
 * The Atmosphere Director (US-REN-01, WORLD_STREAMING_ARCHITECTURE.md §4): the only writer of sun, moon,
 * sky, clouds, fog, sky light, exposure, grade inputs and `MPC_World`, on every preset.
 *
 * Each frame on the game thread it advances the clock, reads the story date, season, weather, location,
 * mission lock and look override, evaluates the six-slot precedence stack into FTNWKAtmosphereState, then
 * pushes only the changed values to its rig's components and `MPC_World`. Nothing here reads the preset
 * except component routing (volumetric clouds on or off), so the state hash is identical on every preset.
 * Saves hold the clock, weather and surface accumulation, never this state (D-WS-06).
 */
UCLASS()
class TNWKRENDER_API UTNWKAtmosphereDirector final : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	UTNWKAtmosphereDirector();

	static UTNWKAtmosphereDirector* Get(const UObject* WorldContextObject);

	// USubsystem / UWorldSubsystem / FTickableGameObject
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	// ---- Input half of the MPC_World contract -------------------------------------------------

	/** Registers the story date source (an `IStoryState` adapter). Owner, if given, is watched for destruction. */
	void SetStoryDateSource(ITNWKStoryDateSource* Source, const UObject* Owner = nullptr);

	/** Registers the Weather Controller (US-WLD-06). Owner, if given, is watched for destruction. */
	void SetWeatherSource(ITNWKWeatherSource* Source, const UObject* Owner = nullptr);

	/** Pushes free-roam weather when no weather source is registered. */
	UFUNCTION(BlueprintCallable, Category = "TNWK|Atmosphere")
	void SetWeatherState(const FTNWKWeatherInput& Weather);

	/** US-WLD-05 sets the profile under cover; applied as a cut. Null returns to the story-date fallback. */
	UFUNCTION(BlueprintCallable, Category = "TNWK|Atmosphere")
	void SetSeasonProfile(const UTNWKSeasonProfile* Profile);

	UFUNCTION(BlueprintCallable, Category = "TNWK|Atmosphere")
	void SetSurfaceAccumulation(float Wetness, float SnowAmount);

	/** The Fire System's glow (US-GPL-04), 0 and up. */
	UFUNCTION(BlueprintCallable, Category = "TNWK|Atmosphere")
	void SetFireGlow(float InFireGlow);

	/** The player's own brightness, in stops around the graded look. A display setting: it is not part of the state. */
	UFUNCTION(BlueprintCallable, Category = "TNWK|Atmosphere")
	void SetPlayerBrightness(float Stops);

	/** Called by gameplay at mission start behind the start fade. Replaces any active lock. */
	UFUNCTION(BlueprintCallable, Category = "TNWK|Atmosphere")
	bool ApplyMissionLock(const UTNWKMissionAtmosphereLock* Lock);

	/** Applies a lock from its spec (data-free path for tests, debug and reference rows). */
	bool ApplyMissionLockSpec(const FTNWKMissionLockSpec& Spec);

	/** Finds `MAL_<MissionId>` under the settings folder; falls back to §4's reference row if allowed. */
	UFUNCTION(BlueprintCallable, Category = "TNWK|Atmosphere")
	bool ApplyMissionLockById(FName MissionId);

	/** Releases the active lock if it belongs to MissionId (NAME_None releases any). */
	UFUNCTION(BlueprintCallable, Category = "TNWK|Atmosphere")
	void ReleaseMissionLock(FName MissionId);

	/** Refused, logged with mission and caller, unless the registry approves it for the current mission. */
	UFUNCTION(BlueprintCallable, Category = "TNWK|Atmosphere")
	bool RequestLookOverride(const FTNWKLookOverrideRequest& Request, UObject* Caller);

	/** Requests a built-in or registry-asset override by name: RequestLookOverrideByName(TEXT("LO_Memory1891"), this). */
	UFUNCTION(BlueprintCallable, Category = "TNWK|Atmosphere")
	bool RequestLookOverrideByName(FName OverrideName, UObject* Caller);

	UFUNCTION(BlueprintCallable, Category = "TNWK|Atmosphere")
	void ReleaseLookOverride(FName OverrideName);

	/**
	 * The next frame is a new place or time seen fresh: grade, indoor light and lamps arrive settled instead of
	 * blending. A clock jump is noticed without this; a move under cover at the same hour is not.
	 */
	UFUNCTION(BlueprintCallable, Category = "TNWK|Atmosphere")
	void MarkCut() { bCutPending = true; }

	/** Rises at every cut, so others that blend with the light (lamps) can cut with it. */
	int32 GetCutCount() const { return CutCount; }

	const FTNWKGradeValues& GetGrade() const { return GradeBlender.Get(); }

	// ---- Clock ---------------------------------------------------------------------------------

	/** Jump under cover (or debug). Inside a lock the time is clamped into the lock's range. */
	UFUNCTION(BlueprintCallable, Category = "TNWK|Atmosphere")
	void SetClockMinutes(float Minutes);

	UFUNCTION(BlueprintPure, Category = "TNWK|Atmosphere")
	float GetClockMinutes() const { return static_cast<float>(Clock.GetMinutes()); }

	const FTNWKAtmosphereClock& GetClock() const { return Clock; }
	FTNWKAtmosphereClockSaveState GetClockSaveState() const { return Clock.GetSaveState(); }
	void RestoreClockSaveState(const FTNWKAtmosphereClockSaveState& SaveState) { Clock.RestoreSaveState(SaveState); }

	// ---- Reads (ai-behaviour and audio-dialogue read the clock, weather and location) ------------

	const FTNWKAtmosphereState& GetState() const { return State; }
	const FTNWKAtmosphereProvenance& GetProvenance() const { return Provenance; }
	uint32 GetStateHash() const { return State.ComputeHash(); }

	/** The weather actually lit this frame (lock and override applied). The Weather Controller should follow it. */
	UFUNCTION(BlueprintPure, Category = "TNWK|Atmosphere")
	ETNWKAtmosphereWeather GetEffectiveWeather() const { return static_cast<ETNWKAtmosphereWeather>(State.WeatherState); }

	UFUNCTION(BlueprintPure, Category = "TNWK|Atmosphere")
	ETNWKAtmosphereLocation GetLocationType() const { return Location; }

	UFUNCTION(BlueprintPure, Category = "TNWK|Atmosphere")
	ETNWKSeasonProfileId GetDominantSeason() const { return static_cast<ETNWKSeasonProfileId>(State.SeasonIndex); }

	FName GetCurrentMissionId() const;
	bool HasMissionLock() const { return bHasLock; }
	const FTNWKMissionLockSpec* GetMissionLock() const { return bHasLock ? &ActiveLock : nullptr; }
	bool HasLookOverride() const { return bHasOverride; }

	/** Foreign writes found on the rig's components and `MPC_World` since begin play (criterion 1 wants 0). */
	int32 GetForeignWriteCount() const { return ComponentForeignWrites + ParameterWriter.GetForeignWriteCount(); }

	bool HasWorldParameterCollection() const { return CollectionInstance != nullptr; }
	ATNWKAtmosphereRig* GetRig() const { return Rig; }

	// ---- Location volumes -----------------------------------------------------------------------

	void RegisterLocationVolume(ATNWKLocationVolume* Volume);
	void UnregisterLocationVolume(ATNWKLocationVolume* Volume);

	// ---- Debug (tnwk.atmo.*) --------------------------------------------------------------------

	void SetDebugSeason(TOptional<ETNWKSeasonProfileId> Season);
	void SetDebugWeather(TOptional<ETNWKAtmosphereWeather> Weather);
	void SetDebugDate(TOptional<FTNWKAtmosphereDate> Date);
	void SetDebugMissionId(FName MissionId);
	void DumpStack(FOutputDevice& Ar) const;

	/** Runs one frame (clock, evaluation, push). Tick calls this; tests may call it directly. */
	void StepFrame(float DeltaSeconds);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void LoadSeasonProfiles();
	void BindWorldParameterCollection(UWorld& InWorld);
	void BindRig(UWorld& InWorld);
	void ReportForeignSceneComponents(UWorld& InWorld);
	void RouteForPreset();

	void RefreshSources();
	void ResolveStoryDate();
	void ResolveLocation();
	void UpdateOverrideBlend(float DeltaSeconds);
	void BuildInputsAndEvaluate();
	void CheckComponentGuard();
	void PushToComponents();
	void PushBlended(float DeltaSeconds);
	void PushCloudSheet(float DeltaSeconds);
	const FTNWKLookOverrideEntry* FindOverrideEntry(FName OverrideName) const;
	void PushToWorldParameters();

	UPROPERTY(Transient)
	TObjectPtr<UTNWKAtmosphereStack> Stack;

	UPROPERTY(Transient)
	TObjectPtr<ATNWKAtmosphereRig> Rig;

	/** Held here because the instance refers to it weakly: without this the first garbage collection takes it and the next write crashes. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollection> WorldCollection;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollectionInstance> CollectionInstance;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTNWKSeasonProfile>> LoadedProfiles;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ATNWKLocationVolume>> LocationVolumes;

	UPROPERTY(Transient)
	TObjectPtr<UTNWKSeasonProfile> ExplicitProfile;

	UPROPERTY(Transient)
	TObjectPtr<UTNWKExposureProfile> ExposureProfile;

	UPROPERTY(Transient)
	TObjectPtr<UTNWKLookOverrideRegistryAsset> OverrideAsset;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CloudSheetMaterial;

	/** Keeps the active lock's clock curve loaded (the clock holds it weakly). */
	UPROPERTY(Transient)
	TObjectPtr<UCurveFloat> ActiveClockCurve;

	int32 ForeignSceneComponents = 0;
	FQuat PushedSunQuat = FQuat::Identity;
	FQuat PushedMoonQuat = FQuat::Identity;

	FTNWKAtmosphereClock Clock;
	FTNWKAtmosphereState State;
	FTNWKAtmosphereState Pushed;
	float PlayerBrightness = 0.f;
	FTNWKAtmosphereProvenance Provenance;
	bool bPushedValid = false;

	FTNWKGradeBlender GradeBlender;
	FTNWKGradeValues OverrideGrade;
	FName TileMissionId;
	const FTNWKColourScriptTile* Tile = nullptr;
	float SkyShare = 1.f;
	float PushedSkyIntensity = 0.f;
	FVector2D CloudOffset = FVector2D::ZeroVector;
	double PreviousMinutes = 0.0;
	int32 CutCount = 0;
	bool bCutPending = true;
	bool bCutThisFrame = true;

	// Season values for every profile id (asset values or code defaults); stable addresses.
	FTNWKSeasonValues SeasonValues[TNWKSeasonProfileCount];
	float SeasonWeights[TNWKSeasonProfileCount] = {};
	FTNWKAtmosphereDate StoryDate;
	FTNWKAtmosphereDate WeightsDate;
	bool bWeightsValid = false;

	ITNWKStoryDateSource* StoryDateSource = nullptr;
	TWeakObjectPtr<const UObject> StoryDateSourceOwner;
	bool bStoryDateSourceOwned = false;
	ITNWKWeatherSource* WeatherSource = nullptr;
	TWeakObjectPtr<const UObject> WeatherSourceOwner;
	bool bWeatherSourceOwned = false;

	FTNWKWeatherInput PushedWeather;
	FTNWKSurfaceAccumulation Surface;
	float FireGlow = 0.f;
	ETNWKAtmosphereLocation Location = ETNWKAtmosphereLocation::Valley;
	float LatitudeDeg = 40.f;

	FTNWKMissionLockSpec ActiveLock;
	bool bHasLock = false;

	FTNWKLookOverrideRequest ActiveOverride;
	bool bHasOverride = false;
	bool bOverrideReleasing = false;
	float OverrideWeight = 0.f;
	FName OverrideMissionId;

	TOptional<ETNWKSeasonProfileId> DebugSeason;
	TOptional<ETNWKAtmosphereWeather> DebugWeather;
	TOptional<FTNWKAtmosphereDate> DebugDate;
	FName DebugMissionId;

	FTNWKWorldParameterWriter ParameterWriter;
	bool bCollectionHasParameter[TNWKWorldParameterCount] = {};
	int32 ComponentForeignWrites = 0;
	bool bVolumetricCloudsRouted = false;
	bool bCloudMaterialBound = false;
	bool bIsSoleWriter = false;
	FDelegateHandle PresetChangedHandle;
};
