#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "TNWKLintRule.generated.h"

struct FTNWKLintFinding
{
	FString RuleId;
	FString Owner;
	FString Asset;
	FString Message;
	FString Fix;
	TArray<FString> Chain;
};

struct FTNWKLintContext
{
	bool bShipping = false;
	TArray<FName> Roots;
	TMap<FName, TArray<FName>> Dependencies;
};

/** Editor-only rules consume the asset registry; they never write gameplay state. */
UCLASS(Abstract)
class TNWKLINT_API UTNWKLintRule : public UObject
{
	GENERATED_BODY()

public:
	virtual FString RuleId() const PURE_VIRTUAL(UTNWKLintRule::RuleId, return FString(););
	virtual FString Owner() const PURE_VIRTUAL(UTNWKLintRule::Owner, return FString(););
	virtual FString Fix() const PURE_VIRTUAL(UTNWKLintRule::Fix, return FString(););
	virtual void Evaluate(const FTNWKLintContext& Context, TArray<FTNWKLintFinding>& Findings) const PURE_VIRTUAL(UTNWKLintRule::Evaluate, );
};
