#include "Atmosphere/TNWKAtmosphereSettings.h"

#include "Atmosphere/TNWKSeasonProfile.h"

UTNWKAtmosphereSettings::UTNWKAtmosphereSettings()
{
	WorldParameterCollection = FSoftObjectPath(TEXT("/Game/Rendering/Atmosphere/MPC_World.MPC_World"));
	VolumetricCloudMaterial = FSoftObjectPath(TEXT("/Game/Rendering/Atmosphere/M_VolumetricCloud.M_VolumetricCloud"));

	SeasonProfiles.Add(ETNWKSeasonProfileId::Spring, TSoftObjectPtr<UTNWKSeasonProfile>(FSoftObjectPath(TEXT("/Game/Rendering/Atmosphere/Seasons/SP_Spring.SP_Spring"))));
	SeasonProfiles.Add(ETNWKSeasonProfileId::Summer, TSoftObjectPtr<UTNWKSeasonProfile>(FSoftObjectPath(TEXT("/Game/Rendering/Atmosphere/Seasons/SP_Summer.SP_Summer"))));
	SeasonProfiles.Add(ETNWKSeasonProfileId::Autumn, TSoftObjectPtr<UTNWKSeasonProfile>(FSoftObjectPath(TEXT("/Game/Rendering/Atmosphere/Seasons/SP_Autumn.SP_Autumn"))));
	SeasonProfiles.Add(ETNWKSeasonProfileId::Winter, TSoftObjectPtr<UTNWKSeasonProfile>(FSoftObjectPath(TEXT("/Game/Rendering/Atmosphere/Seasons/SP_Winter.SP_Winter"))));
	SeasonProfiles.Add(ETNWKSeasonProfileId::LateSummer1910, TSoftObjectPtr<UTNWKSeasonProfile>(FSoftObjectPath(TEXT("/Game/Rendering/Atmosphere/Seasons/SP_LateSummer1910.SP_LateSummer1910"))));
}
