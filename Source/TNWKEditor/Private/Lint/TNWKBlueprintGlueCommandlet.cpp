#include "TNWKBlueprintGlueCommandlet.h"

#include "AssetRegistry/ARFilter.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "EdGraph/EdGraph.h"
#include "Engine/Blueprint.h"
#include "Engine/Level.h"
#include "Engine/LevelScriptBlueprint.h"
#include "Engine/World.h"
#include "K2Node_ForEachElementInEnum.h"
#include "K2Node_MacroInstance.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace
{
	constexpr int32 MaxFunctionNodes = 40;

	bool IsStandardLoopMacro(const UEdGraph* Graph)
	{
		if (!Graph || Graph->GetOutermost()->GetFName() != FName(TEXT("/Engine/EditorBlueprintResources/StandardMacros")))
		{
			return false;
		}

		static const TSet<FName> Names = {
			TEXT("ForLoop"), TEXT("ForLoopWithBreak"), TEXT("ForEachLoop"),
			TEXT("ForEachLoopWithBreak"), TEXT("ReverseForEachLoop"), TEXT("WhileLoop")
		};
		return Names.Contains(Graph->GetFName());
	}

	TArray<FString> FindGlueViolations(const UBlueprint& Blueprint)
	{
		TArray<FString> Violations;
		TArray<UEdGraph*> Graphs;
		Blueprint.GetAllGraphs(Graphs);

		for (const UEdGraph* Graph : Graphs)
		{
			if (!Graph)
			{
				continue;
			}
			if (Blueprint.FunctionGraphs.Contains(Graph))
			{
				TArray<UEdGraph*> Children;
				Graph->GetAllChildrenGraphs(Children);
				TSet<const UEdGraph*> Counted;
				Counted.Add(Graph);
				int32 NodeCount = Graph->Nodes.Num();
				for (const UEdGraph* Child : Children)
				{
					if (Child && !Counted.Contains(Child))
					{
						NodeCount += Child->Nodes.Num();
						Counted.Add(Child);
					}
				}
				if (NodeCount > MaxFunctionNodes)
				{
					Violations.Add(FString::Printf(
						TEXT("Function %s has %d nodes (limit %d). Move game logic to C++ and keep the function for wiring."),
						*Graph->GetName(), NodeCount, MaxFunctionNodes));
				}
			}
			for (const UEdGraphNode* Node : Graph->Nodes)
			{
				const UK2Node_MacroInstance* Macro = Cast<UK2Node_MacroInstance>(Node);
				const UEdGraph* MacroGraph = Macro ? Macro->GetMacroGraph() : nullptr;
				if (IsStandardLoopMacro(MacroGraph))
				{
					Violations.Add(FString::Printf(TEXT("Graph %s uses %s. Move the loop to C++ and call it from Blueprint."),
						*Graph->GetName(), *MacroGraph->GetName()));
				}
				else if (Node && Node->IsA<UK2Node_ForEachElementInEnum>())
				{
					Violations.Add(FString::Printf(TEXT("Graph %s iterates an enum. Move the loop to C++ and call it from Blueprint."),
						*Graph->GetName()));
				}
			}
		}
		return Violations;
	}
}

UTNWKBlueprintGlueCommandlet::UTNWKBlueprintGlueCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

int32 UTNWKBlueprintGlueCommandlet::Main(const FString& Params)
{
	FString Root = TEXT("/Game");
	FParse::Value(*Params, TEXT("Root="), Root);
	if (Root != TEXT("/Game") &&
		(!Root.StartsWith(TEXT("/Game/")) || !FPackageName::IsValidLongPackageName(Root)))
	{
		UE_LOG(LogTemp, Error, TEXT("BlueprintGlue [engine-platform]: Root must be /Game or a child Content path."));
		return 2;
	}

	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	Registry.ScanPathsSynchronous({Root});
	FARFilter Filter;
	Filter.PackagePaths.Add(FName(*Root));
	Filter.ClassPaths.Add(UBlueprint::StaticClass()->GetClassPathName());
	Filter.ClassPaths.Add(UWorld::StaticClass()->GetClassPathName());
	Filter.bRecursivePaths = true;
	Filter.bRecursiveClasses = true;

	TArray<FAssetData> Assets;
	if (!Registry.GetAssets(Filter, Assets))
	{
		UE_LOG(LogTemp, Error, TEXT("BlueprintGlue [engine-platform]: could not enumerate Blueprint assets in %s."), *Root);
		return 2;
	}
	Assets.Sort([](const FAssetData& A, const FAssetData& B)
	{
		return A.PackageName.LexicalLess(B.PackageName);
	});

	int32 Failed = 0;
	int32 Inspected = 0;
	for (const FAssetData& Asset : Assets)
	{
		UObject* Loaded = Asset.GetAsset();
		if (!Loaded)
		{
			UE_LOG(LogTemp, Error, TEXT("BlueprintGlue [engine-platform] %s: asset could not be loaded. Check its dependencies."),
				*Asset.GetObjectPathString());
			++Failed;
			continue;
		}
		const UBlueprint* Blueprint = Cast<UBlueprint>(Loaded);
		if (UWorld* World = Cast<UWorld>(Loaded))
		{
			Blueprint = World->PersistentLevel ? World->PersistentLevel->GetLevelScriptBlueprint(true) : nullptr;
		}
		if (Blueprint)
		{
			++Inspected;
			for (const FString& Violation : FindGlueViolations(*Blueprint))
			{
				UE_LOG(LogTemp, Error, TEXT("BlueprintGlue [engine-platform] %s: %s"),
					*Asset.GetObjectPathString(), *Violation);
				++Failed;
			}
		}
	}

	UE_LOG(LogTemp, Display, TEXT("BlueprintGlue [engine-platform]: inspected %d Blueprints, %d violations."),
		Inspected, Failed);
	return Failed ? 1 : 0;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKBlueprintGlueTest, "TNWK.Editor.BlueprintGlue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTNWKBlueprintGlueTest::RunTest(const FString& Parameters)
{
	UBlueprint* Blueprint = NewObject<UBlueprint>();
	UEdGraph* FunctionGraph = NewObject<UEdGraph>(Blueprint, TEXT("Function"));
	Blueprint->FunctionGraphs.Add(FunctionGraph);
	for (int32 Index = 0; Index < MaxFunctionNodes; ++Index)
	{
		FunctionGraph->Nodes.Add(NewObject<UEdGraphNode>(FunctionGraph));
	}
	TestEqual(TEXT("Forty nodes pass"), FindGlueViolations(*Blueprint).Num(), 0);
	FunctionGraph->Nodes.Add(NewObject<UEdGraphNode>(FunctionGraph));
	TestEqual(TEXT("Forty-one nodes fail"), FindGlueViolations(*Blueprint).Num(), 1);
	FunctionGraph->Nodes.Pop();
	UEdGraph* CollapsedGraph = NewObject<UEdGraph>(FunctionGraph, TEXT("Collapsed"));
	FunctionGraph->SubGraphs.Add(CollapsedGraph);
	CollapsedGraph->Nodes.Add(NewObject<UEdGraphNode>(CollapsedGraph));
	TestEqual(TEXT("Nested function nodes count towards the limit"), FindGlueViolations(*Blueprint).Num(), 1);
	FunctionGraph->SubGraphs.Reset();

	UBlueprint* StandardMacros = LoadObject<UBlueprint>(nullptr,
		TEXT("/Engine/EditorBlueprintResources/StandardMacros.StandardMacros"));
	if (!TestNotNull(TEXT("Standard Blueprint macros"), StandardMacros))
	{
		return false;
	}
	const TObjectPtr<UEdGraph>* LoopGraph = StandardMacros->MacroGraphs.FindByPredicate([](const UEdGraph* Graph)
	{
		return Graph && Graph->GetName() == TEXT("ForLoop");
	});
	if (!TestTrue(TEXT("Engine ForLoop graph exists"), LoopGraph != nullptr))
	{
		return false;
	}

	UK2Node_MacroInstance* Loop = NewObject<UK2Node_MacroInstance>(FunctionGraph);
	Loop->SetMacroGraph(LoopGraph->Get());
	FunctionGraph->Nodes[0] = Loop;
	TestEqual(TEXT("A standard loop fails independently of node count"), FindGlueViolations(*Blueprint).Num(), 1);
	FunctionGraph->Nodes[0] = NewObject<UK2Node_ForEachElementInEnum>(FunctionGraph);
	TestEqual(TEXT("Enum iteration fails independently of node count"), FindGlueViolations(*Blueprint).Num(), 1);
	return true;
}
#endif
