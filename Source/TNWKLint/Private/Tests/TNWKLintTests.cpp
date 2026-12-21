#include "TNWKTempAssetsRule.h"
#include "TNWKLintExceptionPolicy.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Dom/JsonObject.h"

namespace
{
	TSharedRef<FJsonObject> ExceptionFixture(const FString& Rule = TEXT("MeshLods"), const FString& Owner = TEXT("world-streaming"))
	{
		TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("rule"), Rule);
		Entry->SetStringField(TEXT("owner"), Owner);
		Entry->SetStringField(TEXT("asset"), TEXT("/Game/Props/Fixture"));
		Entry->SetStringField(TEXT("reason"), TEXT("Synthetic policy test only."));
		Entry->SetStringField(TEXT("approvedBy"), TEXT("fixture-owner"));
		Entry->SetStringField(TEXT("createdOn"), TEXT("2026-12-01"));
		Entry->SetStringField(TEXT("expiresOn"), TEXT("2026-12-15"));
		TSharedRef<FJsonObject> Document = MakeShared<FJsonObject>();
		Document->SetNumberField(TEXT("schemaVersion"), 1);
		Document->SetArrayField(TEXT("exceptions"), {MakeShared<FJsonValueObject>(Entry)});
		return Document;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKTempAssetChainsTest, "TNWK.Lint.TempAssets.Chains",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTNWKTempAssetChainsTest::RunTest(const FString& Parameters)
{
	FTNWKLintContext Context;
	Context.bShipping = true;
	Context.Roots = {TEXT("/Game/Maps/Fixture")};
	Context.Dependencies.Add(TEXT("/Game/Maps/Fixture"), {TEXT("/Game/Props/Middle")});
	Context.Dependencies.Add(TEXT("/Game/Props/Middle"), {TEXT("/Game/Props/TEMP_Chair"), TEXT("/Game/Maps/Fixture")});
	Context.Dependencies.Add(TEXT("/Game/Props/TEMP_Chair"), {});
	Context.Dependencies.Add(TEXT("/Game/Props/TEMP_Unreachable"), {});
	TArray<FTNWKLintFinding> Findings;
	UTNWKTempAssetsRule* Rule = NewObject<UTNWKTempAssetsRule>();
	Rule->Evaluate(Context, Findings);
	TestEqual(TEXT("Reachable temporary content fails once, even through a cycle"), Findings.Num(), 1);
	if (Findings.Num() == 1)
	{
		TestEqual(TEXT("The finding names the owning department"), Findings[0].Owner, FString(TEXT("tools-pipeline")));
		TestEqual(TEXT("The finding includes the full two-reference chain"), Findings[0].Chain.Num(), 3);
		TestEqual(TEXT("The chain starts at the Shipping root"), Findings[0].Chain[0], FString(TEXT("/Game/Maps/Fixture")));
		TestEqual(TEXT("The chain identifies the temporary asset"), Findings[0].Chain.Last(), FString(TEXT("/Game/Props/TEMP_Chair")));
	}
	Context.bShipping = false;
	Findings.Reset();
	Rule->Evaluate(Context, Findings);
	TestTrue(TEXT("Prototype content remains allowed outside Shipping"), Findings.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKLintExceptionsValidationTest, "TNWK.Lint.Exceptions.Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTNWKLintExceptionsValidationTest::RunTest(const FString& Parameters)
{
	const TMap<FString, FString> Owners = {{TEXT("MeshLods"), TEXT("world-streaming")},
		{TEXT("TempAssets"), TEXT("tools-pipeline")}, {TEXT("FactOwnership"), TEXT("narrative-systems")}};
	const FDateTime Now(2026, 12, 11, 12, 0, 0);
	FTNWKLintExceptionPolicy Policy;
	TArray<FString> Errors;
	TestTrue(TEXT("A current owner-approved exact package is valid for fourteen days"),
		FTNWKLintExceptionPolicy::Parse(*ExceptionFixture(), Owners, Now, Policy, Errors));
	TestEqual(TEXT("The policy retains one approval"), Policy.Num(), 1);
	for (const TPair<FString, FString>& Alteration : TArray<TPair<FString, FString>>{
		{TEXT("owner"), TEXT("wrong-department")}, {TEXT("approvedBy"), TEXT("   ")},
		{TEXT("asset"), TEXT("/Game/*")}, {TEXT("asset"), TEXT("/Game//Fixture")},
		{TEXT("createdOn"), TEXT("2026-12-12")}, {TEXT("createdOn"), TEXT("2026-02-31")},
		{TEXT("expiresOn"), TEXT("2026-12-11")}, {TEXT("expiresOn"), TEXT("2026-12-16")}})
	{
		TSharedRef<FJsonObject> Document = ExceptionFixture();
		Document->GetArrayField(TEXT("exceptions"))[0]->AsObject()->SetStringField(Alteration.Key, Alteration.Value);
		TestFalse(*FString::Printf(TEXT("Reject %s = %s"), *Alteration.Key, *Alteration.Value),
			FTNWKLintExceptionPolicy::Parse(*Document, Owners, Now, Policy, Errors));
		TestEqual(TEXT("An invalid policy exposes no partially accepted approvals"), Policy.Num(), 0);
	}
	TestFalse(TEXT("An approval expires at midnight UTC on its expiry date"),
		FTNWKLintExceptionPolicy::Parse(*ExceptionFixture(), Owners, FDateTime(2026, 12, 15), Policy, Errors));
	TestFalse(TEXT("Temporary Shipping assets cannot be waived"),
		FTNWKLintExceptionPolicy::Parse(*ExceptionFixture(TEXT("TempAssets"), TEXT("tools-pipeline")), Owners, Now, Policy, Errors));
	TestFalse(TEXT("Fact ownership cannot be waived"),
		FTNWKLintExceptionPolicy::Parse(*ExceptionFixture(TEXT("FactOwnership"), TEXT("narrative-systems")), Owners, Now, Policy, Errors));
	TSharedRef<FJsonObject> Duplicate = ExceptionFixture();
	const TSharedPtr<FJsonValue> Entry = Duplicate->GetArrayField(TEXT("exceptions"))[0];
	Duplicate->SetArrayField(TEXT("exceptions"), {Entry, Entry});
	TestFalse(TEXT("Duplicate rule and package approvals fail"), FTNWKLintExceptionPolicy::Parse(*Duplicate, Owners, Now, Policy, Errors));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKLintExceptionsApplyTest, "TNWK.Lint.Exceptions.Application",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTNWKLintExceptionsApplyTest::RunTest(const FString& Parameters)
{
	FTNWKLintExceptionPolicy Policy;
	TArray<FString> Errors;
	if (!TestTrue(TEXT("The fixture approval validates"), FTNWKLintExceptionPolicy::Parse(*ExceptionFixture(),
		{{TEXT("MeshLods"), TEXT("world-streaming")}}, FDateTime(2026, 12, 11), Policy, Errors)))
	{
		return false;
	}
	FTNWKLintFinding Finding;
	Finding.RuleId = TEXT("MeshLods");
	Finding.Owner = TEXT("world-streaming");
	Finding.Asset = TEXT("/Game/Props/Fixture");
	Finding.Chain = {TEXT("/Game/Maps/Root"), Finding.Asset};
	TArray<FTNWKLintFinding> Findings = {Finding};
	Finding.Asset = TEXT("/Game/Props/Other");
	Findings.Add(Finding);
	Finding.Asset = TEXT("/Game/Props/fixture");
	Findings.Add(Finding);
	Finding.Asset = TEXT("/Game/Props/Fixture");
	Finding.Owner = TEXT("wrong-department");
	Findings.Add(Finding);
	TArray<FTNWKLintSuppressedFinding> Suppressed;
	Policy.Apply(Findings, Suppressed);
	TestEqual(TEXT("Only the exact rule, owner and case-sensitive package matches"), Suppressed.Num(), 1);
	TestEqual(TEXT("Other findings still fail"), Findings.Num(), 3);
	if (Suppressed.Num() == 1)
	{
		TestEqual(TEXT("The original reference chain remains auditable"), Suppressed[0].Finding.Chain.Num(), 2);
		TestEqual(TEXT("The report retains who approved the exception"), Suppressed[0].Approval.ApprovedBy, FString(TEXT("fixture-owner")));
		TestEqual(TEXT("The report retains its expiry"), Suppressed[0].Approval.ExpiresOn, FString(TEXT("2026-12-15")));
	}
	return true;
}
#endif
