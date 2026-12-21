#pragma once

#include "Commandlets/Commandlet.h"
#include "TNWKFastSpeedRuleCommandlet.generated.h"

/** Checks a preset's loading range against the measured streaming latency of a traversal. */
UCLASS()
class UTNWKFastSpeedRuleCommandlet final : public UCommandlet
{
    GENERATED_BODY()

public:
    UTNWKFastSpeedRuleCommandlet();
    virtual int32 Main(const FString& Params) override;
};
