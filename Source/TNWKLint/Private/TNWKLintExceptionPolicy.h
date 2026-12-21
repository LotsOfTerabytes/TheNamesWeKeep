#pragma once

#include "TNWKLintRule.h"

class FJsonObject;

struct FTNWKLintException
{
	FString Rule;
	FString Owner;
	FString Asset;
	FString Reason;
	FString ApprovedBy;
	FString CreatedOn;
	FString ExpiresOn;
};

struct FTNWKLintSuppressedFinding
{
	FTNWKLintFinding Finding;
	FTNWKLintException Approval;
};

/** An approval can waive a lint finding, never a non-negotiable project invariant. */
class FTNWKLintExceptionPolicy
{
public:
	static bool Parse(const FJsonObject& Document, const TMap<FString, FString>& RuleOwners,
		const FDateTime& UtcNow, FTNWKLintExceptionPolicy& OutPolicy, TArray<FString>& OutErrors);
	const FTNWKLintException* Match(const FTNWKLintFinding& Finding) const;
	void Apply(TArray<FTNWKLintFinding>& Findings, TArray<FTNWKLintSuppressedFinding>& Suppressed) const;
	int32 Num() const { return Entries.Num(); }

private:
	TMap<FString, FTNWKLintException> Entries;
};
