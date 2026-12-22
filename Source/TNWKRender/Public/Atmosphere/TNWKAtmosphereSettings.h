#pragma once

#include "Engine/DeveloperSettings.h"
#include "Atmosphere/TNWKAtmosphereTypes.h"
#include "Atmosphere/TNWKSeasonCalendar.h"
#include "TNWKAtmosphereSettings.generated.h"

class UMaterialInterface;
class UTNWKExposureProfile;
class UTNWKLookOverrideRegistryAsset;
class UMaterialParameterCollection;
class UTNWKSeasonProfile;

/**
 * Project settings for the Atmosphere Director (Project Settings > Game > TNWK Atmosphere).
 * Defaults live here in code, so no config file has to change; the soft paths point where the editor
 * should create the assets, and the director runs without any of them.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "TNWK Atmosphere"))
class TNWKRENDER_API UTNWKAtmosphereSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UTNWKAtmosphereSettings();

	/** `MPC_World`, committed by US-REN-03. Without it the director computes state and skips the writes. */
	UPROPERTY(Config, EditAnywhere, Category = "Assets", meta = (AllowedClasses = "/Script/Engine.MaterialParameterCollection"))
	FSoftObjectPath WorldParameterCollection;

	/** `SP_*` profiles; a missing asset uses FTNWKSeasonValues::MakeDefault. */
	UPROPERTY(Config, EditAnywhere, Category = "Assets")
	TMap<ETNWKSeasonProfileId, TSoftObjectPtr<UTNWKSeasonProfile>> SeasonProfiles;

	/** Folder holding `MAL_<MissionId>` lock assets. */
	UPROPERTY(Config, EditAnywhere, Category = "Assets")
	FString MissionLockFolder = TEXT("/Game/Rendering/Atmosphere/Locks");

	/** If a `MAL_*` asset is missing, use the reference row from §4's table (with a warning). */
	UPROPERTY(Config, EditAnywhere, Category = "Assets")
	bool bUseReferenceLocksWhenAssetMissing = true;

	/** Cloud material for the volumetric cloud component (US-REN-03). Empty or missing: no volumetric clouds. */
	UPROPERTY(Config, EditAnywhere, Category = "Assets", meta = (AllowedClasses = "/Script/Engine.MaterialInterface"))
	FSoftObjectPath VolumetricCloudMaterial;

	/** Clouds and stars painted on the sky, cheap enough for every preset. Missing: an empty sky. Made by generate_cloud_sheet.py. */
	UPROPERTY(Config, EditAnywhere, Category = "Assets", meta = (AllowedClasses = "/Script/Engine.MaterialInterface"))
	FSoftObjectPath CloudSheetMaterial;

	/** Exposure clamps per kind of place; missing: FTNWKExposureRanges' defaults. */
	UPROPERTY(Config, EditAnywhere, Category = "Assets")
	TSoftObjectPtr<UTNWKExposureProfile> ExposureProfile;

	/** Tuned values for approved look overrides; missing: TNWKLookOverrides' defaults. */
	UPROPERTY(Config, EditAnywhere, Category = "Assets")
	TSoftObjectPtr<UTNWKLookOverrideRegistryAsset> LookOverrideRegistry;

	/** How far a mission's colour-script tile may pull the grade; 0 leaves base, season and weather alone. */
	UPROPERTY(Config, EditAnywhere, Category = "Grade", meta = (ClampMin = "0", ClampMax = "1"))
	float MissionGradeStrength = 1.f;

	/** Air between the player and the hills, times the real distance: a small valley needs more to read as a deep one. */
	UPROPERTY(Config, EditAnywhere, Category = "Sky", meta = (ClampMin = "0", ClampMax = "3"))
	float AerialPerspectiveScale = 2.f;

	/** Real minutes per game day (CLAUDE.md item 5: 48). */
	UPROPERTY(Config, EditAnywhere, Category = "Clock", meta = (ClampMin = "1"))
	float RealMinutesPerGameDay = 48.f;

	/** Clock at world start when nothing restores it (game minutes since midnight). */
	UPROPERTY(Config, EditAnywhere, Category = "Clock", meta = (ClampMin = "0", ClampMax = "1439"))
	float InitialClockMinutes = 720.f;

	/** Fictional latitude of the valley (§3). */
	UPROPERTY(Config, EditAnywhere, Category = "Solar")
	float LatitudeDeg = 40.f;

	/** Story date used until a story date source is registered (calendar.json `startDate`). */
	UPROPERTY(Config, EditAnywhere, Category = "Season")
	FTNWKAtmosphereDate FallbackStoryDate;

	/** Season fallback until US-WLD-05 sets profiles. */
	UPROPERTY(Config, EditAnywhere, Category = "Season")
	FTNWKSeasonCalendar SeasonCalendar;

	/** Location type outside every `ATNWKLocationVolume`. */
	UPROPERTY(Config, EditAnywhere, Category = "Location")
	ETNWKAtmosphereLocation DefaultLocation = ETNWKAtmosphereLocation::Valley;

	/**
	 * Spawn the director's rig (sun, moon, sky, clouds, fog, sky light, unbound post volume) in game worlds
	 * that have none. Skipped, with a REN.SoleAuthority report, if the map already carries its own.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Rig")
	bool bSpawnRigWhenMissing = true;

	virtual FName GetCategoryName() const override { return TEXT("Game"); }
};
