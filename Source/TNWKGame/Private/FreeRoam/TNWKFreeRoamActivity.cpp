#include "FreeRoam/TNWKFreeRoamActivity.h"

bool UTNWKFreeRoamActivity::IsInHours(float ClockMinutes, float FromHour, float ToHour)
{
    if (FMath::IsNearlyEqual(FromHour, ToHour) || ClockMinutes < 0.0f)
    {
        return true;
    }
    const float Hour = ClockMinutes / 60.0f;
    return FromHour < ToHour ? Hour >= FromHour && Hour < ToHour : Hour >= FromHour || Hour < ToHour;
}

bool UTNWKFreeRoamActivity::IsOfferedAt(float ClockMinutes) const
{
    return IsInHours(ClockMinutes, HourFrom, HourTo);
}
