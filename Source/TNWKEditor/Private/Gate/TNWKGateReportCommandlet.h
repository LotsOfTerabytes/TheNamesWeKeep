#pragma once

#include "Commandlets/Commandlet.h"
#include "TNWKGateReportCommandlet.generated.h"

/**
 * US-ENG-04. -run=TNWKGateReport [-Dir=Saved/Gate] [-Out=Saved/Gate/EngineGate_M0.md]
 * -SkipFrames=N leaves out the first N frames of every run (map load); the report says how many.
 * Each subfolder of Dir is one configuration and each .csv in it is one run (capture with r.GPUCsvStatsEnabled 1).
 * Exit code: 0 at least one configuration meets every number, 1 none does, 2 the input could not be read.
 */
UCLASS()
class UTNWKGateReportCommandlet final : public UCommandlet
{
	GENERATED_BODY()

public:
	UTNWKGateReportCommandlet();
	virtual int32 Main(const FString& Params) override;
};
