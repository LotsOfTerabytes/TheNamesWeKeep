#include "Bootstrap/TNWKGenerateBootstrapMapCommandlet.h"

#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKBootstrapMap, Log, All);

int32 UTNWKGenerateBootstrapMapCommandlet::Main(const FString& Params)
{
    const FString PackageName = TEXT("/Game/Maps/L_Bootstrap");
    const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetMapPackageExtension());

    if (IFileManager::Get().FileExists(*Filename))
    {
        UE_LOG(LogTNWKBootstrapMap, Display, TEXT("Bootstrap map already exists at %s"), *Filename);
        return 0;
    }

    if (!IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true))
    {
        UE_LOG(LogTNWKBootstrapMap, Error, TEXT("Could not create bootstrap map directory for %s"), *Filename);
        return 1;
    }

    UPackage* Package = CreatePackage(*PackageName);
    const UWorld::InitializationValues WorldInit = UWorld::InitializationValues()
        .CreatePhysicsScene(false)
        .CreateNavigation(false)
        .CreateAISystem(false)
        .CreateWorldPartition(false);

    UWorld* World = UWorld::CreateWorld(
        EWorldType::Editor, false, FName(TEXT("L_Bootstrap")), Package, false, ERHIFeatureLevel::Num, &WorldInit);
    World->SetFlags(RF_Public | RF_Standalone);

    FSavePackageArgs SaveArgs;
    SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;

    const bool bSaved = UPackage::SavePackage(Package, World, *Filename, SaveArgs);
    World->CleanupWorld();
    if (!bSaved)
    {
        UE_LOG(LogTNWKBootstrapMap, Error, TEXT("Could not save bootstrap map to %s"), *Filename);
        return 1;
    }

    UE_LOG(LogTNWKBootstrapMap, Display, TEXT("Created %s at %s"), *PackageName, *Filename);
    return 0;
}
