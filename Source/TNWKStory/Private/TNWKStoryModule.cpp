#include "Modules/ModuleManager.h"

#if WITH_EDITOR && !UE_BUILD_SHIPPING
#include "Containers/StringConv.h"
#include "CoreGlobals.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Serialization/Archive.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKSnapshotFreshness, Log, All);

namespace
{
    bool ReadEditorSourceHashes(const FString& Path, TMap<FString, FString>& Hashes)
    {
        const TUniquePtr<FArchive> File(IFileManager::Get().CreateFileReader(*Path));
        if (!File) return false;

        // The export puts the version and hashes on its first line. Opening an editor maps only this prefix.
        constexpr int32 MaxHeaderBytes = 16 * 1024;
        const int32 Size = static_cast<int32>(FMath::Min<int64>(MaxHeaderBytes, File->TotalSize()));
        TArray<uint8> Bytes;
        Bytes.SetNumUninitialized(Size);
        File->Serialize(Bytes.GetData(), Size);
        if (File->IsError()) return false;

        const int32 Newline = Bytes.Find(static_cast<uint8>('\n'));
        if (Newline == INDEX_NONE) return false;
        const FUTF8ToTCHAR Header(reinterpret_cast<const ANSICHAR*>(Bytes.GetData()), Newline);
        FString Text(Header.Length(), Header.Get());
        Text.TrimEndInline();
        if (!Text.RemoveFromEnd(TEXT(","))) return false;
        Text += TEXT("}");
        TSharedPtr<FJsonObject> Metadata;
        if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Metadata) || !Metadata) return false;

        const TSharedPtr<FJsonObject>* Entries = nullptr;
        if (!Metadata->TryGetObjectField(TEXT("sourceFiles"), Entries) || !Entries || !Entries->IsValid()) return false;
        for (const auto& [PathKey, Entry] : (*Entries)->Values)
        {
            FString RelativePath(*PathKey);
            const FString Filename = FPaths::GetCleanFilename(RelativePath);
            FString Hash;
            if (RelativePath != TEXT("data/") + Filename || !Filename.EndsWith(TEXT(".json")) ||
                !Entry->TryGetString(Hash) || Hash.Len() != 40)
            {
                return false;
            }
            Hashes.Add(MoveTemp(RelativePath), MoveTemp(Hash));
        }
        return !Hashes.IsEmpty();
    }

    void WarnIfSnapshotIsStale()
    {
        if (!GIsEditor || IsRunningCommandlet()) return;

        const FString WorldState = FPaths::ProjectDir() / TEXT("world-state");
        const FString DataDirectory = WorldState / TEXT("data");
        if (!IFileManager::Get().DirectoryExists(*DataDirectory)) return;

        const FString Export = WorldState / TEXT("exports/beat-snapshots.json");
        TMap<FString, FString> Hashes;
        if (!ReadEditorSourceHashes(Export, Hashes))
        {
            UE_LOG(LogTNWKSnapshotFreshness, Warning,
                TEXT("Story snapshot metadata is missing. Run node world-state/tools/export-beats.js"));
            return;
        }

        TArray<FString> Stale;
        for (const auto& [Relative, Expected] : Hashes)
        {
            FString Source;
            if (!FFileHelper::LoadFileToString(Source, *(WorldState / Relative)))
            {
                Stale.Add(Relative);
                continue;
            }
            Source.ReplaceInline(TEXT("\r\n"), TEXT("\n"), ESearchCase::CaseSensitive);
            const FTCHARToUTF8 Bytes(*Source);
            const FString Actual = FSHA1::HashBuffer(Bytes.Get(), Bytes.Length()).ToString();
            if (!Actual.Equals(Expected, ESearchCase::IgnoreCase)) Stale.Add(Relative);
        }

        if (!Stale.IsEmpty())
        {
            Stale.Sort();
            UE_LOG(LogTNWKSnapshotFreshness, Warning,
                TEXT("Story snapshots are stale for %s. Run node world-state/tools/export-beats.js"),
                *FString::Join(Stale, TEXT(", ")));
        }
    }
}

class FTNWKStoryModule final : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
        EditorInit = FCoreDelegates::GetOnPostEngineInit().AddStatic(&WarnIfSnapshotIsStale);
    }

    virtual void ShutdownModule() override
    {
        FCoreDelegates::GetOnPostEngineInit().Remove(EditorInit);
    }

private:
    FDelegateHandle EditorInit;
};

IMPLEMENT_MODULE(FTNWKStoryModule, TNWKStory);
#else
IMPLEMENT_MODULE(FDefaultModuleImpl, TNWKStory);
#endif
