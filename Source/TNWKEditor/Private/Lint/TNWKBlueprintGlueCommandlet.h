#pragma once

#include "Commandlets/Commandlet.h"
#include "TNWKBlueprintGlueCommandlet.generated.h"

UCLASS()
class UTNWKBlueprintGlueCommandlet final : public UCommandlet
{
	GENERATED_BODY()

public:
	UTNWKBlueprintGlueCommandlet();
	virtual int32 Main(const FString& Params) override;
};
