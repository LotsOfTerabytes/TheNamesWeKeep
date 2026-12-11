#pragma once

#include "Commandlets/Commandlet.h"
#include "TNWKGenerateBootstrapMapCommandlet.generated.h"

UCLASS()
class UTNWKGenerateBootstrapMapCommandlet final : public UCommandlet
{
    GENERATED_BODY()

public:
    virtual int32 Main(const FString& Params) override;
};
