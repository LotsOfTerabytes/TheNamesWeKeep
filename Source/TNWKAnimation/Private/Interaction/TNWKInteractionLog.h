// The Names We Keep: unofficial fan concept. Original work.

#pragma once

#include "Logging/LogMacros.h"
#include "Stats/Stats.h"
#include "TNWKLog.h"

DECLARE_LOG_CATEGORY_EXTERN(LogTNWKInteraction, Log, All);

/** Named budget under the shared project stats (CodingStandard.md): hold ticking and queries. */
DECLARE_CYCLE_STAT_EXTERN(TEXT("TNWK Interactable holds"), STAT_TNWKInteractableHolds, STATGROUP_TNWK, );
DECLARE_CYCLE_STAT_EXTERN(TEXT("TNWK Interactable queries"), STAT_TNWKInteractableQueries, STATGROUP_TNWK, );
