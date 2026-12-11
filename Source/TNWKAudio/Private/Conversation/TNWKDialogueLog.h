// The Names We Keep: unofficial fan concept. Private log category and stat group for dialogue (US-AUD-03).
#pragma once

#include "Logging/LogMacros.h"
#include "Stats/Stats.h"

DECLARE_LOG_CATEGORY_EXTERN(LogTNWKDialogue, Log, All);

// Own group until TNWKAudio may depend on TNWKCore's shared STATGROUP_TNWK (outside this story's Build.cs change).
DECLARE_STATS_GROUP(TEXT("TNWK Dialogue"), STATGROUP_TNWKDialogue, STATCAT_Advanced);
