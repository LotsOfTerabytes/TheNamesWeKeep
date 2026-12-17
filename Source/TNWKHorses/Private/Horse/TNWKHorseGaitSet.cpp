#include "Horse/TNWKHorseGaitSet.h"

FPrimaryAssetId UTNWKHorseGaitSet::GetPrimaryAssetId() const
{
    return FPrimaryAssetId(FPrimaryAssetType(TEXT("TNWKHorseGaitSet")), GetFName());
}
