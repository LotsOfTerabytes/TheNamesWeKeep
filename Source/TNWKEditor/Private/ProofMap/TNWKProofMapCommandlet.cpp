#include "ProofMap/TNWKProofMapCommandlet.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "DataLayer/DataLayerEditorSubsystem.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Editor.h"
#include "FileHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextRenderActor.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "Materials/MaterialParameterCollection.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "ProofMap/TNWKProofMapLayout.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/Package.h"
#include "WorldPartition/DataLayer/DataLayerAsset.h"
#include "WorldPartition/DataLayer/DataLayerInstance.h"
#include "WorldPartition/DataLayer/WorldDataLayers.h"
#include "WorldState/TNWKSpanLayerCatalogue.h"
#include "WorldState/TNWKWorldLayerTags.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKProofMap, Log, All);

namespace TNWKProofMap
{
    const TCHAR* const MapPackage = TEXT("/Game/Maps/Proof/L_ProofMercy");
    const TCHAR* const DataLayerFolder = TEXT("/Game/Maps/Proof/DataLayers");
    const TCHAR* const CataloguePackage = TEXT("/Game/Maps/Proof/DA_SpanLayerCatalogue");
    const TCHAR* const CollectionPackage = TEXT("/Game/Rendering/Atmosphere/MPC_World");
    const TCHAR* const GoldenFixture = TEXT("world-state/fixtures/layers-golden.json");
    const FName GeneratedTag(TEXT("TNWKProofGenerated"));
    const TCHAR* const ExternalFolders[] = { TEXT("__ExternalActors__"), TEXT("__ExternalObjects__") };

    // Soft class paths, so this editor module does not link the game modules.
    const TCHAR* const GameModeClassPath = TEXT("/Script/TNWKGame.TNWKProofGameMode");
    const TCHAR* const HorseClassPath = TEXT("/Script/TNWKHorses.TNWKHorse");
    const TCHAR* const InteractableClassPath = TEXT("/Script/TNWKAnimation.TNWKInteractableComponent");

    // ---------------------------------------------------------------------------------------------------------------
    // The catalogue, read from the golden fixture (generated from the architecture section 2 catalogue by tools/layer-golden.js)
    // ---------------------------------------------------------------------------------------------------------------
    struct FCatalogueSource
    {
        TArray<FName> MissionOrder;
        TArray<FTNWKSpanLayerRow> Rows;
    };

    bool JsonScalarToName(const TSharedPtr<FJsonValue>& Value, FName& OutName)
    {
        if (!Value.IsValid() || Value->IsNull())
        {
            return false;
        }
        switch (Value->Type)
        {
        case EJson::String:
            OutName = FName(*Value->AsString());
            return true;
        case EJson::Boolean:
            OutName = FName(Value->AsBool() ? TEXT("true") : TEXT("false"));
            return true;
        case EJson::Number:
        {
            const double Number = Value->AsNumber();
            OutName = FName(*(Number == FMath::RoundToDouble(Number)
                ? FString::Printf(TEXT("%lld"), static_cast<int64>(Number))
                : FString::SanitizeFloat(Number)));
            return true;
        }
        default:
            return false;
        }
    }

    bool ParsePredicate(const TSharedPtr<FJsonObject>& Node, bool bNegate, TArray<FTNWKLayerPredicateTerm>& OutTerms, FString& OutError)
    {
        if (!Node.IsValid())
        {
            OutError = TEXT("predicate is not an object");
            return false;
        }
        const TArray<TSharedPtr<FJsonValue>>* AllOf = nullptr;
        if (Node->TryGetArrayField(TEXT("all"), AllOf))
        {
            if (bNegate)
            {
                OutError = TEXT("'not' over 'all' is outside the M1 layer predicate form");
                return false;
            }
            for (const TSharedPtr<FJsonValue>& Item : *AllOf)
            {
                const TSharedPtr<FJsonObject>* Child = nullptr;
                if (!Item.IsValid() || !Item->TryGetObject(Child) || !ParsePredicate(*Child, false, OutTerms, OutError))
                {
                    if (OutError.IsEmpty())
                    {
                        OutError = TEXT("'all' holds a non-object");
                    }
                    return false;
                }
            }
            return true;
        }
        const TSharedPtr<FJsonObject>* Negated = nullptr;
        if (Node->TryGetObjectField(TEXT("not"), Negated))
        {
            return ParsePredicate(*Negated, !bNegate, OutTerms, OutError);
        }
        FString Key;
        if (Node->TryGetStringField(TEXT("flag"), Key))
        {
            FTNWKLayerPredicateTerm Term;
            Term.Op = bNegate ? ETNWKLayerPredicateOp::FlagNotEquals : ETNWKLayerPredicateOp::FlagEquals;
            Term.Key = FName(*Key);
            if (!JsonScalarToName(Node->TryGetField(TEXT("eq")), Term.Value))
            {
                OutError = FString::Printf(TEXT("flag '%s' predicate has no 'eq'"), *Key);
                return false;
            }
            OutTerms.Add(Term);
            return true;
        }
        if (Node->TryGetStringField(TEXT("fact"), Key))
        {
            FTNWKLayerPredicateTerm Term;
            Term.Op = bNegate ? ETNWKLayerPredicateOp::FactIsNot : ETNWKLayerPredicateOp::FactIs;
            Term.Key = FName(*Key);
            JsonScalarToName(Node->TryGetField(TEXT("eq")), Term.Value);
            OutTerms.Add(Term);
            return true;
        }
        OutError = TEXT("unsupported predicate");
        return false;
    }

    bool LoadCatalogueSource(FCatalogueSource& Out)
    {
        const FString Path = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), GoldenFixture));
        FString Text;
        TSharedPtr<FJsonObject> Root;
        if (!FFileHelper::LoadFileToString(Text, *Path))
        {
            UE_LOG(LogTNWKProofMap, Error, TEXT("Cannot read %s. Generate it with: node tools/layer-golden.js"), *Path);
            return false;
        }
        const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
        if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
        {
            UE_LOG(LogTNWKProofMap, Error, TEXT("%s is not valid JSON."), *Path);
            return false;
        }

        const TSharedPtr<FJsonObject>* Positions = nullptr;
        int32 EndOrdinal = 0;
        const TArray<TSharedPtr<FJsonValue>>* GoldenRows = nullptr;
        const TArray<TSharedPtr<FJsonValue>>* Catalogue = nullptr;
        if (!Root->TryGetObjectField(TEXT("positions"), Positions) || !(*Positions)->TryGetNumberField(TEXT("END"), EndOrdinal)
            || EndOrdinal <= 0 || EndOrdinal % 2 != 0 || !Root->TryGetArrayField(TEXT("rows"), GoldenRows)
            || !Root->TryGetArrayField(TEXT("catalogue"), Catalogue))
        {
            UE_LOG(LogTNWKProofMap, Error, TEXT("%s lacks positions.END, rows or catalogue."), *Path);
            return false;
        }

        // Mission order: the label of each running position (even ordinal) is its mission ID.
        Out.MissionOrder.SetNum(EndOrdinal / 2);
        for (const TSharedPtr<FJsonValue>& RowValue : *GoldenRows)
        {
            const TSharedPtr<FJsonObject> Row = RowValue.IsValid() ? RowValue->AsObject() : TSharedPtr<FJsonObject>();
            int32 Index = INDEX_NONE;
            FString Label;
            if (Row.IsValid() && Row->TryGetNumberField(TEXT("index"), Index) && Row->TryGetStringField(TEXT("position"), Label)
                && Index >= 0 && Index < EndOrdinal && Index % 2 == 0)
            {
                Out.MissionOrder[Index / 2] = FName(*Label);
            }
        }
        for (const FName& Mission : Out.MissionOrder)
        {
            if (Mission.IsNone())
            {
                UE_LOG(LogTNWKProofMap, Error, TEXT("%s does not name every required mission."), *Path);
                return false;
            }
        }

        for (const TSharedPtr<FJsonValue>& EntryValue : *Catalogue)
        {
            const TSharedPtr<FJsonObject> Entry = EntryValue.IsValid() ? EntryValue->AsObject() : TSharedPtr<FJsonObject>();
            FString Name;
            FString Group;
            FTNWKSpanLayerRow Row;
            if (!Entry.IsValid() || !Entry->TryGetStringField(TEXT("name"), Name) || !Entry->TryGetStringField(TEXT("group"), Group)
                || !Entry->TryGetStringField(TEXT("from"), Row.FromText) || !Entry->TryGetStringField(TEXT("to"), Row.ToText))
            {
                UE_LOG(LogTNWKProofMap, Error, TEXT("A catalogue entry in %s is missing name, group, from or to."), *Path);
                return false;
            }
            Row.Name = FName(*Name);
            Row.Group = TNWKWorldTags::FindLayerGroup(Group);
            const TSharedPtr<FJsonObject>* Predicate = nullptr;
            if (Entry->TryGetObjectField(TEXT("predicate"), Predicate))
            {
                FString Error;
                if (!ParsePredicate(*Predicate, false, Row.Predicate.AllOf, Error))
                {
                    UE_LOG(LogTNWKProofMap, Error, TEXT("%s: %s"), *Name, *Error);
                    return false;
                }
            }
            Out.Rows.Add(MoveTemp(Row));
        }
        return true;
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Assets: replaced in place so their identity (and every reference to them) survives a rerun
    // ---------------------------------------------------------------------------------------------------------------
    template <typename T>
    T* FindOrCreateAsset(const FString& PackageName, TArray<UPackage*>& OutPackages)
    {
        const FString AssetName = FPackageName::GetLongPackageAssetName(PackageName);
        UPackage* Package = FindPackage(nullptr, *PackageName);
        if (!Package && FPackageName::DoesPackageExist(PackageName))
        {
            Package = LoadPackage(nullptr, *PackageName, LOAD_None);
        }
        if (!Package)
        {
            Package = CreatePackage(*PackageName);
        }

        UObject* Existing = FindObject<UObject>(Package, *AssetName);
        T* Asset = Cast<T>(Existing);
        if (Existing && !Asset)
        {
            UE_LOG(LogTNWKProofMap, Error, TEXT("%s holds a %s, not a %s; move it away and rerun."),
                *PackageName, *Existing->GetClass()->GetName(), *T::StaticClass()->GetName());
            return nullptr;
        }
        if (!Asset)
        {
            Asset = NewObject<T>(Package, FName(*AssetName), RF_Public | RF_Standalone | RF_Transactional);
            FAssetRegistryModule::AssetCreated(Asset);
        }
        Asset->Modify();
        Package->MarkPackageDirty();
        OutPackages.AddUnique(Package);
        return Asset;
    }

    /**
     * MPC_World: the ten parameters US-REN-01's writer expects (TNWKWorldParameters::GetName), defaults from its state.
     * rendering-lighting owns the asset (tools/generate-world-parameter-collection.py), and Git LFS keeps it read-only
     * until it is locked, so a complete one is used as it is. It is built here only when missing or incomplete.
     */
    bool BuildWorldParameterCollection(TArray<UPackage*>& OutPackages)
    {
        struct FScalar
        {
            const TCHAR* Name;
            float Default;
        };
        const FScalar Scalars[] = {
            { TEXT("Wetness"), 0.f }, { TEXT("SnowAmount"), 0.f }, { TEXT("SnowLine"), 3200.f },
            { TEXT("WindStrength"), 0.f }, { TEXT("Temperature"), 15.f }, { TEXT("FoliageSeason"), 0.f },
            { TEXT("AspenGold"), 0.f }, { TEXT("DustAmount"), 0.f }, { TEXT("FireGlow"), 0.f }
        };

        const UMaterialParameterCollection* Existing = FPackageName::DoesPackageExist(CollectionPackage)
            ? LoadObject<UMaterialParameterCollection>(nullptr, *FString::Printf(TEXT("%s.MPC_World"), CollectionPackage)) : nullptr;
        if (Existing && Existing->GetVectorParameterByName(FName(TEXT("WindDir"))))
        {
            bool bComplete = true;
            for (const FScalar& Scalar : Scalars)
            {
                bComplete &= Existing->GetScalarParameterByName(FName(Scalar.Name)) != nullptr;
            }
            if (bComplete)
            {
                UE_LOG(LogTNWKProofMap, Display, TEXT("%s already has all ten parameters; using it as it is."), CollectionPackage);
                return true;
            }
        }

        UMaterialParameterCollection* Collection = FindOrCreateAsset<UMaterialParameterCollection>(CollectionPackage, OutPackages);
        if (!Collection)
        {
            return false;
        }

        // Keep each existing parameter's ID so materials that read it stay bound.
        TArray<FCollectionScalarParameter> NewScalars;
        for (const FScalar& Scalar : Scalars)
        {
            FCollectionScalarParameter Parameter;
            if (const FCollectionScalarParameter* Old = Collection->ScalarParameters.FindByPredicate(
                    [&Scalar](const FCollectionScalarParameter& P) { return P.ParameterName == FName(Scalar.Name); }))
            {
                Parameter = *Old;
            }
            Parameter.ParameterName = FName(Scalar.Name);
            Parameter.DefaultValue = Scalar.Default;
            NewScalars.Add(Parameter);
        }

        FCollectionVectorParameter Wind;
        if (const FCollectionVectorParameter* Old = Collection->VectorParameters.FindByPredicate(
                [](const FCollectionVectorParameter& P) { return P.ParameterName == FName(TEXT("WindDir")); }))
        {
            Wind = *Old;
        }
        Wind.ParameterName = FName(TEXT("WindDir"));
        Wind.DefaultValue = FLinearColor(1.f, 0.f, 0.f, 0.f); // X, Y unit direction; Z, W zero

        Collection->ScalarParameters = MoveTemp(NewScalars);
        Collection->VectorParameters.Reset();
        Collection->VectorParameters.Add(Wind);
        Collection->PostEditChange();
        return true;
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Map helpers
    // ---------------------------------------------------------------------------------------------------------------
    /** /Game/Maps/Proof/L_ProofMercy to /Game/<Folder>/Maps/Proof/L_ProofMercy. */
    FString ExternalPath(const TCHAR* Folder)
    {
        FString Path(MapPackage);
        const FString Mount(TEXT("/Game/"));
        return Mount + Folder + TEXT("/") + Path.RightChop(Mount.Len());
    }

    /** Deletes the previous map file and its external actor and object packages, and tells the asset registry. */
    bool DeletePreviousMap()
    {
        if (FindPackage(nullptr, MapPackage))
        {
            UE_LOG(LogTNWKProofMap, Error, TEXT("%s is already loaded; run the commandlet on its own."), MapPackage);
            return false;
        }

        TArray<FString> Deleted;
        IFileManager& Files = IFileManager::Get();
        const FString MapFile = FPackageName::LongPackageNameToFilename(MapPackage, FPackageName::GetMapPackageExtension());
        if (Files.FileExists(*MapFile))
        {
            Deleted.Add(MapFile);
        }
        for (const TCHAR* Folder : ExternalFolders)
        {
            const FString Directory = FPackageName::LongPackageNameToFilename(ExternalPath(Folder));
            TArray<FString> Found;
            Files.FindFilesRecursive(Found, *Directory, TEXT("*.uasset"), true, false);
            Deleted.Append(Found);
        }

        for (const FString& File : Deleted)
        {
            if (!Files.Delete(*File, false, true, true))
            {
                UE_LOG(LogTNWKProofMap, Error, TEXT("Could not delete %s (is the editor open on it?)."), *File);
                return false;
            }
        }
        for (const TCHAR* Folder : ExternalFolders)
        {
            Files.DeleteDirectory(*FPackageName::LongPackageNameToFilename(ExternalPath(Folder)), false, true);
        }
        if (!Deleted.IsEmpty())
        {
            IAssetRegistry::GetChecked().ScanModifiedAssetFiles(Deleted);
            UE_LOG(LogTNWKProofMap, Display, TEXT("Deleted %d files of the previous map."), Deleted.Num());
        }
        return true;
    }

    UStaticMesh* ShapeMesh(ETNWKProofShape Shape)
    {
        switch (Shape)
        {
        case ETNWKProofShape::Cylinder:
            return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
        case ETNWKProofShape::Sphere:
            return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
        case ETNWKProofShape::Cone:
            return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
        case ETNWKProofShape::Cube:
        default:
            return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
        }
    }

    /** Common set-up for every generated actor: label, folder, tag, always loaded (not spatially streamed). */
    void PrepareActor(AActor* Actor, const FString& Label, const FString& Folder)
    {
        Actor->SetActorLabel(Label);
        Actor->SetFolderPath(FName(*Folder));
        Actor->Tags.AddUnique(GeneratedTag);
        Actor->SetIsSpatiallyLoaded(false);
    }

    AStaticMeshActor* SpawnBox(UWorld& World, const FTNWKProofBox& Box, const FString& Folder)
    {
        UStaticMesh* Mesh = ShapeMesh(Box.Shape);
        if (!Mesh)
        {
            UE_LOG(LogTNWKProofMap, Error, TEXT("Engine basic shape mesh missing."));
            return nullptr;
        }
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AStaticMeshActor* Actor = World.SpawnActor<AStaticMeshActor>(Box.Center, Box.Rotation, Params);
        if (!Actor)
        {
            return nullptr;
        }
        UStaticMeshComponent* Component = Actor->GetStaticMeshComponent();
        Component->SetMobility(EComponentMobility::Static);
        Component->SetStaticMesh(Mesh);
        Component->SetWorldScale3D(Box.Size / 100.0);
        // StaticMeshActor defaults to BlockAll, which blocks the Camera channel so the camera can pull in.
        PrepareActor(Actor, Box.Label, Folder);
        return Actor;
    }

    ATextRenderActor* SpawnLabel(UWorld& World, const FString& Text, const FVector& Location, const FColor& Color, const FString& Folder)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        // Text faces its local +X; yaw -90 turns it toward the player start, which looks north (+Y).
        ATextRenderActor* Actor = World.SpawnActor<ATextRenderActor>(Location, FRotator(0, -90, 0), Params);
        if (!Actor)
        {
            return nullptr;
        }
        UTextRenderComponent* TextRender = Actor->GetTextRender();
        TextRender->SetText(FText::FromString(Text));
        TextRender->SetHorizontalAlignment(EHTA_Center);
        TextRender->SetWorldSize(28.f);
        TextRender->SetTextRenderColor(Color);
        PrepareActor(Actor, FString::Printf(TEXT("Label_%s"), *Text), Folder);
        return Actor;
    }
}

UTNWKProofMapCommandlet::UTNWKProofMapCommandlet()
{
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
}

int32 UTNWKProofMapCommandlet::Main(const FString& Params)
{
    using namespace TNWKProofMap;

    if (!GEditor)
    {
        UE_LOG(LogTNWKProofMap, Error, TEXT("Run with UnrealEditor-Cmd: the commandlet needs the editor engine."));
        return 1;
    }

    // ---- 1. Catalogue source ----
    FCatalogueSource Source;
    if (!LoadCatalogueSource(Source))
    {
        return 1;
    }
    const TArray<FTNWKProofLayerDressing> Dressing = TNWKProofMapLayout::BuildLayerDressing();
    for (const FTNWKSpanLayerRow& Row : Source.Rows)
    {
        const bool bMercy = Row.Name.ToString().StartsWith(TEXT("L_Mercy_"), ESearchCase::CaseSensitive);
        if (bMercy && !Dressing.ContainsByPredicate([&Row](const FTNWKProofLayerDressing& D) { return D.LayerName == Row.Name; }))
        {
            UE_LOG(LogTNWKProofMap, Warning, TEXT("%s is in the catalogue but has no grey-box dressing; its Data Layer will hold only a label."),
                *Row.Name.ToString());
        }
    }

    // ---- 2. Remove the previous map ----
    if (!DeletePreviousMap())
    {
        return 1;
    }

    // ---- 3. Assets: MPC_World, one runtime Data Layer per L_Mercy_* row, the catalogue ----
    TArray<UPackage*> AssetPackages;
    if (!BuildWorldParameterCollection(AssetPackages))
    {
        return 1;
    }

    TMap<FName, UDataLayerAsset*> LayerAssets;
    for (const FTNWKSpanLayerRow& Row : Source.Rows)
    {
        if (!Row.Name.ToString().StartsWith(TEXT("L_Mercy_"), ESearchCase::CaseSensitive))
        {
            continue;
        }
        UDataLayerAsset* Asset = FindOrCreateAsset<UDataLayerAsset>(FString(DataLayerFolder) / Row.Name.ToString(), AssetPackages);
        if (!Asset)
        {
            return 1;
        }
        Asset->SetType(EDataLayerType::Runtime);
        if (const FTNWKProofLayerDressing* D = Dressing.FindByPredicate([&Row](const FTNWKProofLayerDressing& X) { return X.LayerName == Row.Name; }))
        {
            Asset->SetDebugColor(D->DebugColor);
        }
        LayerAssets.Add(Row.Name, Asset);
    }

    UTNWKSpanLayerCatalogue* Catalogue = FindOrCreateAsset<UTNWKSpanLayerCatalogue>(CataloguePackage, AssetPackages);
    if (!Catalogue)
    {
        return 1;
    }
    Catalogue->RequiredMissionOrder = Source.MissionOrder;
    Catalogue->Rows = Source.Rows;
    for (FTNWKSpanLayerRow& Row : Catalogue->Rows)
    {
        UDataLayerAsset* const* Asset = LayerAssets.Find(Row.Name);
        Row.Layer = Asset ? TSoftObjectPtr<UDataLayerAsset>(*Asset) : TSoftObjectPtr<UDataLayerAsset>();
    }
    TArray<FString> CatalogueErrors;
    if (!Catalogue->Rebuild(&CatalogueErrors))
    {
        for (const FString& Error : CatalogueErrors)
        {
            UE_LOG(LogTNWKProofMap, Error, TEXT("Catalogue: %s"), *Error);
        }
        return 1;
    }

    if (!UEditorLoadingAndSavingUtils::SavePackages(AssetPackages, false))
    {
        UE_LOG(LogTNWKProofMap, Error, TEXT("Could not save the generated assets."));
        return 1;
    }

    // ---- 4. A new World Partition map, saved once so actors get their final external packages ----
    UWorld* World = GEditor->NewMap(true);
    if (!World || !UEditorLoadingAndSavingUtils::SaveMap(World, MapPackage))
    {
        UE_LOG(LogTNWKProofMap, Error, TEXT("Could not create and save %s."), MapPackage);
        return 1;
    }
    World = GEditor->GetEditorWorldContext().World();
    AWorldDataLayers* WorldDataLayers = World ? World->GetWorldDataLayers() : nullptr;
    UDataLayerEditorSubsystem* DataLayers = UDataLayerEditorSubsystem::Get();
    if (!World || !World->GetWorldPartition() || !WorldDataLayers || !DataLayers)
    {
        UE_LOG(LogTNWKProofMap, Error, TEXT("%s is not a World Partition map with Data Layers."), MapPackage);
        return 1;
    }

    // World settings: the proof game mode, nothing else (no lighting of the map's own).
    if (UClass* GameMode = LoadClass<AGameModeBase>(nullptr, GameModeClassPath))
    {
        World->GetWorldSettings()->Modify();
        World->GetWorldSettings()->DefaultGameMode = GameMode;
    }
    else
    {
        UE_LOG(LogTNWKProofMap, Warning, TEXT("%s not found; set GameMode Override by hand."), GameModeClassPath);
    }

    // ---- 5. Base: ground, player start, permanent shells, horse, interactable ----
    const FString BaseFolder(TEXT("Proof/Base"));
    SpawnBox(*World, TNWKProofMapLayout::Box(TEXT("Ground"), FVector(0, 0, -50), FVector(10000, 10000, 100)), BaseFolder);
    for (const FTNWKProofBox& Box : TNWKProofMapLayout::BuildBase())
    {
        SpawnBox(*World, Box, BaseFolder);
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if (APlayerStart* Start = World->SpawnActor<APlayerStart>(FVector(0, -1800, 100), FRotator(0, 90, 0), SpawnParams))
    {
        PrepareActor(Start, TEXT("PlayerStart"), BaseFolder);
    }

    if (UClass* HorseClass = LoadClass<APawn>(nullptr, HorseClassPath))
    {
        const FTransform HorseTransform(FRotator(0, 90, 0), FVector(400, -1600, 110));
        if (AActor* Horse = World->SpawnActor(HorseClass, &HorseTransform, SpawnParams))
        {
            PrepareActor(Horse, TEXT("Horse"), BaseFolder);
        }
    }
    else
    {
        UE_LOG(LogTNWKProofMap, Warning, TEXT("%s not found; no horse placed."), HorseClassPath);
    }

    if (AStaticMeshActor* Table = SpawnBox(*World, TNWKProofMapLayout::Box(TEXT("InteractableTable"), FVector(-400, -1400, 37.5), FVector(150, 80, 75)), BaseFolder))
    {
        if (UClass* InteractableClass = LoadClass<USceneComponent>(nullptr, InteractableClassPath))
        {
            USceneComponent* Interactable = NewObject<USceneComponent>(Table, InteractableClass, TEXT("Interactable"), RF_Transactional);
            Interactable->SetupAttachment(Table->GetRootComponent());
            Table->AddInstanceComponent(Interactable);
            Interactable->RegisterComponent();
            UE_LOG(LogTNWKProofMap, Display,
                TEXT("Placed an interactable table without a Definition: make a TNWKInteractableDefinition (and DA_VerbTable) and set it."));
        }
        else
        {
            UE_LOG(LogTNWKProofMap, Warning, TEXT("%s not found; the table has no interactable component."), InteractableClassPath);
        }
    }
    SpawnLabel(*World, TEXT("L_ProofMercy base (always loaded)"), FVector(0, -900, 330), FColor::White, BaseFolder);

    // ---- 6. One Data Layer instance per L_Mercy_* layer, its grey boxes and its label ----
    int32 LabelSlot = 0;
    for (const FTNWKSpanLayerRow& Row : Catalogue->Rows)
    {
        UDataLayerAsset* const* Asset = LayerAssets.Find(Row.Name);
        if (!Asset)
        {
            continue;
        }
        FDataLayerCreationParameters Creation;
        Creation.DataLayerAsset = *Asset;
        Creation.WorldDataLayers = WorldDataLayers;
        UDataLayerInstance* Instance = DataLayers->CreateDataLayerInstance(Creation);
        if (!Instance)
        {
            UE_LOG(LogTNWKProofMap, Error, TEXT("Could not create the Data Layer instance for %s."), *Row.Name.ToString());
            return 1;
        }

        const FString Folder = FString(TEXT("Proof/")) + Row.Name.ToString();
        const FTNWKProofLayerDressing* Layer = Dressing.FindByPredicate([&Row](const FTNWKProofLayerDressing& D) { return D.LayerName == Row.Name; });
        const FColor Color = Layer ? Layer->DebugColor : FColor::White;

        TArray<AActor*> Actors;
        if (Layer)
        {
            for (const FTNWKProofBox& Box : Layer->Boxes)
            {
                if (AActor* Actor = SpawnBox(*World, Box, Folder))
                {
                    Actors.Add(Actor);
                }
            }
        }
        // A row of labels north of the start: whichever labels show are the active span layers.
        const FVector LabelLocation(-1500 + 300 * LabelSlot, -800, 230 + 40 * (LabelSlot % 2));
        if (AActor* Label = SpawnLabel(*World, Row.Name.ToString(), LabelLocation, Color, Folder))
        {
            Actors.Add(Label);
        }
        ++LabelSlot;

        for (AActor* Actor : Actors)
        {
            if (!DataLayers->AddActorToDataLayer(Actor, Instance))
            {
                UE_LOG(LogTNWKProofMap, Error, TEXT("Could not add %s to %s."), *Actor->GetActorLabel(), *Row.Name.ToString());
                return 1;
            }
        }
        UE_LOG(LogTNWKProofMap, Display, TEXT("%s: %d actors."), *Row.Name.ToString(), Actors.Num());
    }

    // ---- 7. Save the map, its external actors and the world's Data Layer instances ----
    if (!UEditorLoadingAndSavingUtils::SaveMap(World, MapPackage) || !UEditorLoadingAndSavingUtils::SaveDirtyPackages(true, true))
    {
        UE_LOG(LogTNWKProofMap, Error, TEXT("Could not save %s and its external packages."), MapPackage);
        return 1;
    }

    UE_LOG(LogTNWKProofMap, Display,
        TEXT("Generated %s with %d span-layer Data Layers, %s and %s. Point the World State Director at the catalogue: ")
        TEXT("[/Script/TNWKWorld.WorldStateDirector] CatalogueAsset=%s.DA_SpanLayerCatalogue"),
        MapPackage, LayerAssets.Num(), CataloguePackage, CollectionPackage, CataloguePackage);
    return 0;
}
