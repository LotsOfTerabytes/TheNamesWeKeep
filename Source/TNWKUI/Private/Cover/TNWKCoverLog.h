#pragma once

#include "CoreMinimal.h"
#include "TNWKLog.h"

DECLARE_LOG_CATEGORY_EXTERN(LogTNWKCover, Log, All);

/** Named tick budget under the shared project stats (CodingStandard.md). Idle budget: 0.05 ms game thread (US-UI-04). */
DECLARE_CYCLE_STAT_EXTERN(TEXT("UI cover tick"), STAT_TNWKUICoverTick, STATGROUP_TNWK, );
