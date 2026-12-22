// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-04 Valley wildlife: log category and named budgets.

#pragma once

#include "CoreMinimal.h"
#include "Logging/LogMacros.h"
#include "Stats/Stats.h"
#include "TNWKLog.h"

DECLARE_LOG_CATEGORY_EXTERN(LogTNWKWildlife, Log, All);

/** Budget 0.35 ms, landing at or under 0.29 ms, drawing included (US-AI-04 criterion 1). */
DECLARE_CYCLE_STAT_EXTERN(TEXT("AI Wildlife Simulate"), STAT_TNWKWildlifeSimulate, STATGROUP_TNWK, );
DECLARE_CYCLE_STAT_EXTERN(TEXT("AI Wildlife Draw"), STAT_TNWKWildlifeDraw, STATGROUP_TNWK, );
