#include "TNWKLintCommandlet.h"

#include "TNWKTempAssetsRule.h"
#include "TNWKLintExceptionPolicy.h"
#include "AssetRegistry/ARFilter.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	bool ReadJson(const FString& Filename, TSharedPtr<FJsonObject>& Object)
	{
		FString Text;
		return FFileHelper::LoadFileToString(Text, *Filename) &&
			FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Object) && Object.IsValid();
	}

	TSharedRef<FJsonValue> AsJson(const FTNWKLintFinding& Finding)
	{
		TSharedRef<FJsonObject> Object = MakeShared<FJsonObject>();
		Object->SetStringField(TEXT("rule"), Finding.RuleId);
		Object->SetStringField(TEXT("owner"), Finding.Owner);
		Object->SetStringField(TEXT("asset"), Finding.Asset);
		Object->SetStringField(TEXT("message"), Finding.Message);
		Object->SetStringField(TEXT("fix"), Finding.Fix);
		TArray<TSharedPtr<FJsonValue>> Chain;
		for (const FString& Name : Finding.Chain)
		{
			Chain.Add(MakeShared<FJsonValueString>(Name));
		}
		Object->SetArrayField(TEXT("chain"), Chain);
		return MakeShared<FJsonValueObject>(Object);
	}

	TSharedRef<FJsonValue> ApprovalJson(const FTNWKLintException& Approval)
	{
		TSharedRef<FJsonObject> Object = MakeShared<FJsonObject>();
		Object->SetStringField(TEXT("rule"), Approval.Rule);
		Object->SetStringField(TEXT("owner"), Approval.Owner);
		Object->SetStringField(TEXT("asset"), Approval.Asset);
		Object->SetStringField(TEXT("reason"), Approval.Reason);
		Object->SetStringField(TEXT("approvedBy"), Approval.ApprovedBy);
		Object->SetStringField(TEXT("createdOn"), Approval.CreatedOn);
		Object->SetStringField(TEXT("expiresOn"), Approval.ExpiresOn);
		return MakeShared<FJsonValueObject>(Object);
	}
}

UTNWKLintCommandlet::UTNWKLintCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

int32 UTNWKLintCommandlet::Main(const FString& Params)
{
	const bool bAll = FParse::Param(*Params, TEXT("all"));
	const bool bChanged = FParse::Param(*Params, TEXT("changed"));
	const bool bShipping = FParse::Param(*Params, TEXT("Shipping"));
	if (bAll == bChanged)
	{
		UE_LOG(LogTemp, Error, TEXT("TNWKLint [tools-pipeline]: select exactly one of -all or -changed."));
		return 2;
	}

	FTNWKLintContext Context;
	Context.bShipping = bShipping;
	TSharedPtr<FJsonObject> RulesObject;
	const TArray<TSharedPtr<FJsonValue>>* RulesArray = nullptr;
	if (!ReadJson(FPaths::ProjectDir() / TEXT("Build/Lint/Rules.json"), RulesObject) ||
		!RulesObject->TryGetArrayField(TEXT("rules"), RulesArray))
	{
		UE_LOG(LogTemp, Error, TEXT("TNWKLint [tools-pipeline]: cannot read the lint rule catalogue."));
		return 2;
	}
	TArray<TSharedPtr<FJsonValue>> RuleStatuses;
	TMap<FString, FString> RuleOwners;
	for (const TSharedPtr<FJsonValue>& Value : *RulesArray)
	{
		const TSharedPtr<FJsonObject> Rule = Value->AsObject();
		FString Id;
		FString Status;
		FString Backend;
		FString Owner;
		if (!Rule.IsValid() || !Rule->TryGetStringField(TEXT("id"), Id) || Id.IsEmpty() || RuleOwners.Contains(Id) ||
			!Rule->TryGetStringField(TEXT("status"), Status) || (Status != TEXT("active") && Status != TEXT("inactive")) ||
			!Rule->TryGetStringField(TEXT("owner"), Owner) || Owner.TrimStartAndEnd().IsEmpty())
		{
			UE_LOG(LogTemp, Error, TEXT("TNWKLint [tools-pipeline]: malformed lint rule entry."));
			return 2;
		}
		RuleOwners.Add(Id, Owner);
		Rule->TryGetStringField(TEXT("backend"), Backend);
		if (Status == TEXT("active") && Backend == TEXT("TNWKLint") && Id != TEXT("TempAssets"))
		{
			UE_LOG(LogTemp, Error, TEXT("TNWKLint [tools-pipeline]: active native rule %s has no registered implementation."), *Id);
			return 2;
		}
		TSharedRef<FJsonObject> RuleStatus = MakeShared<FJsonObject>();
		RuleStatus->SetStringField(TEXT("id"), Id);
		RuleStatus->SetStringField(TEXT("status"), Status == TEXT("inactive") ? TEXT("inactive, waiting for owning story") :
			Backend != TEXT("TNWKLint") ? TEXT("delegated; run its named backend separately") :
			bShipping ? TEXT("checked") : TEXT("inactive; requires Shipping root manifest"));
		FString WaitingFor;
		if (Rule->TryGetStringField(TEXT("waitingFor"), WaitingFor))
		{
			RuleStatus->SetStringField(TEXT("waitingFor"), WaitingFor);
		}
		RuleStatuses.Add(MakeShared<FJsonValueObject>(RuleStatus));
	}
	TSharedPtr<FJsonObject> Exceptions;
	FTNWKLintExceptionPolicy ExceptionPolicy;
	TArray<FString> ExceptionErrors;
	const FString ExceptionsPath = FPaths::ProjectDir() / TEXT("Build/Lint/Exceptions.json");
	if (!ReadJson(ExceptionsPath, Exceptions))
	{
		UE_LOG(LogTemp, Error, TEXT("TNWKLint [tools-pipeline]: cannot read %s."), *ExceptionsPath);
		return 2;
	}
	if (!FTNWKLintExceptionPolicy::Parse(*Exceptions, RuleOwners, FDateTime::UtcNow(), ExceptionPolicy, ExceptionErrors))
	{
		for (const FString& Error : ExceptionErrors)
		{
			UE_LOG(LogTemp, Error, TEXT("TNWKLint.Exceptions [tools-pipeline]: %s Fix: obtain a current, exact-package approval from the rule's owning department."), *Error);
		}
		return 2;
	}
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	Registry.SearchAllAssets(true);
	FARFilter Filter;
	Filter.PackagePaths.Add(TEXT("/Game"));
	Filter.bRecursivePaths = true;
	TArray<FAssetData> Assets;
	if (!Registry.GetAssets(Filter, Assets))
	{
		UE_LOG(LogTemp, Error, TEXT("TNWKLint [tools-pipeline]: failed to enumerate /Game assets."));
		return 2;
	}

	if (bChanged)
	{
		FString Filename;
		FString Contents;
		if (!FParse::Value(*Params, TEXT("ChangedPackagesFile="), Filename) || !FFileHelper::LoadFileToString(Contents, *Filename))
		{
			UE_LOG(LogTemp, Error, TEXT("TNWKLint [tools-pipeline]: -changed requires a readable -ChangedPackagesFile of one package ID per line."));
			return 2;
		}
		TArray<FString> Names;
		Contents.ParseIntoArrayLines(Names, true);
		for (FString Name : Names)
		{
			Name.TrimStartAndEndInline();
			if (!Name.StartsWith(TEXT("/Game/")) || !FPackageName::IsValidLongPackageName(Name))
			{
				UE_LOG(LogTemp, Error, TEXT("TNWKLint [tools-pipeline]: invalid changed package %s."), *Name);
				return 2;
			}
			Context.Roots.AddUnique(FName(Name));
		}
		for (int32 Index = 0; Index < Context.Roots.Num(); ++Index)
		{
			TArray<FName> Referencers;
			Registry.GetReferencers(Context.Roots[Index], Referencers);
			for (FName Referencer : Referencers)
			{
				Context.Roots.AddUnique(Referencer);
			}
		}
	}
	else
	{
		for (const FAssetData& Asset : Assets)
		{
			Context.Roots.AddUnique(Asset.PackageName);
		}
	}

	if (bShipping)
	{
		FString RootsPath;
		TSharedPtr<FJsonObject> RootsObject;
		if (!FParse::Value(*Params, TEXT("ShippingRoots="), RootsPath) || !ReadJson(RootsPath, RootsObject))
		{
			UE_LOG(LogTemp, Error, TEXT("TempAssets [tools-pipeline]: Shipping requires a reviewed -ShippingRoots JSON manifest; no roots are guessed."));
			return 2;
		}
		const TArray<TSharedPtr<FJsonValue>>* Roots = nullptr;
		if (!RootsObject->TryGetArrayField(TEXT("packages"), Roots) || Roots->IsEmpty())
		{
			UE_LOG(LogTemp, Error, TEXT("TempAssets [tools-pipeline]: Shipping roots must be a nonempty packages array."));
			return 2;
		}
		Context.Roots.Reset();
		for (const TSharedPtr<FJsonValue>& Root : *Roots)
		{
			FString Name;
			if (!Root->TryGetString(Name) || !FPackageName::IsValidLongPackageName(Name))
			{
				UE_LOG(LogTemp, Error, TEXT("TempAssets [tools-pipeline]: invalid Shipping root package."));
				return 2;
			}
			TArray<FAssetData> RootAssets;
			Registry.GetAssetsByPackageName(FName(Name), RootAssets);
			if (RootAssets.IsEmpty())
			{
				UE_LOG(LogTemp, Error, TEXT("TempAssets [tools-pipeline]: Shipping root %s does not resolve to an asset."), *Name);
				return 2;
			}
			Context.Roots.AddUnique(FName(Name));
		}
	}

	TArray<FName> Queue = Context.Roots;
	for (int32 Index = 0; Index < Queue.Num(); ++Index)
	{
		const FName Package = Queue[Index];
		if (Context.Dependencies.Contains(Package))
		{
			continue;
		}
		TArray<FName> Dependencies;
		Registry.GetDependencies(Package, Dependencies);
		Dependencies.Sort(FNameLexicalLess());
		Context.Dependencies.Add(Package, Dependencies);
		Queue.Append(Dependencies);
	}

	TArray<FTNWKLintFinding> Findings;
	NewObject<UTNWKTempAssetsRule>()->Evaluate(Context, Findings);
	TArray<FTNWKLintSuppressedFinding> Suppressed;
	ExceptionPolicy.Apply(Findings, Suppressed);
	TArray<TSharedPtr<FJsonValue>> JsonFindings;
	for (const FTNWKLintFinding& Finding : Findings)
	{
		JsonFindings.Add(AsJson(Finding));
		UE_LOG(LogTemp, Error, TEXT("%s [%s] %s: %s Chain: %s Fix: %s"), *Finding.RuleId, *Finding.Owner,
			*Finding.Asset, *Finding.Message, *FString::Join(Finding.Chain, TEXT(" -> ")), *Finding.Fix);
	}
	TArray<TSharedPtr<FJsonValue>> JsonSuppressed;
	for (const FTNWKLintSuppressedFinding& Waived : Suppressed)
	{
		TSharedRef<FJsonObject> Record = MakeShared<FJsonObject>();
		Record->SetField(TEXT("finding"), AsJson(Waived.Finding));
		Record->SetField(TEXT("approval"), ApprovalJson(Waived.Approval));
		JsonSuppressed.Add(MakeShared<FJsonValueObject>(Record));
		UE_LOG(LogTemp, Warning, TEXT("%s [%s] %s: waived by %s until %s 00:00 UTC. Reason: %s"),
			*Waived.Finding.RuleId, *Waived.Finding.Owner, *Waived.Finding.Asset, *Waived.Approval.ApprovedBy,
			*Waived.Approval.ExpiresOn, *Waived.Approval.Reason);
	}

	TSharedRef<FJsonObject> Report = MakeShared<FJsonObject>();
	Report->SetNumberField(TEXT("schemaVersion"), 1);
	Report->SetStringField(TEXT("status"), !Findings.IsEmpty() ? TEXT("failed") : Suppressed.IsEmpty() ? TEXT("passed") : TEXT("passed-with-exceptions"));
	Report->SetStringField(TEXT("scope"), bShipping ? TEXT("Shipping root dependency closure") : TEXT("asset enumeration; Shipping-only TempAssets rule inactive"));
	Report->SetNumberField(TEXT("packageCount"), Context.Dependencies.Num());
	Report->SetArrayField(TEXT("findings"), JsonFindings);
	Report->SetArrayField(TEXT("suppressedFindings"), JsonSuppressed);
	Report->SetNumberField(TEXT("validatedExceptionCount"), ExceptionPolicy.Num());
	Report->SetNumberField(TEXT("appliedExceptionCount"), Suppressed.Num());
	Report->SetArrayField(TEXT("rules"), RuleStatuses);
	Report->SetBoolField(TEXT("shippingTempAssetsChecked"), bShipping);
	FString ReportPath = FPaths::ProjectSavedDir() / TEXT("CI/lint.json");
	FParse::Value(*Params, TEXT("Report="), ReportPath);
	FString Text;
	FJsonSerializer::Serialize(Report, TJsonWriterFactory<>::Create(&Text));
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(ReportPath), true);
	if (!FFileHelper::SaveStringToFile(Text, *ReportPath))
	{
		UE_LOG(LogTemp, Error, TEXT("TNWKLint [tools-pipeline]: could not write report %s."), *ReportPath);
		return 2;
	}
	UE_LOG(LogTemp, Display, TEXT("TNWKLint [tools-pipeline]: %d packages, %d findings; Shipping check %s."), Context.Dependencies.Num(), Findings.Num(), bShipping ? TEXT("active") : TEXT("inactive"));
	return Findings.IsEmpty() ? 0 : 1;
}
