// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01).

#pragma once

#include "Logging/LogMacros.h"
#include "Stats/Stats.h"
#include "TNWKLog.h"

DECLARE_LOG_CATEGORY_EXTERN(LogTNWKScene, Log, All);

/** Game-thread budget for the scene director and Sequencer evaluation: 1.25 ms with eight bound characters (US-CIN-01). */
DECLARE_CYCLE_STAT_EXTERN(TEXT("Scene director tick"), STAT_TNWKSceneDirectorTick, STATGROUP_TNWK, );
