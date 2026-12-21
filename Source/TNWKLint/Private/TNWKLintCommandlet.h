#pragma once

#include "Commandlets/Commandlet.h"
#include "TNWKLintCommandlet.generated.h"

UCLASS()
class UTNWKLintCommandlet final : public UCommandlet
{
	GENERATED_BODY()

public:
	UTNWKLintCommandlet();
	virtual int32 Main(const FString& Params) override;
};
