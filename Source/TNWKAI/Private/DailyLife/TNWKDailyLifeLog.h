// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-01 Mercy daily life: log category and the named game-thread budget stat.

#pragma once

#include "CoreMinimal.h"
#include "Logging/LogMacros.h"
#include "Stats/Stats.h"
#include "TNWKLog.h"

DECLARE_LOG_CATEGORY_EXTERN(LogTNWKDailyLife, Log, All);

/** Daily life's share of the proposed 3.0 ms AI allocation (US-AI-01 lands at or under 2.55 ms at the C2_03 supper). */
DECLARE_CYCLE_STAT_EXTERN(TEXT("AI DailyLife Tick"), STAT_TNWKDailyLifeTick, STATGROUP_TNWK, );
