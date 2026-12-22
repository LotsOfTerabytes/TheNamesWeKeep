#include "Atmosphere/TNWKAtmosphereSettings.h"

#include "Atmosphere/TNWKSeasonProfile.h"
#include "Grading/TNWKLookOverride.h"
#include "Lighting/TNWKExposureProfile.h"

UTNWKAtmosphereSettings::UTNWKAtmosphereSettings()
{
	WorldParameterCollection = FSoftObjectPath(TEXT("/Game/Rendering/Atmosphere/MPC_World.MPC_World"));
	VolumetricCloudMaterial = FSoftObjectPath(TEXT("/Game/Rendering/Atmosphere/M_VolumetricCloud.M_VolumetricCloud"));
	CloudSheetMaterial = FSoftObjectPath(TEXT("/Game/Rendering/Atmosphere/M_CloudSheet.M_CloudSheet"));
	ExposureProfile = TSoftObjectPtr<UTNWKExposureProfile>(FSoftObjectPath(TEXT("/Game/Rendering/Atmosphere/DA_ExposureProfile.DA_ExposureProfile")));
	LookOverrideRegistry = TSoftObjectPtr<UTNWKLookOverrideRegistryAsset>(FSoftObjectPath(TEXT("/Game/Rendering/Atmosphere/DA_LookOverrideRegistry.DA_LookOverrideRegistry")));

	SeasonProfiles.Add(ETNWKSeasonProfileId::Spring, TSoftObjectPtr<UTNWKSeasonProfile>(FSoftObjectPath(TEXT("/Game/Rendering/Atmosphere/Seasons/SP_Spring.SP_Spring"))));
	SeasonProfiles.Add(ETNWKSeasonProfileId::Summer, TSoftObjectPtr<UTNWKSeasonProfile>(FSoftObjectPath(TEXT("/Game/Rendering/Atmosphere/Seasons/SP_Summer.SP_Summer"))));
	SeasonProfiles.Add(ETNWKSeasonProfileId::Autumn, TSoftObjectPtr<UTNWKSeasonProfile>(FSoftObjectPath(TEXT("/Game/Rendering/Atmosphere/Seasons/SP_Autumn.SP_Autumn"))));
	SeasonProfiles.Add(ETNWKSeasonProfileId::Winter, TSoftObjectPtr<UTNWKSeasonProfile>(FSoftObjectPath(TEXT("/Game/Rendering/Atmosphere/Seasons/SP_Winter.SP_Winter"))));
	SeasonProfiles.Add(ETNWKSeasonProfileId::LateSummer1910, TSoftObjectPtr<UTNWKSeasonProfile>(FSoftObjectPath(TEXT("/Game/Rendering/Atmosphere/Seasons/SP_LateSummer1910.SP_LateSummer1910"))));
}
