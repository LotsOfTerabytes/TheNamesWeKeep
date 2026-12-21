#pragma once

#include "TNWKLintRule.h"
#include "TNWKTempAssetsRule.generated.h"

UCLASS()
class UTNWKTempAssetsRule final : public UTNWKLintRule
{
	GENERATED_BODY()

public:
	virtual FString RuleId() const override { return TEXT("TempAssets"); }
	virtual FString Owner() const override { return TEXT("tools-pipeline"); }
	virtual FString Fix() const override { return TEXT("Remove the TEMP_ asset from the Shipping root dependency chain."); }
	virtual void Evaluate(const FTNWKLintContext& Context, TArray<FTNWKLintFinding>& Findings) const override;
};
