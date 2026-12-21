#include "TNWKTempAssetsRule.h"

#include "Misc/PackageName.h"

void UTNWKTempAssetsRule::Evaluate(const FTNWKLintContext& Context, TArray<FTNWKLintFinding>& Findings) const
{
	if (!Context.bShipping)
	{
		return;
	}

	TArray<TArray<FName>> Queue;
	for (FName Root : Context.Roots)
	{
		Queue.Add({Root});
	}
	TSet<FName> Visited;
	for (int32 Index = 0; Index < Queue.Num(); ++Index)
	{
		const TArray<FName> Chain = Queue[Index];
		const FName Package = Chain.Last();
		if (Visited.Contains(Package))
		{
			continue;
		}
		Visited.Add(Package);
		if (FPackageName::GetShortName(Package).StartsWith(TEXT("TEMP_")))
		{
			FTNWKLintFinding& Finding = Findings.AddDefaulted_GetRef();
			Finding.RuleId = RuleId();
			Finding.Owner = Owner();
			Finding.Asset = Package.ToString();
			Finding.Message = TEXT("A Shipping root references temporary content.");
			Finding.Fix = Fix();
			for (FName Member : Chain)
			{
				Finding.Chain.Add(Member.ToString());
			}
		}
		if (const TArray<FName>* Dependencies = Context.Dependencies.Find(Package))
		{
			for (FName Dependency : *Dependencies)
			{
				if (!Visited.Contains(Dependency))
				{
					TArray<FName> Next = Chain;
					Next.Add(Dependency);
					Queue.Add(MoveTemp(Next));
				}
			}
		}
	}
}
