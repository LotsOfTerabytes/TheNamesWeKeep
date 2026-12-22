#include "Audio/TNWKImportVoicesCommandlet.h"

#include "Factories/SoundFactory.h"
#include "HAL/FileManager.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Sound/SoundWave.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

int32 UTNWKImportVoicesCommandlet::Main(const FString& Params)
{
    const FString From = FPaths::ProjectSavedDir() / TEXT("Voices/lines");
    TArray<FString> Files;
    IFileManager::Get().FindFiles(Files, *(From / TEXT("*.wav")), true, false);
    Files.RemoveAll([](const FString& File) { return File.Contains(TEXT(".raw.")); });
    int32 Failed = 0;
    int32 Kept = 0;
    float Seconds = 0.0f;
    for (const FString& File : Files)
    {
        const FString Name = TEXT("TEMP_") + FPaths::GetBaseFilename(File).ToLower();
        const FString Path = TEXT("/Game/Audio/Voice/") + Name;
        if (IFileManager::Get().IsReadOnly(*FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension())))
        {
            ++Kept; // Committed and protected: left as it is.
            continue;
        }
        UPackage* Package = CreatePackage(*Path);
        if (FPackageName::DoesPackageExist(Path)) { Package->FullyLoad(); }
        USoundFactory* Factory = NewObject<USoundFactory>();
        Factory->AddToRoot();
        Factory->bAutoCreateCue = false;
        Factory->SuppressImportDialogs();
        bool bCancelled = false;
        USoundWave* Wave = Cast<USoundWave>(Factory->ImportObject(USoundWave::StaticClass(), Package, FName(*Name), RF_Public | RF_Standalone, From / File, nullptr, bCancelled));
        Factory->RemoveFromRoot();
        bool bSaved = false;
        if (Wave && Wave->GetDuration() > 0.1f)
        {
            Package->MarkPackageDirty();
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            bSaved = UPackage::SavePackage(Package, Wave, *FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension()), Args);
            Seconds += Wave->GetDuration();
        }
        if (!bSaved)
        {
            ++Failed;
            UE_LOG(LogTemp, Error, TEXT("Could not import %s"), *File);
        }
    }
    UE_LOG(LogTemp, Display, TEXT("Voices: %d imported, %d committed and left as they are, %d failed, %.0f seconds of speech"), Files.Num() - Failed - Kept, Kept, Failed, Seconds);
    return Failed == 0 && Files.Num() > 0 ? 0 : 1;
}
