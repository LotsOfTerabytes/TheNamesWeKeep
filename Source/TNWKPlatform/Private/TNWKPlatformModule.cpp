#include "Modules/ModuleManager.h"

#if PLATFORM_WINDOWS && UE_BUILD_DEVELOPMENT

#include "DynamicRHI.h"
#include "Engine/World.h"
#include "GenericPlatform/GenericPlatformProperties.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/CoreMisc.h"
#include "Misc/EngineVersion.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PipelineFileCache.h"
#include "RenderingThread.h"
#include "RHIGlobals.h"
#include "RHIStrings.h"
#include "ShaderCodeLibrary.h"
#include "ShaderPipelineCache.h"
#include "TNWKShaderPrepObserver.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKPSORecording, Log, All);

namespace
{
    constexpr const TCHAR* ProfilePrefix = TEXT("TNWK-PSO-");
    constexpr const TCHAR* RecordPattern = TEXT("*.rec.upipelinecache");

    bool IsRouteLabelValid(const FString& Route)
    {
        if (Route.IsEmpty() || Route.Len() > 64)
        {
            return false;
        }
        for (const TCHAR Character : Route)
        {
            const bool bAsciiLetter = (Character >= TEXT('A') && Character <= TEXT('Z')) ||
                (Character >= TEXT('a') && Character <= TEXT('z'));
            const bool bAsciiDigit = Character >= TEXT('0') && Character <= TEXT('9');
            if (!bAsciiLetter && !bAsciiDigit && Character != TEXT('-') && Character != TEXT('_'))
            {
                return false;
            }
        }
        return true;
    }

    bool IsDisposableProfile(const FString& UserDir)
    {
        if (UserDir.IsEmpty() || FPaths::IsRelative(UserDir))
        {
            return false;
        }

        FString Path = UserDir;
        FPaths::NormalizeDirectoryName(Path);
        FString Temp = FPlatformProcess::UserTempDir();
        FPaths::NormalizeDirectoryName(Temp);
        FString EffectiveUserDir = FPaths::ProjectUserDir();
        FPaths::NormalizeDirectoryName(EffectiveUserDir);

        const FString Leaf = FPaths::GetCleanFilename(Path);
        FGuid RunId;
        return Path.Equals(EffectiveUserDir, ESearchCase::IgnoreCase) &&
            FPaths::GetPath(Path).Equals(Temp, ESearchCase::IgnoreCase) &&
            Leaf.StartsWith(ProfilePrefix, ESearchCase::CaseSensitive) &&
            FGuid::ParseExact(Leaf.Mid(FCString::Strlen(ProfilePrefix)), EGuidFormats::Digits, RunId) &&
            RunId.IsValid();
    }
}

class FTNWKPlatformModule final : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
        ShaderObserver.Start();
        if (FParse::Param(FCommandLine::Get(), TEXT("tnwkrecordpso")))
        {
            UE_LOG(LogTNWKPSORecording, Display, TEXT("state=requested"));
            Startup = FCoreDelegates::GetOnPostEngineInit().AddRaw(this, &FTNWKPlatformModule::StartRecording);
        }
    }

    virtual void ShutdownModule() override
    {
        ShaderObserver.Stop();
        FCoreDelegates::GetOnPostEngineInit().Remove(Startup);
        FCoreDelegates::OnEnginePreExit.Remove(PreExit);
        FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(MapLoaded);
        FWorldDelegates::OnWorldBeginTearDown.Remove(WorldTeardown);
    }

private:
    void Reject(const TCHAR* Reason)
    {
        UE_LOG(LogTNWKPSORecording, Error, TEXT("state=rejected reason=\"%s\""), Reason);
        FPlatformMisc::RequestExitWithStatus(false, 2, TEXT("TNWK PSO recording rejected"));
    }

    void StartRecording()
    {
        const TCHAR* CommandLine = FCommandLine::Get();
        FString UserDir;
        if (!FParse::Param(CommandLine, TEXT("psocache")) || !FParse::Param(CommandLine, TEXT("logpso")) ||
            !FParse::Value(CommandLine, TEXT("UserDir="), UserDir) || !IsDisposableProfile(UserDir) ||
            !FParse::Value(CommandLine, TEXT("tnwkpsoroute="), Route) || !IsRouteLabelValid(Route))
        {
            Reject(TEXT("Use the Development recording launcher to supply native PSO flags, a fresh temp profile and a route label."));
            return;
        }
        if (!FPlatformProperties::RequiresCookedData() || !IsRunningGame() || !FApp::CanEverRender() ||
            !GDynamicRHI || GUsingNullRHI || GDynamicRHI->GetInterfaceType() != ERHIInterfaceType::D3D12 ||
            GMaxRHIShaderPlatform != SP_PCD3D_SM5)
        {
            Reject(TEXT("Recording requires a cooked Development game rendering on D3D12 with PCD3D_SM5."));
            return;
        }

        const uint32 ShaderCount = FShaderCodeLibrary::GetShaderCount();
        if (!FShaderCodeLibrary::IsEnabled() || ShaderCount == 0 ||
            FShaderCodeLibrary::GetRuntimeShaderPlatform() != GMaxRHIShaderPlatform ||
            !FPipelineFileCacheManager::IsPipelineFileCacheEnabled() || !FPipelineFileCacheManager::LogPSOtoFileCache())
        {
            Reject(TEXT("The cooked shader library and native PSO file recording must be active."));
            return;
        }

        const FString UserCacheKey = FString(FApp::GetProjectName()) + TEXT("_usr");
        if (!FPipelineFileCacheManager::HasPipelineFileCache(UserCacheKey))
        {
            FShaderPipelineCache::OpenUserPipelineFileCache(GMaxRHIShaderPlatform);
        }
        if (!FPipelineFileCacheManager::HasPipelineFileCache(UserCacheKey))
        {
            Reject(TEXT("The native project user PSO cache could not be opened."));
            return;
        }

        RecordingDirectory = FPaths::ProjectSavedDir() / TEXT("CollectedPSOs");
        TArray<FString> ExistingFiles;
        IFileManager::Get().FindFiles(ExistingFiles, *(RecordingDirectory / RecordPattern), true, false);
        if (!ExistingFiles.IsEmpty())
        {
            Reject(TEXT("The recording profile already contains a PSO recording."));
            return;
        }

        const FName ShaderFormat = LegacyShaderPlatformToShaderFormat(GMaxRHIShaderPlatform);
        UE_LOG(LogTNWKPSORecording, Display,
            TEXT("state=enabled route=%s project=%s build=\"%s\" engine=\"%s\" pso_game_version=%d rhi=%s shader_format=%s shader_count=%u"),
            *Route, FApp::GetProjectName(), FApp::GetBuildVersion(), *FEngineVersion::Current().ToString(),
            FShaderPipelineCache::GetGameVersionForPSOFileCache(), GDynamicRHI->GetName(), *ShaderFormat.ToString(), ShaderCount);
        MapLoaded = FCoreUObjectDelegates::PostLoadMapWithWorld.AddRaw(this, &FTNWKPlatformModule::OnMapLoaded);
        WorldTeardown = FWorldDelegates::OnWorldBeginTearDown.AddRaw(this, &FTNWKPlatformModule::OnWorldTeardown);
        PreExit = FCoreDelegates::OnEnginePreExit.AddRaw(this, &FTNWKPlatformModule::OnEnginePreExit);
    }

    void OnMapLoaded(UWorld* World)
    {
        if (World && World->IsGameWorld())
        {
            LoadedMap = World->GetPackage()->GetName();
            UE_LOG(LogTNWKPSORecording, Display, TEXT("state=map_loaded route=%s map=%s"), *Route, *LoadedMap);
        }
    }

    void OnWorldTeardown(UWorld* World)
    {
        if (World && World->IsGameWorld() && IsEngineExitRequested())
        {
            SaveRecording(TEXT("world_teardown_on_exit"));
        }
    }

    void OnEnginePreExit()
    {
        SaveRecording(TEXT("engine_pre_exit"));
    }

    void SaveRecording(const TCHAR* ExitReason)
    {
        if (bSaveAttempted)
        {
            return;
        }
        bSaveAttempted = true;
        FlushRenderingCommands();

        const TCHAR* Map = LoadedMap.IsEmpty() ? TEXT("<none>") : *LoadedMap;
        const uint32 Count = FPipelineFileCacheManager::NumPSOsLogged();
        UE_LOG(LogTNWKPSORecording, Display,
            TEXT("state=save_attempted route=%s map=%s exit=%s route_completion=unverified native_logged_psos=%u"),
            *Route, Map, ExitReason, Count);
        const bool bSaved = FShaderPipelineCache::SavePipelineFileCache(FPipelineFileCacheManager::SaveMode::BoundPSOsOnly);
        UE_LOG(LogTNWKPSORecording, Display, TEXT("state=save_returned route=%s success=%d"), *Route, bSaved);

        TArray<FString> Files;
        IFileManager::Get().FindFiles(Files, *(RecordingDirectory / RecordPattern), true, false);
        if (bSaved && Files.Num() == 1)
        {
            TSet<FPipelineCacheFileFormatPSO> RecordedPSOs;
            if (FPipelineFileCacheManager::LoadPipelineFileCacheInto(RecordingDirectory / Files[0], RecordedPSOs) &&
                !RecordedPSOs.IsEmpty())
            {
                UE_LOG(LogTNWKPSORecording, Display,
                    TEXT("state=artifact_verified route=%s map=%s cache=Saved/CollectedPSOs/%s parsed_psos=%d route_completion=unverified"),
                    *Route, Map, *Files[0], RecordedPSOs.Num());
                return;
            }
        }
        UE_LOG(LogTNWKPSORecording, Warning,
            TEXT("state=artifact_unverified route=%s map=%s matching_files=%d"), *Route, Map, Files.Num());
    }

    FTNWKShaderPrepObserver ShaderObserver;
    FDelegateHandle Startup;
    FDelegateHandle MapLoaded;
    FDelegateHandle WorldTeardown;
    FDelegateHandle PreExit;
    FString Route;
    FString LoadedMap;
    FString RecordingDirectory;
    bool bSaveAttempted = false;
};

IMPLEMENT_MODULE(FTNWKPlatformModule, TNWKPlatform);

#else

IMPLEMENT_MODULE(FDefaultModuleImpl, TNWKPlatform);

#endif
