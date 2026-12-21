#pragma once

#include "Commandlets/Commandlet.h"
#include "TNWKValidateSeedShadersCommandlet.generated.h"

/** Editor-only validation of fresh cook metadata; this never creates a PSO cache. */
UCLASS()
class UTNWKValidateSeedShadersCommandlet final : public UCommandlet
{
	GENERATED_BODY()

public:
	UTNWKValidateSeedShadersCommandlet();
	virtual int32 Main(const FString& Params) override;
};
