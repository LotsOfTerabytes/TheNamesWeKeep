#include "Atmosphere/TNWKAtmosphereDirector.h"

#include "Atmosphere/TNWKAtmosphereLayers.h"
#include "Atmosphere/TNWKAtmosphereLog.h"
#include "Atmosphere/TNWKAtmosphereRig.h"
#include "Atmosphere/TNWKAtmosphereSettings.h"
#include "Atmosphere/TNWKAtmosphereSources.h"
#include "Atmosphere/TNWKLocationVolume.h"
#include "Atmosphere/TNWKMissionAtmosphereLock.h"
#include "Atmosphere/TNWKSeasonProfile.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Curves/CurveFloat.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/OutputDevice.h"
#include "Misc/PackageName.h"
#include "TNWKLog.h"
#include "TNWKPresetSubsystem.h"

DECLARE_CYCLE_STAT(TEXT("TNWK Atmosphere Director"), STAT_TNWKAtmosphereDirector, STATGROUP_TNWK);

namespace
{
	namespace AF = TNWKAtmosphereFields;

	/** Engine default Mie scattering scale; the season's aerosol haze multiplies it. */
	constexpr float DefaultMieScatteringScale = 0.003996f;

	bool PackageExistsFor(const FSoftObjectPath& Path)
	{
		const FString PackageName = Path.GetLongPackageName();
		return !PackageName.IsEmpty() && FPackageName::DoesPackageExist(PackageName);
	}

	FQuat LightRotationFor(float ElevationDeg, float AzimuthDeg)
	{
		// The light travels from the sun toward the ground: pitch down by elevation, yaw opposite the azimuth.
		// World +X is north and +Y east, so azimuth turns clockwise from north seen from above.
		return FRotator(-ElevationDeg, AzimuthDeg + 180.f, 0.f).Quaternion();
	}

	/** `MPC_World` through a collection instance. */
	class FCollectionSink final : public ITNWKWorldParameterSink
	{
	public:
		FCollectionSink(UMaterialParameterCollectionInstance& InInstance, const bool* InHas)
			: Instance(InInstance), Has(InHas)
		{
		}

		virtual bool HasParameter(ETNWKWorldParameter Parameter) const override
		{
			return Has[static_cast<int32>(Parameter)];
		}

		virtual bool Read(ETNWKWorldParameter Parameter, FLinearColor& OutValue) const override
		{
			const FName Name = TNWKWorldParameters::GetName(Parameter);
			if (TNWKWorldParameters::IsVector(Parameter))
			{
				return Instance.GetVectorParameterValue(Name, OutValue);
			}
			float Scalar = 0.f;
			const bool bFound = Instance.GetScalarParameterValue(Name, Scalar);
			OutValue = FLinearColor(Scalar, 0.f, 0.f, 0.f);
			return bFound;
		}

		virtual void Write(ETNWKWorldParameter Parameter, const FLinearColor& Value) override
		{
			const FName Name = TNWKWorldParameters::GetName(Parameter);
			if (TNWKWorldParameters::IsVector(Parameter))
			{
				Instance.SetVectorParameterValue(Name, Value);
			}
			else
			{
				Instance.SetScalarParameterValue(Name, Value.R);
			}
		}

	private:
		UMaterialParameterCollectionInstance& Instance;
		const bool* Has;
	};
}

UTNWKAtmosphereDirector::UTNWKAtmosphereDirector()
{
	for (int32 Index = 0; Index < TNWKSeasonProfileCount; ++Index)
	{
		SeasonValues[Index] = FTNWKSeasonValues::MakeDefault(static_cast<ETNWKSeasonProfileId>(Index));
	}
}

UTNWKAtmosphereDirector* UTNWKAtmosphereDirector::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UTNWKAtmosphereDirector>() : nullptr;
}

bool UTNWKAtmosphereDirector::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTNWKAtmosphereDirector::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	const UTNWKAtmosphereSettings* Settings = GetDefault<UTNWKAtmosphereSettings>();
	Clock.SetRealMinutesPerGameDay(Settings->RealMinutesPerGameDay);
	Clock.SetMinutes(Settings->InitialClockMinutes);
	LatitudeDeg = Settings->LatitudeDeg;
	Location = Settings->DefaultLocation;
	StoryDate = Settings->FallbackStoryDate;

	Stack = NewObject<UTNWKAtmosphereStack>(this);
	Stack->InitialiseDefaultLayers();

	LoadSeasonProfiles();
}

void UTNWKAtmosphereDirector::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GameInstance = World->GetGameInstance())
		{
			if (UTNWKPresetSubsystem* Presets = GameInstance->GetSubsystem<UTNWKPresetSubsystem>())
			{
				Presets->OnPresetChanged.Remove(PresetChangedHandle);
			}
		}
		FTNWKAtmosphereWriterRegistry::ReleaseWriter(World, this);
	}
	PresetChangedHandle.Reset();
	StoryDateSource = nullptr;
	WeatherSource = nullptr;
	CollectionInstance = nullptr;
	WorldCollection = nullptr;
	Rig = nullptr;
	bIsSoleWriter = false;
	Super::Deinitialize();
}

void UTNWKAtmosphereDirector::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	bIsSoleWriter = FTNWKAtmosphereWriterRegistry::ClaimSoleWriter(&InWorld, this);
	if (!bIsSoleWriter)
	{
		UE_LOG(LogTNWKAtmosphere, Error, TEXT("Atmosphere Director could not claim %s; it will compute state but write nothing."), *InWorld.GetName());
	}

	BindWorldParameterCollection(InWorld);
	BindRig(InWorld);

	if (UGameInstance* GameInstance = InWorld.GetGameInstance())
	{
		if (UTNWKPresetSubsystem* Presets = GameInstance->GetSubsystem<UTNWKPresetSubsystem>())
		{
			PresetChangedHandle = Presets->OnPresetChanged.AddWeakLambda(this,
				[this](ETNWKPreset, ETNWKPreset, ETNWKPresetChangeReason) { RouteForPreset(); });
		}
	}
	RouteForPreset();

	// First frame now, so nothing renders with unset light.
	StepFrame(0.f);
}

void UTNWKAtmosphereDirector::Tick(float DeltaTime)
{
	SCOPE_CYCLE_COUNTER(STAT_TNWKAtmosphereDirector);
	StepFrame(DeltaTime);
}

TStatId UTNWKAtmosphereDirector::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTNWKAtmosphereDirector, STATGROUP_Tickables);
}

// ---------------------------------------------------------------------------------------------
// Binding
// ---------------------------------------------------------------------------------------------

void UTNWKAtmosphereDirector::LoadSeasonProfiles()
{
	const UTNWKAtmosphereSettings* Settings = GetDefault<UTNWKAtmosphereSettings>();
	LoadedProfiles.Reset();
	for (int32 Index = 0; Index < TNWKSeasonProfileCount; ++Index)
	{
		const ETNWKSeasonProfileId Season = static_cast<ETNWKSeasonProfileId>(Index);
		SeasonValues[Index] = FTNWKSeasonValues::MakeDefault(Season);

		const TSoftObjectPtr<UTNWKSeasonProfile>* Soft = Settings->SeasonProfiles.Find(Season);
		if (!Soft || Soft->IsNull() || !PackageExistsFor(Soft->ToSoftObjectPath()))
		{
			UE_LOG(LogTNWKAtmosphere, Log, TEXT("Season profile %s not found; using code defaults."), TNWKAtmosphere::LexSeason(Season));
			continue;
		}
		if (UTNWKSeasonProfile* Profile = Soft->LoadSynchronous())
		{
			SeasonValues[Index] = Profile->Values;
			LoadedProfiles.Add(Profile);
		}
	}
}

void UTNWKAtmosphereDirector::BindWorldParameterCollection(UWorld& InWorld)
{
	CollectionInstance = nullptr;
	WorldCollection = nullptr;
	ParameterWriter.Reset();
	for (bool& bHas : bCollectionHasParameter)
	{
		bHas = false;
	}

	const FSoftObjectPath& Path = GetDefault<UTNWKAtmosphereSettings>()->WorldParameterCollection;
	if (Path.IsNull() || !PackageExistsFor(Path))
	{
		UE_LOG(LogTNWKAtmosphere, Warning, TEXT("MPC_World not found at '%s'; the director runs without material parameters until US-REN-03 commits it."),
			*Path.ToString());
		return;
	}
	UMaterialParameterCollection* Collection = Cast<UMaterialParameterCollection>(Path.TryLoad());
	if (!Collection)
	{
		UE_LOG(LogTNWKAtmosphere, Warning, TEXT("'%s' is not a material parameter collection."), *Path.ToString());
		return;
	}
	WorldCollection = Collection;
	CollectionInstance = InWorld.GetParameterCollectionInstance(Collection);

	for (int32 Index = 0; Index < TNWKWorldParameterCount; ++Index)
	{
		const ETNWKWorldParameter Parameter = static_cast<ETNWKWorldParameter>(Index);
		const FName Name = TNWKWorldParameters::GetName(Parameter);
		const bool bHas = TNWKWorldParameters::IsVector(Parameter)
			? Collection->GetVectorParameterByName(Name) != nullptr
			: Collection->GetScalarParameterByName(Name) != nullptr;
		bCollectionHasParameter[Index] = bHas;
		if (!bHas)
		{
			UE_LOG(LogTNWKAtmosphere, Warning, TEXT("MPC_World has no %s parameter '%s'; it is skipped."),
				TNWKWorldParameters::IsVector(Parameter) ? TEXT("vector") : TEXT("scalar"), *Name.ToString());
		}
	}
}

void UTNWKAtmosphereDirector::ReportForeignSceneComponents(UWorld& InWorld)
{
	// Map content that sets light on its own. Logged as warnings (the content lint fails it); the runtime
	// guard in CheckComponentGuard and the MPC writer handles writes during play.
	int32 Found = 0;
	for (AActor* Actor : TActorRange<AActor>(&InWorld))
	{
		if (!Actor || Actor->IsA<ATNWKAtmosphereRig>())
		{
			continue;
		}
		const bool bLightingComponent =
			Actor->FindComponentByClass<UDirectionalLightComponent>() || Actor->FindComponentByClass<USkyLightComponent>()
			|| Actor->FindComponentByClass<USkyAtmosphereComponent>() || Actor->FindComponentByClass<UExponentialHeightFogComponent>()
			|| Actor->FindComponentByClass<UVolumetricCloudComponent>();
		bool bGradingVolume = false;
		if (const APostProcessVolume* Volume = Cast<APostProcessVolume>(Actor))
		{
			const FPostProcessSettings& S = Volume->Settings;
			bGradingVolume = S.bOverride_AutoExposureMinBrightness || S.bOverride_AutoExposureMaxBrightness
				|| S.bOverride_AutoExposureBias || S.bOverride_ColorGradingLUT || S.bOverride_WhiteTemp
				|| S.bOverride_ColorSaturation || S.bOverride_ColorContrast || S.bOverride_ColorGain;
		}
		if (bLightingComponent || bGradingVolume)
		{
			++Found;
			UE_LOG(LogTNWKAtmosphere, Warning, TEXT("[REN.SoleAuthority] %s sets %s outside the Atmosphere Director. Owner: rendering-lighting. Fix: remove it; the director's rig supplies it."),
				*Actor->GetPathName(), bLightingComponent ? TEXT("sun, sky, fog or sky light") : TEXT("exposure or grading"));
		}
	}
	ForeignSceneComponents = Found;
}

void UTNWKAtmosphereDirector::BindRig(UWorld& InWorld)
{
	Rig = nullptr;
	for (ATNWKAtmosphereRig* Candidate : TActorRange<ATNWKAtmosphereRig>(&InWorld))
	{
		if (!Rig)
		{
			Rig = Candidate;
		}
		else
		{
			UE_LOG(LogTNWKAtmosphere, Warning, TEXT("[REN.SoleAuthority] Second atmosphere rig %s ignored; remove it."), *Candidate->GetPathName());
		}
	}

	ReportForeignSceneComponents(InWorld);

	if (!Rig && bIsSoleWriter)
	{
		const UTNWKAtmosphereSettings* Settings = GetDefault<UTNWKAtmosphereSettings>();
		if (ForeignSceneComponents > 0)
		{
			UE_LOG(LogTNWKAtmosphere, Warning, TEXT("Not spawning the atmosphere rig: the map carries %d foreign lighting actors and two suns would light it. MPC_World is still written."),
				ForeignSceneComponents);
		}
		else if (Settings->bSpawnRigWhenMissing)
		{
			FActorSpawnParameters Params;
			Params.ObjectFlags |= RF_Transient;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Rig = InWorld.SpawnActor<ATNWKAtmosphereRig>(ATNWKAtmosphereRig::StaticClass(), FTransform::Identity, Params);
		}
	}

	if (!Rig)
	{
		return;
	}

	// Fixed post settings the director owns. Vignette, grain, fringe and motion blur stay off everywhere
	// (the 1891 memory is sharp); the film response and LUTs arrive with US-REN-04.
	if (UPostProcessComponent* Post = Rig->GetPostProcess())
	{
		FPostProcessSettings& S = Post->Settings;
		S.bOverride_AutoExposureSpeedUp = true;
		S.AutoExposureSpeedUp = 3.0f;
		S.bOverride_AutoExposureSpeedDown = true;
		S.AutoExposureSpeedDown = 3.0f; // Stepping out of a lamplit room must not leave the player blind for seconds.
		S.bOverride_VignetteIntensity = true;
		S.VignetteIntensity = 0.f;
		S.bOverride_FilmGrainIntensity = true;
		S.FilmGrainIntensity = 0.f;
		S.bOverride_SceneFringeIntensity = true;
		S.SceneFringeIntensity = 0.f;
		// Opens the shadows without lifting black, so a face under a hat brim still reads.
		S.bOverride_ColorGammaShadows = true;
		S.ColorGammaShadows = FVector4(1.f, 1.f, 1.f, 1.18f);
		S.bOverride_MotionBlurAmount = true;
		S.MotionBlurAmount = 0.f;
	}

	const FSoftObjectPath& CloudPath = GetDefault<UTNWKAtmosphereSettings>()->VolumetricCloudMaterial;
	if (UVolumetricCloudComponent* Cloud = Rig->GetVolumetricCloud())
	{
		bCloudMaterialBound = false;
		if (!CloudPath.IsNull() && PackageExistsFor(CloudPath))
		{
			if (UMaterialInterface* CloudMaterial = Cast<UMaterialInterface>(CloudPath.TryLoad()))
			{
				Cloud->SetMaterial(CloudMaterial);
				bCloudMaterialBound = true;
			}
		}
	}
	bPushedValid = false;
}

void UTNWKAtmosphereDirector::RouteForPreset()
{
	// Routing only: which component receives the cloud term. The state and its hash never see the preset.
	ETNWKPreset Preset = ETNWKPreset::Laptop;
	if (const UWorld* World = GetWorld())
	{
		if (const UGameInstance* GameInstance = World->GetGameInstance())
		{
			if (const UTNWKPresetSubsystem* Presets = GameInstance->GetSubsystem<UTNWKPresetSubsystem>())
			{
				Preset = Presets->GetCurrentPreset();
			}
		}
	}
	UVolumetricCloudComponent* Cloud = Rig ? Rig->GetVolumetricCloud() : nullptr;
	bVolumetricCloudsRouted = Cloud && bCloudMaterialBound && Preset != ETNWKPreset::Lowest;
	if (Cloud)
	{
		Cloud->SetVisibility(bVolumetricCloudsRouted);
	}
}

// ---------------------------------------------------------------------------------------------
// Inputs
// ---------------------------------------------------------------------------------------------

void UTNWKAtmosphereDirector::SetStoryDateSource(ITNWKStoryDateSource* Source, const UObject* Owner)
{
	StoryDateSource = Source;
	StoryDateSourceOwner = Owner;
	bStoryDateSourceOwned = Owner != nullptr;
}

void UTNWKAtmosphereDirector::SetWeatherSource(ITNWKWeatherSource* Source, const UObject* Owner)
{
	WeatherSource = Source;
	WeatherSourceOwner = Owner;
	bWeatherSourceOwned = Owner != nullptr;
}

void UTNWKAtmosphereDirector::SetWeatherState(const FTNWKWeatherInput& Weather)
{
	PushedWeather = Weather;
}

void UTNWKAtmosphereDirector::SetSeasonProfile(const UTNWKSeasonProfile* Profile)
{
	ExplicitProfile = const_cast<UTNWKSeasonProfile*>(Profile);
}

void UTNWKAtmosphereDirector::SetSurfaceAccumulation(float Wetness, float SnowAmount)
{
	Surface.Wetness = FMath::Clamp(Wetness, 0.f, 1.f);
	Surface.SnowAmount = FMath::Clamp(SnowAmount, 0.f, 1.f);
}

void UTNWKAtmosphereDirector::SetPlayerBrightness(float Stops)
{
	Stops = FMath::Clamp(Stops, -2.f, 2.f);
	if (PlayerBrightness != Stops)
	{
		PlayerBrightness = Stops;
		bPushedValid = false;
	}
}

void UTNWKAtmosphereDirector::SetFireGlow(float InFireGlow)
{
	FireGlow = FMath::Max(InFireGlow, 0.f);
}

bool UTNWKAtmosphereDirector::ApplyMissionLock(const UTNWKMissionAtmosphereLock* Lock)
{
	if (!Lock)
	{
		return false;
	}
	return ApplyMissionLockSpec(Lock->Lock);
}

bool UTNWKAtmosphereDirector::ApplyMissionLockSpec(const FTNWKMissionLockSpec& Spec)
{
	ActiveLock = Spec;
	bHasLock = true;
	ActiveClockCurve = ActiveLock.ClockCurve.IsNull() ? nullptr : ActiveLock.ClockCurve.LoadSynchronous();
	Clock.ApplyLock(ActiveLock, ActiveClockCurve.Get());
	UE_LOG(LogTNWKAtmosphere, Log, TEXT("Mission lock %s applied: clock %s, weather %s."),
		*ActiveLock.MissionId.ToString(), *TNWKAtmosphere::FormatClock(static_cast<float>(Clock.GetMinutes())),
		ActiveLock.bLockWeather ? TNWKAtmosphere::LexWeather(ActiveLock.Weather) : TEXT("free"));
	return true;
}

bool UTNWKAtmosphereDirector::ApplyMissionLockById(FName MissionId)
{
	const UTNWKAtmosphereSettings* Settings = GetDefault<UTNWKAtmosphereSettings>();
	const FString AssetName = UTNWKMissionAtmosphereLock::MakeAssetName(MissionId);
	const FSoftObjectPath Path(FString::Printf(TEXT("%s/%s.%s"), *Settings->MissionLockFolder, *AssetName, *AssetName));
	if (PackageExistsFor(Path))
	{
		if (const UTNWKMissionAtmosphereLock* Lock = Cast<UTNWKMissionAtmosphereLock>(Path.TryLoad()))
		{
			return ApplyMissionLock(Lock);
		}
	}
	if (Settings->bUseReferenceLocksWhenAssetMissing)
	{
		if (const FTNWKMissionLockSpec* Reference = TNWKAtmosphere::FindReferenceLockSpec(MissionId))
		{
			UE_LOG(LogTNWKAtmosphere, Warning, TEXT("%s not found; using the reference row from the architecture's lock table."), *Path.ToString());
			return ApplyMissionLockSpec(*Reference);
		}
	}
	UE_LOG(LogTNWKAtmosphere, Log, TEXT("No atmosphere lock for %s; free-roam clock and weather."), *MissionId.ToString());
	return false;
}

void UTNWKAtmosphereDirector::ReleaseMissionLock(FName MissionId)
{
	if (!bHasLock || (!MissionId.IsNone() && MissionId != ActiveLock.MissionId))
	{
		return;
	}
	UE_LOG(LogTNWKAtmosphere, Log, TEXT("Mission lock %s released."), *ActiveLock.MissionId.ToString());
	bHasLock = false;
	ActiveLock = FTNWKMissionLockSpec();
	ActiveClockCurve = nullptr;
	Clock.ReleaseLock();
}

FName UTNWKAtmosphereDirector::GetCurrentMissionId() const
{
	if (!DebugMissionId.IsNone())
	{
		return DebugMissionId;
	}
	if (StoryDateSource)
	{
		const FName FromStory = StoryDateSource->GetCurrentMissionId();
		if (!FromStory.IsNone())
		{
			return FromStory;
		}
	}
	return bHasLock ? ActiveLock.MissionId : NAME_None;
}

bool UTNWKAtmosphereDirector::RequestLookOverride(const FTNWKLookOverrideRequest& Request, UObject* Caller)
{
	const FName Mission = GetCurrentMissionId();
	const FString CallerName = Caller ? Caller->GetPathName() : FString(TEXT("(unknown caller)"));
	if (!FTNWKLookOverrideRegistry::IsRegistered(Request.OverrideName))
	{
		UE_LOG(LogTNWKAtmosphere, Warning, TEXT("[REN.OverrideRegistry] Refused look override %s in %s from %s: not in the registry."),
			*Request.OverrideName.ToString(), *Mission.ToString(), *CallerName);
		return false;
	}
	if (!FTNWKLookOverrideRegistry::IsApproved(Request.OverrideName, Mission))
	{
		UE_LOG(LogTNWKAtmosphere, Warning, TEXT("[REN.OverrideRegistry] Refused look override %s in %s from %s: mission not on its approved list."),
			*Request.OverrideName.ToString(), *Mission.ToString(), *CallerName);
		return false;
	}
	if (!bHasOverride || ActiveOverride.OverrideName != Request.OverrideName)
	{
		OverrideWeight = Request.BlendInSeconds <= 0.f ? 1.f : 0.f;
	}
	ActiveOverride = Request;
	bHasOverride = true;
	bOverrideReleasing = false;
	OverrideMissionId = Mission;
	UE_LOG(LogTNWKAtmosphere, Log, TEXT("Look override %s accepted in %s from %s."), *Request.OverrideName.ToString(), *Mission.ToString(), *CallerName);
	return true;
}

void UTNWKAtmosphereDirector::ReleaseLookOverride(FName OverrideName)
{
	if (bHasOverride && (OverrideName.IsNone() || OverrideName == ActiveOverride.OverrideName))
	{
		bOverrideReleasing = true;
	}
}

void UTNWKAtmosphereDirector::SetClockMinutes(float Minutes)
{
	Clock.SetMinutes(Minutes);
}

void UTNWKAtmosphereDirector::RegisterLocationVolume(ATNWKLocationVolume* Volume)
{
	if (Volume)
	{
		LocationVolumes.AddUnique(Volume);
	}
}

void UTNWKAtmosphereDirector::UnregisterLocationVolume(ATNWKLocationVolume* Volume)
{
	LocationVolumes.Remove(Volume);
}

void UTNWKAtmosphereDirector::SetDebugSeason(TOptional<ETNWKSeasonProfileId> Season) { DebugSeason = Season; }
void UTNWKAtmosphereDirector::SetDebugWeather(TOptional<ETNWKAtmosphereWeather> Weather) { DebugWeather = Weather; }
void UTNWKAtmosphereDirector::SetDebugDate(TOptional<FTNWKAtmosphereDate> Date) { DebugDate = Date; }
void UTNWKAtmosphereDirector::SetDebugMissionId(FName MissionId) { DebugMissionId = MissionId; }

// ---------------------------------------------------------------------------------------------
// Frame
// ---------------------------------------------------------------------------------------------

void UTNWKAtmosphereDirector::StepFrame(float DeltaSeconds)
{
	RefreshSources();
	Clock.Advance(DeltaSeconds);
	ResolveStoryDate();
	ResolveLocation();
	UpdateOverrideBlend(DeltaSeconds);
	BuildInputsAndEvaluate();
	if (bIsSoleWriter)
	{
		CheckComponentGuard();
		PushToComponents();
		PushToWorldParameters();
	}
}

void UTNWKAtmosphereDirector::RefreshSources()
{
	if (bStoryDateSourceOwned && !StoryDateSourceOwner.IsValid())
	{
		StoryDateSource = nullptr;
		bStoryDateSourceOwned = false;
	}
	if (bWeatherSourceOwned && !WeatherSourceOwner.IsValid())
	{
		WeatherSource = nullptr;
		bWeatherSourceOwned = false;
	}
}

void UTNWKAtmosphereDirector::ResolveStoryDate()
{
	FTNWKAtmosphereDate Date = GetDefault<UTNWKAtmosphereSettings>()->FallbackStoryDate;
	if (DebugDate.IsSet())
	{
		Date = DebugDate.GetValue();
	}
	else if (StoryDateSource)
	{
		FTNWKAtmosphereDate FromStory;
		if (StoryDateSource->GetStoryDate(FromStory) && FromStory.IsValid())
		{
			Date = FromStory;
		}
	}
	StoryDate = Date;
	if (!bWeightsValid || WeightsDate != StoryDate)
	{
		GetDefault<UTNWKAtmosphereSettings>()->SeasonCalendar.ComputeWeights(StoryDate, SeasonWeights);
		WeightsDate = StoryDate;
		bWeightsValid = true;
	}
}

void UTNWKAtmosphereDirector::ResolveLocation()
{
	Location = GetDefault<UTNWKAtmosphereSettings>()->DefaultLocation;
	if (LocationVolumes.Num() == 0)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
	if (!Controller)
	{
		return;
	}
	FVector ViewLocation;
	FRotator ViewRotation;
	Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);

	int32 BestPriority = MIN_int32;
	for (const TObjectPtr<ATNWKLocationVolume>& Volume : LocationVolumes)
	{
		if (Volume && Volume->Priority > BestPriority && Volume->EncompassesPoint(ViewLocation))
		{
			BestPriority = Volume->Priority;
			Location = Volume->LocationType;
		}
	}
}

void UTNWKAtmosphereDirector::UpdateOverrideBlend(float DeltaSeconds)
{
	if (!bHasOverride)
	{
		OverrideWeight = 0.f;
		return;
	}
	// The beat moved on to a mission the override is not approved for: cut it at once.
	const FName Mission = GetCurrentMissionId();
	if (!FTNWKLookOverrideRegistry::IsApproved(ActiveOverride.OverrideName, Mission))
	{
		UE_LOG(LogTNWKAtmosphere, Warning, TEXT("[REN.OverrideRegistry] %s removed: not approved in %s."),
			*ActiveOverride.OverrideName.ToString(), *Mission.ToString());
		bHasOverride = false;
		bOverrideReleasing = false;
		OverrideWeight = 0.f;
		return;
	}
	if (bOverrideReleasing)
	{
		OverrideWeight = ActiveOverride.BlendOutSeconds <= 0.f ? 0.f : OverrideWeight - DeltaSeconds / ActiveOverride.BlendOutSeconds;
		if (OverrideWeight <= 0.f)
		{
			OverrideWeight = 0.f;
			bHasOverride = false;
			bOverrideReleasing = false;
		}
		return;
	}
	OverrideWeight = ActiveOverride.BlendInSeconds <= 0.f ? 1.f : FMath::Min(1.f, OverrideWeight + DeltaSeconds / ActiveOverride.BlendInSeconds);
}

void UTNWKAtmosphereDirector::BuildInputsAndEvaluate()
{
	FTNWKAtmosphereInputs Inputs;
	Inputs.ClockMinutes = static_cast<float>(Clock.GetMinutes());
	Inputs.StoryDate = StoryDate;
	Inputs.LatitudeDeg = LatitudeDeg;
	for (int32 Index = 0; Index < TNWKSeasonProfileCount; ++Index)
	{
		Inputs.SeasonWeights[Index] = SeasonWeights[Index];
		Inputs.SeasonValues[Index] = &SeasonValues[Index];
	}
	if (DebugSeason.IsSet())
	{
		Inputs.ExplicitSeasonId = DebugSeason.GetValue();
		Inputs.ExplicitSeason = &SeasonValues[static_cast<int32>(Inputs.ExplicitSeasonId)];
	}
	else if (ExplicitProfile)
	{
		Inputs.ExplicitSeasonId = ExplicitProfile->Season;
		Inputs.ExplicitSeason = &ExplicitProfile->Values;
	}

	if (DebugWeather.IsSet())
	{
		Inputs.Weather = FTNWKWeatherInput::MakeDefault(DebugWeather.GetValue());
	}
	else if (!(WeatherSource && WeatherSource->GetWeather(Inputs.Weather)))
	{
		Inputs.Weather = PushedWeather;
	}
	if (!(WeatherSource && WeatherSource->GetSurfaceAccumulation(Inputs.Surface)))
	{
		Inputs.Surface = Surface;
	}
	Inputs.FireGlow = FireGlow;
	Inputs.Location = Location;
	Inputs.MissionLock = bHasLock ? &ActiveLock : nullptr;
	Inputs.LookOverride = bHasOverride ? &ActiveOverride : nullptr;
	Inputs.LookOverrideWeight = bHasOverride ? OverrideWeight : 0.f;

	Stack->Evaluate(Inputs, State, Provenance);
}

// ---------------------------------------------------------------------------------------------
// Output
// ---------------------------------------------------------------------------------------------

void UTNWKAtmosphereDirector::CheckComponentGuard()
{
	if (!Rig || !bPushedValid)
	{
		return;
	}
	const TCHAR* Foreign = nullptr;
	const UDirectionalLightComponent* Sun = Rig->GetSun();
	const UDirectionalLightComponent* Moon = Rig->GetMoon();
	const USkyLightComponent* Sky = Rig->GetSkyLight();
	const UExponentialHeightFogComponent* Fog = Rig->GetHeightFog();
	const UPostProcessComponent* Post = Rig->GetPostProcess();

	if (Sun && (Sun->Intensity != Pushed.SunIlluminanceLux || !Sun->GetComponentQuat().Equals(PushedSunQuat, 1.e-3f)))
	{
		Foreign = TEXT("the sun");
	}
	else if (Moon && (Moon->Intensity != Pushed.MoonIlluminanceLux || !Moon->GetComponentQuat().Equals(PushedMoonQuat, 1.e-3f)))
	{
		Foreign = TEXT("the moon");
	}
	else if (Sky && Sky->Intensity != Pushed.SkyLightIntensity)
	{
		Foreign = TEXT("the sky light");
	}
	else if (Fog && (Fog->FogDensity != Pushed.FogDensity || Fog->FogHeightFalloff != Pushed.FogHeightFalloff))
	{
		Foreign = TEXT("the height fog");
	}
	else if (Post && (Post->Settings.AutoExposureMinBrightness != Pushed.ExposureMinEV100
		|| Post->Settings.AutoExposureMaxBrightness != Pushed.ExposureMaxEV100))
	{
		Foreign = TEXT("exposure");
	}

	if (Foreign)
	{
		++ComponentForeignWrites;
		TNWKAtmosphereAuthority::ReportViolation(GetWorld(), TEXT("REN.SoleAuthority"),
			FString::Printf(TEXT("%s on the atmosphere rig was written outside the Atmosphere Director"), Foreign));
		bPushedValid = false; // Re-assert every value this frame.
	}
}

void UTNWKAtmosphereDirector::PushToComponents()
{
	if (!Rig)
	{
		return;
	}
	const FTNWKAtmosphereFieldMask Changed = bPushedValid ? FTNWKAtmosphereState::DiffMask(State, Pushed) : AF::All;
	if (Changed == 0)
	{
		return;
	}
	auto Has = [Changed](ETNWKAtmosphereField Field) { return (Changed & AF::Bit(Field)) != 0; };

	if (UDirectionalLightComponent* Sun = Rig->GetSun())
	{
		if (Has(ETNWKAtmosphereField::SunElevationDeg) || Has(ETNWKAtmosphereField::SunAzimuthDeg))
		{
			PushedSunQuat = LightRotationFor(State.SunElevationDeg, State.SunAzimuthDeg.Degrees);
			Sun->SetWorldRotation(PushedSunQuat);
			PushedSunQuat = Sun->GetComponentQuat();
		}
		if (Has(ETNWKAtmosphereField::SunIlluminanceLux)) { Sun->SetIntensity(State.SunIlluminanceLux); }
		if (Has(ETNWKAtmosphereField::SunColor)) { Sun->SetLightColor(State.SunColor); }
	}
	if (UDirectionalLightComponent* Moon = Rig->GetMoon())
	{
		if (Has(ETNWKAtmosphereField::MoonElevationDeg) || Has(ETNWKAtmosphereField::MoonAzimuthDeg))
		{
			Moon->SetWorldRotation(LightRotationFor(State.MoonElevationDeg, State.MoonAzimuthDeg.Degrees));
			PushedMoonQuat = Moon->GetComponentQuat();
		}
		if (Has(ETNWKAtmosphereField::MoonIlluminanceLux)) { Moon->SetIntensity(State.MoonIlluminanceLux); }
	}
	if (USkyAtmosphereComponent* Atmosphere = Rig->GetSkyAtmosphere())
	{
		if (Has(ETNWKAtmosphereField::AerosolHaze)) { Atmosphere->SetMieScatteringScale(DefaultMieScatteringScale * State.AerosolHaze); }
	}
	if (UExponentialHeightFogComponent* Fog = Rig->GetHeightFog())
	{
		if (Has(ETNWKAtmosphereField::FogDensity)) { Fog->SetFogDensity(State.FogDensity); }
		if (Has(ETNWKAtmosphereField::FogHeightFalloff)) { Fog->SetFogHeightFalloff(State.FogHeightFalloff); }
	}
	if (USkyLightComponent* Sky = Rig->GetSkyLight())
	{
		if (Has(ETNWKAtmosphereField::SkyLightIntensity)) { Sky->SetIntensity(State.SkyLightIntensity); }
		if (Has(ETNWKAtmosphereField::SunIlluminanceLux) || Has(ETNWKAtmosphereField::MoonIlluminanceLux) || Has(ETNWKAtmosphereField::GroundAlbedo))
		{
			Sky->SetLowerHemisphereColor(TNWKAtmosphere::ComputeGroundBounce(State));
		}
	}
	if (UPostProcessComponent* Post = Rig->GetPostProcess())
	{
		if (Has(ETNWKAtmosphereField::ExposureMinEV100) || Has(ETNWKAtmosphereField::ExposureMaxEV100))
		{
			// EV100 values need r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange=True (engine-platform's config).
			Post->Settings.bOverride_AutoExposureMinBrightness = true;
			Post->Settings.AutoExposureMinBrightness = State.ExposureMinEV100;
			Post->Settings.bOverride_AutoExposureMaxBrightness = true;
			Post->Settings.AutoExposureMaxBrightness = State.ExposureMaxEV100;
		}
		// Evening and night are graded up: dark enough to be night, light enough to play by. The engine's own bias is 1.
		Post->Settings.bOverride_AutoExposureBias = true;
		Post->Settings.AutoExposureBias = 1.f + PlayerBrightness
			+ (Location == ETNWKAtmosphereLocation::MercyInterior ? -0.3f : TNWKAtmosphere::ComputeNightLift(State.SunElevationDeg)); // A lamplit room is metered for its lamp already.
	}
	// Cloud cover drives the cloud material and LUT weights drive the composed LUT; both bind when
	// US-REN-03's cloud material and US-REN-04's grade blender exist.

	Pushed = State;
	bPushedValid = true;
}

void UTNWKAtmosphereDirector::PushToWorldParameters()
{
	if (!CollectionInstance)
	{
		return;
	}
	const float WindRadians = FMath::DegreesToRadians(State.WindDir.Degrees);
	FLinearColor Values[TNWKWorldParameterCount];
	Values[static_cast<int32>(ETNWKWorldParameter::Wetness)] = FLinearColor(State.Wetness, 0.f, 0.f, 0.f);
	Values[static_cast<int32>(ETNWKWorldParameter::SnowAmount)] = FLinearColor(State.SnowAmount, 0.f, 0.f, 0.f);
	// Snow line in world units (centimetres) so materials compare it with world-space Z directly.
	Values[static_cast<int32>(ETNWKWorldParameter::SnowLine)] = FLinearColor(State.SnowLine * 100.f, 0.f, 0.f, 0.f);
	Values[static_cast<int32>(ETNWKWorldParameter::WindDir)] = FLinearColor(FMath::Cos(WindRadians), FMath::Sin(WindRadians), 0.f, 0.f);
	Values[static_cast<int32>(ETNWKWorldParameter::WindStrength)] = FLinearColor(State.WindStrength, 0.f, 0.f, 0.f);
	Values[static_cast<int32>(ETNWKWorldParameter::Temperature)] = FLinearColor(State.Temperature, 0.f, 0.f, 0.f);
	Values[static_cast<int32>(ETNWKWorldParameter::FoliageSeason)] = FLinearColor(State.FoliageSeason, 0.f, 0.f, 0.f);
	Values[static_cast<int32>(ETNWKWorldParameter::AspenGold)] = FLinearColor(State.AspenGold, 0.f, 0.f, 0.f);
	Values[static_cast<int32>(ETNWKWorldParameter::DustAmount)] = FLinearColor(State.DustAmount, 0.f, 0.f, 0.f);
	Values[static_cast<int32>(ETNWKWorldParameter::FireGlow)] = FLinearColor(State.FireGlow, 0.f, 0.f, 0.f);

	FCollectionSink Sink(*CollectionInstance, bCollectionHasParameter);
	ParameterWriter.Write(Sink, Values, GetWorld());
}

void UTNWKAtmosphereDirector::DumpStack(FOutputDevice& Ar) const
{
	Ar.Logf(TEXT("Atmosphere stack: clock %s (%s), date %s, mission %s, location %s, lock %s, override %s (%.2f), hash %08x, foreign writes %d, foreign map lighting %d"),
		*TNWKAtmosphere::FormatClock(static_cast<float>(Clock.GetMinutes())),
		Clock.IsLocked() ? TEXT("locked") : TEXT("free"),
		*StoryDate.ToString(),
		*GetCurrentMissionId().ToString(),
		TNWKAtmosphere::LexLocation(Location),
		bHasLock ? *ActiveLock.MissionId.ToString() : TEXT("none"),
		bHasOverride ? *ActiveOverride.OverrideName.ToString() : TEXT("none"),
		OverrideWeight,
		State.ComputeHash(),
		GetForeignWriteCount(),
		ForeignSceneComponents);
	for (int32 Index = 0; Index < TNWKAtmosphereFieldCount; ++Index)
	{
		const ETNWKAtmosphereField Field = static_cast<ETNWKAtmosphereField>(Index);
		Ar.Logf(TEXT("  %-20s %-24s %-15s %s"),
			TNWKAtmosphereFields::GetName(Field),
			*State.FieldToString(Field),
			TNWKAtmosphere::LexSlot(Provenance.Source[Index]),
			*Provenance.LayerName[Index].ToString());
	}
}
