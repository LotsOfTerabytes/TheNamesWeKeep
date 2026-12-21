#include "TNWKLintExceptionPolicy.h"

#include "Dom/JsonObject.h"
#include "Internationalization/Regex.h"

namespace
{
	FString KeyFor(const FString& Rule, const FString& Asset)
	{
		return Rule + TEXT(":") + Asset;
	}

	bool ReadRequired(const FJsonObject& Object, const TCHAR* Name, FString& Value)
	{
		return Object.TryGetStringField(Name, Value) && !Value.TrimStartAndEnd().IsEmpty();
	}

	bool ExactDate(const FString& Value, FDateTime& OutDate)
	{
		if (Value.Len() != 10 || Value[4] != TEXT('-') || Value[7] != TEXT('-'))
		{
			return false;
		}
		for (int32 Index = 0; Index < Value.Len(); ++Index)
		{
			if (Index != 4 && Index != 7 && (Value[Index] < TEXT('0') || Value[Index] > TEXT('9')))
			{
				return false;
			}
		}
		const int32 Year = FCString::Atoi(*Value.Left(4));
		const int32 Month = FCString::Atoi(*Value.Mid(5, 2));
		const int32 Day = FCString::Atoi(*Value.Right(2));
		if (!FDateTime::Validate(Year, Month, Day, 0, 0, 0, 0))
		{
			return false;
		}
		OutDate = FDateTime(Year, Month, Day);
		return true;
	}
}

bool FTNWKLintExceptionPolicy::Parse(const FJsonObject& Document, const TMap<FString, FString>& RuleOwners,
	const FDateTime& UtcNow, FTNWKLintExceptionPolicy& OutPolicy, TArray<FString>& OutErrors)
{
	OutPolicy.Entries.Reset();
	OutErrors.Reset();
	double Version = 0;
	const TArray<TSharedPtr<FJsonValue>>* Array = nullptr;
	if (!Document.TryGetNumberField(TEXT("schemaVersion"), Version) || Version != 1 ||
		!Document.TryGetArrayField(TEXT("exceptions"), Array))
	{
		OutErrors.Add(TEXT("Exceptions must use schemaVersion 1 and an exceptions array."));
		return false;
	}

	FTNWKLintExceptionPolicy Candidate;
	const FRegexPattern ExactAsset(TEXT("^/[A-Za-z0-9_]+(?:/[A-Za-z0-9_]+)+$"));
	for (int32 Index = 0; Index < Array->Num(); ++Index)
	{
		const TSharedPtr<FJsonObject> Object = (*Array)[Index]->AsObject();
		FTNWKLintException Entry;
		if (!Object.IsValid() || !ReadRequired(*Object, TEXT("rule"), Entry.Rule) ||
			!ReadRequired(*Object, TEXT("owner"), Entry.Owner) || !ReadRequired(*Object, TEXT("asset"), Entry.Asset) ||
			!ReadRequired(*Object, TEXT("reason"), Entry.Reason) || !ReadRequired(*Object, TEXT("approvedBy"), Entry.ApprovedBy) ||
			!ReadRequired(*Object, TEXT("createdOn"), Entry.CreatedOn) || !ReadRequired(*Object, TEXT("expiresOn"), Entry.ExpiresOn))
		{
			OutErrors.Add(FString::Printf(TEXT("Exception %d lacks required ownership, approval, reason, asset or dates."), Index));
			continue;
		}
		const FString Key = KeyFor(Entry.Rule, Entry.Asset);
		const FString* Owner = RuleOwners.Find(Entry.Rule);
		FRegexMatcher AssetMatcher(ExactAsset, Entry.Asset);
		if (!Owner || !Owner->Equals(Entry.Owner, ESearchCase::CaseSensitive) || !AssetMatcher.FindNext() || Candidate.Entries.Contains(Key))
		{
			OutErrors.Add(Key + TEXT(": unknown rule, wrong owner, non-exact package path or duplicate approval."));
			continue;
		}
		if (Entry.Rule == TEXT("TempAssets") || Entry.Rule == TEXT("FactOwnership"))
		{
			OutErrors.Add(Key + TEXT(": this project invariant cannot be waived by a lint exception."));
			continue;
		}
		FDateTime Created;
		FDateTime Expires;
		if (!ExactDate(Entry.CreatedOn, Created) || !ExactDate(Entry.ExpiresOn, Expires) ||
			Created > UtcNow.GetDate() || Expires <= Created || (Expires - Created).GetDays() > 14 || UtcNow >= Expires)
		{
			OutErrors.Add(Key + TEXT(": invalid, expired, future-dated or longer-than-fourteen-day approval. Expiry is 00:00 UTC."));
			continue;
		}
		Candidate.Entries.Add(Key, MoveTemp(Entry));
	}
	if (!OutErrors.IsEmpty())
	{
		return false;
	}
	OutPolicy = MoveTemp(Candidate);
	return true;
}

const FTNWKLintException* FTNWKLintExceptionPolicy::Match(const FTNWKLintFinding& Finding) const
{
	const FTNWKLintException* Entry = Entries.Find(KeyFor(Finding.RuleId, Finding.Asset));
	return Entry && Entry->Rule.Equals(Finding.RuleId, ESearchCase::CaseSensitive) &&
		Entry->Asset.Equals(Finding.Asset, ESearchCase::CaseSensitive) && Entry->Owner.Equals(Finding.Owner, ESearchCase::CaseSensitive) ? Entry : nullptr;
}

void FTNWKLintExceptionPolicy::Apply(TArray<FTNWKLintFinding>& Findings, TArray<FTNWKLintSuppressedFinding>& Suppressed) const
{
	TArray<FTNWKLintFinding> Remaining;
	Remaining.Reserve(Findings.Num());
	for (FTNWKLintFinding& Finding : Findings)
	{
		if (const FTNWKLintException* Approval = Match(Finding))
		{
			FTNWKLintSuppressedFinding& Waived = Suppressed.AddDefaulted_GetRef();
			Waived.Finding = MoveTemp(Finding);
			Waived.Approval = *Approval;
		}
		else
		{
			Remaining.Add(MoveTemp(Finding));
		}
	}
	Findings = MoveTemp(Remaining);
}
