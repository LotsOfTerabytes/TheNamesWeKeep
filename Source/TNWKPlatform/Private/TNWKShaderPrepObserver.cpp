#include "TNWKShaderPrepObserver.h"

#if PLATFORM_WINDOWS && UE_BUILD_DEVELOPMENT

#include "Containers/Array.h"
#include "Containers/Map.h"
#include "DynamicRHI.h"
#include "GenericPlatform/GenericPlatformProperties.h"
#include "HAL/CriticalSection.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "Misc/SecureHash.h"
#include "PipelineFileCache.h"
#include "PipelineStateCache.h"
#include "RHIGlobals.h"
#include "RHIStrings.h"
#include "Serialization/MemoryReader.h"
#include "ShaderCodeLibrary.h"
#include "ShaderPipelineCache.h"
#include "Templates/SharedPointer.h"
#include "TNWKShaderPrepCoordinator.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKShaderObservation, Log, All);

namespace
{
    struct FObservedTask
    {
        FString Key;
        FGuid Guid;
        EShaderPlatform Platform;
        uint64 Token;
    };

    struct FObservedEvent
    {
        FObservedTask Task;
        const TCHAR* Name;
        uint32 Count;
        double TimeSeconds;
    };

    // Native contexts are opaque correlation keys while delegates are running.
    // Only copied values leave the callback and reach the game-thread ticker.
    class FObservationQueue final
    {
    public:
        void Open(const void* Context, const FString& Key, const FGuid& Guid, EShaderPlatform Platform, uint32 Count)
        {
            FScopeLock Lock(&Mutex);
            FObservedTask Task{Key, Guid, Platform, ++LastToken};
            Tasks.Add(Context, Task);
            Pending.Add({MoveTemp(Task), TEXT("open"), Count, FPlatformTime::Seconds()});
        }

        void Observe(const void* Context, const TCHAR* Name, uint32 Count)
        {
            FScopeLock Lock(&Mutex);
            if (const FObservedTask* Task = Tasks.Find(Context))
            {
                Pending.Add({*Task, Name, Count, FPlatformTime::Seconds()});
            }
        }

        void Close(const FString& Key, EShaderPlatform Platform)
        {
            FScopeLock Lock(&Mutex);
            for (auto It = Tasks.CreateIterator(); It; ++It)
            {
                if (It.Value().Key == Key && It.Value().Platform == Platform)
                {
                    Pending.Add({It.Value(), TEXT("close"), 0, FPlatformTime::Seconds()});
                    It.RemoveCurrent();
                }
            }
        }

        TArray<FObservedEvent> Drain()
        {
            FScopeLock Lock(&Mutex);
            return MoveTemp(Pending);
        }

    private:
        FCriticalSection Mutex;
        TMap<const void*, FObservedTask> Tasks;
        TArray<FObservedEvent> Pending;
        uint64 LastToken = 0;
    };

    bool VerifyBundle(const FObservedTask& Task, const FString& ExpectedHash, FTNWKShaderPrepBundle& Bundle)
    {
        const FString CachePath = FPaths::ProjectContentDir() / TEXT("PipelineCaches/Windows") /
            (Task.Key + TEXT("_PCD3D_SM5.stable.upipelinecache"));
        constexpr int64 MaxDiagnosticCacheBytes = 64 * 1024 * 1024;
        const int64 Size = IFileManager::Get().FileSize(*CachePath);
        TArray<uint8> Bytes;
        if (Size < 49 || Size > MaxDiagnosticCacheBytes || !FFileHelper::LoadFileToArray(Bytes, *CachePath) ||
            Bytes.Num() != Size || !FSHA1::HashBuffer(Bytes.GetData(), Bytes.Num()).ToString().Equals(ExpectedHash, ESearchCase::IgnoreCase))
        {
            return false;
        }
        FMemoryReader Header(Bytes);
        uint64 Magic = 0;
        uint32 Version = 0;
        uint32 GameVersion = 0;
        uint8 Platform = 0;
        FGuid Guid;
        Header << Magic << Version << GameVersion << Platform << Guid;
        if (Header.IsError() || Magic != 0x5049504543414348ull || Version == 0 ||
            GameVersion != static_cast<uint32>(FShaderPipelineCache::GetGameVersionForPSOFileCache()) ||
            Platform != SP_PCD3D_SM5 || Guid != Task.Guid ||
            !FShaderCodeLibrary::IsEnabled() || FShaderCodeLibrary::GetRuntimeShaderPlatform() != SP_PCD3D_SM5)
        {
            return false;
        }

        TSet<FPipelineCacheFileFormatPSO> Descriptors;
        if (!FPipelineFileCacheManager::LoadPipelineFileCacheInto(CachePath, Descriptors) || Descriptors.IsEmpty())
        {
            return false;
        }
        TSet<FString> References;
        const auto AddShader = [&References](const FShaderHash& Hash)
        {
            if (Hash == FShaderHash{}) return true;
            if (!FShaderCodeLibrary::ContainsShaderCode(Hash)) return false;
            References.Add(Hash.ToString());
            return true;
        };
        for (const FPipelineCacheFileFormatPSO& Descriptor : Descriptors)
        {
            using EType = FPipelineCacheFileFormatPSO::DescriptorType;
            if (Descriptor.Type == EType::Compute)
            {
                if (!AddShader(Descriptor.ComputeDesc.ComputeShader)) return false;
            }
            else if (Descriptor.Type == EType::Graphics)
            {
                const auto& Graphics = Descriptor.GraphicsDesc;
                if (!AddShader(Graphics.VertexShader) || !AddShader(Graphics.FragmentShader) ||
                    !AddShader(Graphics.GeometryShader) || !AddShader(Graphics.MeshShader) ||
                    !AddShader(Graphics.AmplificationShader)) return false;
            }
            else
            {
                return false;
            }
        }
        if (References.IsEmpty()) return false;
        TArray<FString> Sorted = References.Array();
        Sorted.Sort();
        const FTCHARToUTF8 ShaderList(*FString::Join(Sorted, TEXT("\n")));
        Bundle = { FApp::GetBuildVersion(), FEngineVersion::Current().ToString(), GameVersion,
            FName(TEXT("D3D12")), FName(TEXT("PCD3D_SM5")), Task.Key, Guid, ExpectedHash,
            FSHA1::HashBuffer(ShaderList.Get(), ShaderList.Length()).ToString(),
            FString::Printf(TEXT("%04x:%04x:%s"), GRHIVendorId, GRHIDeviceId, *GRHIAdapterName),
            GRHIAdapterInternalDriverVersion.IsEmpty() ? GRHIAdapterUserDriverVersion : GRHIAdapterInternalDriverVersion };
        return Bundle.IsUsable();
    }

    struct FPreparationDiagnostic
    {
        FString ExpectedHash;
        FTNWKShaderPrepCoordinator Coordinator;
        FTNWKShaderPrepTask Identity;
        double BoundAtSeconds = FPlatformTime::Seconds();
        uint64 Token = 0;
        bool bFinished = false;

        void Observe(const FObservedEvent& Event)
        {
            if (ExpectedHash.IsEmpty() || bFinished || Event.Task.Key != FApp::GetProjectName() ||
                Event.Task.Platform != SP_PCD3D_SM5)
            {
                return;
            }
            if (FCString::Strcmp(Event.Name, TEXT("open")) == 0)
            {
                FTNWKShaderPrepBundle Bundle;
                if (Token != 0 || !VerifyBundle(Event.Task, ExpectedHash, Bundle))
                {
                    Coordinator.MarkUnavailable();
                    if (Token == 0)
                    {
                        bFinished = true;
                        UE_LOG(LogTNWKShaderObservation, Warning, TEXT("prep_result=unavailable reason=bundle_provenance scope=diagnostic"));
                    }
                    return;
                }
                Token = Event.Task.Token;
                Identity = {FGuid::NewGuid(), Bundle.CacheKey, Bundle.CacheGuid, Bundle.ShaderFormat};
                Coordinator.Start(Identity.AttemptId, Bundle, Event.TimeSeconds);
                Coordinator.ObserveCacheOpened(Identity, Event.Count);
                UE_LOG(LogTNWKShaderObservation, Display,
                    TEXT("prep_verified task=%llu cache_sha1=%s shader_references_sha1=%s driver=%s"),
                    Token, *Bundle.CacheHash, *Bundle.ShaderLibrarySetHash, *Bundle.DriverVersion);
            }
            else if (Event.Task.Token == Token)
            {
                if (FCString::Strcmp(Event.Name, TEXT("begin")) == 0) Coordinator.ObserveWorkBegan(Identity, Event.Count);
                else if (FCString::Strcmp(Event.Name, TEXT("complete")) == 0) Coordinator.ObserveWorkCompleted(Identity, Event.Count);
                else if (FCString::Strcmp(Event.Name, TEXT("close")) == 0) Coordinator.MarkUnavailable();
            }
        }

        void SampleDrain()
        {
            const double Now = FPlatformTime::Seconds();
            if (!bFinished && !ExpectedHash.IsEmpty() && Token == 0 &&
                Now - BoundAtSeconds >= FTNWKShaderPrepCoordinator::PreparationLimitSeconds)
            {
                bFinished = true;
                UE_LOG(LogTNWKShaderObservation, Warning, TEXT("prep_result=unavailable reason=bundled_open_missing scope=diagnostic"));
            }
            if (!bFinished && Token != 0)
            {
                Coordinator.Update(Now, FShaderPipelineCache::NumPrecompilesRemaining(),
                    FShaderPipelineCache::IsPrecompiling() || PipelineStateCache::GetNumActivePipelinePrecompileTasks() != 0,
                    PipelineStateCache::NumActivePrecacheRequests());
                if (const auto Result = Coordinator.TakeResult())
                {
                    bFinished = true;
                    const TCHAR* Name = *Result == ETNWKShaderPrepResult::Ready ? TEXT("ready") :
                        (*Result == ETNWKShaderPrepResult::TimedOut ? TEXT("timeout") : TEXT("unavailable"));
                    UE_LOG(LogTNWKShaderObservation, Display, TEXT("prep_result=%s task=%llu guid=%s scope=diagnostic"),
                        Name, Token, *Identity.CacheGuid.ToString());
                }
            }
        }
    };
}

void FTNWKShaderPrepObserver::Start()
{
    const TCHAR* CommandLine = FCommandLine::Get();
    if (!FParse::Param(CommandLine, TEXT("TNWKShaderPrepObserve")) ||
        FParse::Param(CommandLine, TEXT("tnwkrecordpso")) || FParse::Param(CommandLine, TEXT("logpso")) ||
        !FPlatformProperties::RequiresCookedData() || !FApp::CanEverRender() ||
        !GDynamicRHI || GUsingNullRHI || GDynamicRHI->GetInterfaceType() != ERHIInterfaceType::D3D12 ||
        GMaxRHIShaderPlatform != SP_PCD3D_SM5)
    {
        return;
    }

    using FContext = FShaderPipelineCache::FShaderCachePrecompileContext;
    const TSharedRef<FObservationQueue, ESPMode::ThreadSafe> Queue = MakeShared<FObservationQueue, ESPMode::ThreadSafe>();
    Open = FShaderPipelineCache::GetCacheOpenedDelegate().AddLambda(
        [Queue](const FString& Key, EShaderPlatform Platform, uint32 Count, const FGuid& Guid, FContext& Context)
        {
            Queue->Open(&Context, Key, Guid, Platform, Count);
        });
    Begin = FShaderPipelineCache::GetPrecompilationBeginDelegate().AddLambda([Queue](uint32 Count, const FContext& Context)
    {
        Queue->Observe(&Context, TEXT("begin"), Count);
    });
    Complete = FShaderPipelineCache::GetPrecompilationCompleteDelegate().AddLambda(
        [Queue](uint32 Count, double, const FContext& Context)
        {
            Queue->Observe(&Context, TEXT("complete"), Count);
        });
    Close = FShaderPipelineCache::GetCacheClosedDelegate().AddLambda([Queue](const FString& Key, EShaderPlatform Platform)
    {
        Queue->Close(Key, Platform);
    });
    const TSharedRef<FPreparationDiagnostic> Diagnostic = MakeShared<FPreparationDiagnostic>();
    FParse::Value(CommandLine, TEXT("TNWKShaderPrepCacheSha1="), Diagnostic->ExpectedHash);
    Tick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Queue, Diagnostic](float)
    {
        check(IsInGameThread());
        const TArray<FObservedEvent> Events = Queue->Drain();
        for (const FObservedEvent& Event : Events)
        {
            const FObservedTask& Task = Event.Task;
            const FName Format = LegacyShaderPlatformToShaderFormat(Task.Platform);
            UE_LOG(LogTNWKShaderObservation, Display,
                TEXT("event=%s task=%llu cache=%s guid=%s shader_format=%s count=%u thread=game event_seconds=%.6f"),
                Event.Name, Task.Token, *Task.Key, *Task.Guid.ToString(), *Format.ToString(), Event.Count, Event.TimeSeconds);
            Diagnostic->Observe(Event);
        }
        if (Events.IsEmpty()) Diagnostic->SampleDrain();
        return true;
    }));
    UE_LOG(LogTNWKShaderObservation, Display, TEXT("state=observation_bound scope=development"));
}

void FTNWKShaderPrepObserver::Stop()
{
    if (!Open.IsValid())
    {
        return;
    }
    FTSTicker::RemoveTicker(Tick);
    FShaderPipelineCache::GetCacheOpenedDelegate().Remove(Open);
    FShaderPipelineCache::GetPrecompilationBeginDelegate().Remove(Begin);
    FShaderPipelineCache::GetPrecompilationCompleteDelegate().Remove(Complete);
    FShaderPipelineCache::GetCacheClosedDelegate().Remove(Close);
    Open.Reset();
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKShaderObservationIdentityTest, "TNWK.Platform.ShaderPrep.ObserverIdentity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKShaderObservationIdentityTest::RunTest(const FString& Parameters)
{
    uint8 Bundled = 0;
    uint8 User = 0;
    const FGuid BundledGuid = FGuid::NewGuid();
    const FGuid UserGuid = FGuid::NewGuid();
    FObservationQueue Queue;
    Queue.Open(&Bundled, TEXT("TheNamesWeKeep"), BundledGuid, SP_PCD3D_SM5, 40);
    Queue.Open(&User, TEXT("TheNamesWeKeep_usr"), UserGuid, SP_PCD3D_SM5, 70);
    Queue.Observe(&Bundled, TEXT("begin"), 40);
    Queue.Observe(&User, TEXT("complete"), 70);
    Queue.Close(TEXT("TheNamesWeKeep_usr"), SP_PCD3D_SM5);
    Queue.Observe(&User, TEXT("begin"), 70);
    Queue.Observe(&Bundled, TEXT("complete"), 40);
    const TArray<FObservedEvent> Events = Queue.Drain();
    if (!TestEqual(TEXT("Close is delivered and discards later events for that context"), Events.Num(), 6))
    {
        return false;
    }
    TestEqual(TEXT("Bundled begin has the original token"), Events[2].Task.Token, Events[0].Task.Token);
    TestEqual(TEXT("User complete keeps the user GUID"), Events[3].Task.Guid, UserGuid);
    TestEqual(TEXT("Close keeps the user token"), Events[4].Task.Token, Events[1].Task.Token);
    TestEqual(TEXT("Close is delivered before the next task event"), FString(Events[4].Name), FString(TEXT("close")));
    TestTrue(TEXT("Copied event times retain native ordering"), Events[4].TimeSeconds >= Events[3].TimeSeconds);
    TestEqual(TEXT("Bundled complete keeps the bundled GUID"), Events[5].Task.Guid, BundledGuid);
    return true;
}
#endif

#endif
