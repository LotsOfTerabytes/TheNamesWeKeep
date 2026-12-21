// The Names We Keep: unofficial fan concept. Runtime line database (US-AUD-02).
#include "Lines/TNWKLineDatabase.h"

#include "Async/Async.h"
#include "HAL/PlatformTime.h"
#include "Lines/TNWKLineChunkProvider.h"
#include "Lines/TNWKLineConditionSource.h"
#include "Lines/TNWKLineHash.h"
#include "Lines/TNWKLineStoryView.h"
#include "Lines/TNWKLinesJsonProvider.h"
#include "Misc/ScopeLock.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Tasks/Task.h"
#include "TNWKLinesLog.h"

DEFINE_LOG_CATEGORY(LogTNWKLines);

/** A finished worker load, waiting for the game thread. */
struct FTNWKLineLoadResult
{
    FName ChunkId;
    uint32 Serial = 0;
    TSharedPtr<FTNWKLineChunk, ESPMode::ThreadSafe> Chunk;
    FString Error;
    double Milliseconds = 0.0;
};

/** A load in flight. Game thread only. */
struct FTNWKPendingLineLoad
{
    uint32 Serial = 0;
    UE::Tasks::TTask<void> Task;
};

/**
 * Load bookkeeping shared with worker tasks, so a task never touches the UObject. `Completed` is guarded by
 * `Lock`; `Pending` and `NextSerial` are game thread only.
 */
struct FTNWKLineLoadState
{
    FCriticalSection Lock;
    TArray<FTNWKLineLoadResult> Completed;
    TMap<FName, FTNWKPendingLineLoad> Pending;
    uint32 NextSerial = 0;
};

UTNWKLineDatabase::UTNWKLineDatabase()
    : LoadState(MakeShared<FTNWKLineLoadState, ESPMode::ThreadSafe>())
{
    FTNWKNameVariantRule Nell;
    Nell.NameTag = TEXT("nell");
    Nell.FactId = TEXT("nell.surname");
    Nell.EstablishedBy = TEXT("C2_05");
    NameVariantRules.Add(Nell);
}

void UTNWKLineDatabase::SetChunkProvider(TSharedPtr<ITNWKLineChunkProvider, ESPMode::ThreadSafe> InProvider)
{
    Provider = MoveTemp(InProvider);
}

void UTNWKLineDatabase::UseReferenceLinesJson(const FString& Path)
{
    SetChunkProvider(MakeShared<FTNWKLinesJsonProvider, ESPMode::ThreadSafe>(
        Path.IsEmpty() ? FTNWKLinesJsonProvider::DefaultPath() : Path));
}

bool UTNWKLineDatabase::RequestChunk(FName ChunkId)
{
    check(IsInGameThread());
    if (ChunkId.IsNone())
    {
        return false;
    }
    if (IsChunkLoaded(ChunkId) || LoadState->Pending.Contains(ChunkId))
    {
        return true;
    }
    if (!Provider.IsValid())
    {
        UE_LOG(LogTNWKLines, Warning, TEXT("RequestChunk(%s): no chunk provider set"), *ChunkId.ToString());
        return false;
    }

    const uint32 Serial = ++LoadState->NextSerial;
    TSharedRef<FTNWKLineLoadState, ESPMode::ThreadSafe> State = LoadState.ToSharedRef();
    TSharedRef<ITNWKLineChunkProvider, ESPMode::ThreadSafe> ProviderRef = Provider.ToSharedRef();
    TWeakObjectPtr<UTNWKLineDatabase> WeakThis(this);

    FTNWKPendingLineLoad& Pending = LoadState->Pending.Add(ChunkId);
    Pending.Serial = Serial;
    Pending.Task = UE::Tasks::Launch(TEXT("TNWKLineChunkLoad"), [State, ProviderRef, ChunkId, Serial, WeakThis]()
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(TNWKLineChunkLoad);
        const double Start = FPlatformTime::Seconds();

        FTNWKLineLoadResult Result;
        Result.ChunkId = ChunkId;
        Result.Serial = Serial;
        TSharedPtr<FTNWKLineChunk, ESPMode::ThreadSafe> Chunk = MakeShared<FTNWKLineChunk, ESPMode::ThreadSafe>();
        if (ProviderRef->BuildChunk(ChunkId, *Chunk, Result.Error))
        {
            TArray<FString> Problems;
            if (Chunk->Finalize(Problems))
            {
                Chunk->ChunkId = ChunkId;
                Result.Chunk = Chunk;
            }
            else
            {
                Result.Error = FString::Join(Problems, TEXT("; "));
            }
        }
        Result.Milliseconds = (FPlatformTime::Seconds() - Start) * 1000.0;

        {
            FScopeLock ScopeLock(&State->Lock);
            State->Completed.Add(MoveTemp(Result));
        }

        AsyncTask(ENamedThreads::GameThread, [WeakThis]()
        {
            if (UTNWKLineDatabase* Database = WeakThis.Get())
            {
                Database->ProcessCompletedLoads();
            }
        });
    }, UE::Tasks::ETaskPriority::BackgroundNormal);
    return true;
}

void UTNWKLineDatabase::UnloadChunk(FName ChunkId)
{
    check(IsInGameThread());
    LoadState->Pending.Remove(ChunkId);
    const int32 Removed = Chunks.RemoveAll([ChunkId](const TSharedPtr<FTNWKLineChunk, ESPMode::ThreadSafe>& Chunk)
    {
        return Chunk->ChunkId == ChunkId;
    });
    if (Removed > 0)
    {
        ++ContentSerial;
    }
}

int32 UTNWKLineDatabase::ProcessCompletedLoads()
{
    check(IsInGameThread());
    TArray<FTNWKLineLoadResult> Done;
    {
        FScopeLock ScopeLock(&LoadState->Lock);
        Done = MoveTemp(LoadState->Completed);
        LoadState->Completed.Reset();
    }

    int32 Installed = 0;
    for (FTNWKLineLoadResult& Result : Done)
    {
        const FTNWKPendingLineLoad* Pending = LoadState->Pending.Find(Result.ChunkId);
        if (Pending == nullptr || Pending->Serial != Result.Serial)
        {
            continue; // Unloaded or re-requested while loading.
        }
        LoadState->Pending.Remove(Result.ChunkId);

        const bool bSucceeded = Result.Chunk.IsValid();
        if (bSucceeded)
        {
            UE_LOG(LogTNWKLines, Verbose, TEXT("Chunk %s: %d lines built in %.2f ms off the game thread"),
                *Result.ChunkId.ToString(), Result.Chunk->Records.Num(), Result.Milliseconds);
            InstallChunk(MoveTemp(Result.Chunk));
            ++Installed;
        }
        else
        {
            UE_LOG(LogTNWKLines, Error, TEXT("Chunk %s failed to load: %s"), *Result.ChunkId.ToString(), *Result.Error);
        }
        OnChunkLoaded.Broadcast(Result.ChunkId, bSucceeded);
    }
    return Installed;
}

void UTNWKLineDatabase::WaitForPendingLoads()
{
    check(IsInGameThread());
    TArray<UE::Tasks::TTask<void>> Tasks;
    for (const TPair<FName, FTNWKPendingLineLoad>& Pair : LoadState->Pending)
    {
        Tasks.Add(Pair.Value.Task);
    }
    for (UE::Tasks::TTask<void>& Task : Tasks)
    {
        Task.Wait();
    }
    ProcessCompletedLoads();
}

bool UTNWKLineDatabase::InstallChunkNow(FTNWKLineChunk&& Chunk, TArray<FString>& OutProblems)
{
    check(IsInGameThread());
    if (!Chunk.Finalize(OutProblems))
    {
        return false;
    }
    LoadState->Pending.Remove(Chunk.ChunkId);
    InstallChunk(MakeShared<FTNWKLineChunk, ESPMode::ThreadSafe>(MoveTemp(Chunk)));
    return true;
}

void UTNWKLineDatabase::InstallChunk(TSharedPtr<FTNWKLineChunk, ESPMode::ThreadSafe> Chunk)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(TNWKLineChunkInstall);
    const FName ChunkId = Chunk->ChunkId;
    Chunks.RemoveAll([ChunkId](const TSharedPtr<FTNWKLineChunk, ESPMode::ThreadSafe>& Existing)
    {
        return Existing->ChunkId == ChunkId;
    });

#if !UE_BUILD_SHIPPING
    // The importer guarantees global uniqueness; this catches hand-built or stale chunks in development.
    for (const FTNWKLineDbRecord& Record : Chunk->Records)
    {
        if (const FTNWKLineDbRecord* Other = FindLineByHash(Record.IdHash))
        {
            UE_LOG(LogTNWKLines, Error, TEXT("Chunk %s: %s repeats an ID or hash already loaded (%s)"),
                *ChunkId.ToString(), *Record.LineId.ToString(), *Other->LineId.ToString());
        }
    }
#endif

    CompileConditions(*Chunk);
    Chunks.Add(MoveTemp(Chunk));
    ++ContentSerial;
}

bool UTNWKLineDatabase::IsChunkLoaded(FName ChunkId) const
{
    return FindChunk(ChunkId) != nullptr;
}

bool UTNWKLineDatabase::IsChunkPending(FName ChunkId) const
{
    return LoadState->Pending.Contains(ChunkId);
}

int32 UTNWKLineDatabase::GetPendingLoadCount() const
{
    return LoadState->Pending.Num();
}

void UTNWKLineDatabase::GetLoadedChunkIds(TArray<FName>& OutChunkIds) const
{
    OutChunkIds.Reset(Chunks.Num());
    for (const TSharedPtr<FTNWKLineChunk, ESPMode::ThreadSafe>& Chunk : Chunks)
    {
        OutChunkIds.Add(Chunk->ChunkId);
    }
}

const FTNWKLineChunk* UTNWKLineDatabase::FindChunk(FName ChunkId) const
{
    for (const TSharedPtr<FTNWKLineChunk, ESPMode::ThreadSafe>& Chunk : Chunks)
    {
        if (Chunk->ChunkId == ChunkId)
        {
            return Chunk.Get();
        }
    }
    return nullptr;
}

int32 UTNWKLineDatabase::GetLoadedLineCount() const
{
    int32 Count = 0;
    for (const TSharedPtr<FTNWKLineChunk, ESPMode::ThreadSafe>& Chunk : Chunks)
    {
        Count += Chunk->Records.Num();
    }
    return Count;
}

const FTNWKLineDbRecord* UTNWKLineDatabase::FindLineByHash(uint64 IdHash) const
{
    if (IdHash == 0)
    {
        return nullptr;
    }
    for (const TSharedPtr<FTNWKLineChunk, ESPMode::ThreadSafe>& Chunk : Chunks)
    {
        if (const FTNWKLineDbRecord* Record = Chunk->FindByHash(IdHash))
        {
            return Record;
        }
    }
    return nullptr;
}

const FTNWKLineDbRecord* UTNWKLineDatabase::FindLine(FName LineId) const
{
    return FindLineByHash(TNWKLineHash::Hash(LineId));
}

const FTNWKLineDbRecord* UTNWKLineDatabase::FindLine(FStringView LineId) const
{
    return FindLineByHash(TNWKLineHash::Hash(LineId));
}

const FTNWKLineDbRecord* UTNWKLineDatabase::ResolveLine(uint64 IdHash, const ITNWKLineStoryView* Story) const
{
    const FTNWKLineDbRecord* Base = FindLineByHash(IdHash);
    if (Base == nullptr || Story == nullptr || Base->NameVariantHash == 0)
    {
        return Base;
    }
    for (const FTNWKNameVariantRule& Rule : NameVariantRules)
    {
        if (Rule.NameTag == Base->NameTag && Story->HasFact(Rule.FactId))
        {
            if (const FTNWKLineDbRecord* Variant = FindLineByHash(Base->NameVariantHash))
            {
                return Variant;
            }
            UE_LOG(LogTNWKLines, Warning, TEXT("%s: name variant %s is not loaded; playing the line as written"),
                *Base->LineId.ToString(), *Base->NameVariantId.ToString());
            return Base;
        }
    }
    return Base;
}

const FTNWKLineDbRecord* UTNWKLineDatabase::ResolveLine(FName LineId, const ITNWKLineStoryView* Story) const
{
    return ResolveLine(TNWKLineHash::Hash(LineId), Story);
}

void UTNWKLineDatabase::SetConditionSource(const ITNWKLineConditionSource* InSource)
{
    check(IsInGameThread());
    // Clearing a source that was set is teardown, not a missing source, so it does not warn.
    bWarnedNoConditionSource = InSource == nullptr && ConditionSource != nullptr;
    ConditionSource = InSource;
    CompiledConditions.Reset();
    for (const TSharedPtr<FTNWKLineChunk, ESPMode::ThreadSafe>& Chunk : Chunks)
    {
        CompileConditions(*Chunk);
    }
    ++ContentSerial;
}

void UTNWKLineDatabase::SetConditionAliases(const TMap<FString, FString>& InAliases)
{
    check(IsInGameThread());
    ConditionAliases = InAliases;
    for (const TSharedPtr<FTNWKLineChunk, ESPMode::ThreadSafe>& Chunk : Chunks)
    {
        CompileConditions(*Chunk);
    }
    ++ContentSerial;
}

void UTNWKLineDatabase::CompileConditions(FTNWKLineChunk& Chunk)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(TNWKLineCompileConditions);
    for (FTNWKLineDbRecord& Record : Chunk.Records)
    {
        Record.ConditionHandle = ITNWKLineConditionSource::InvalidHandle;
        if (!Record.HasCondition())
        {
            continue;
        }
        if (ConditionSource == nullptr)
        {
            WarnNoConditionSourceOnce();
            continue;
        }

        const FString* Json = &Record.ConditionJson;
        if (Json->IsEmpty())
        {
            Json = ConditionAliases.Find(Record.VariantConditionText);
            if (Json == nullptr || Json->IsEmpty())
            {
                UE_LOG(LogTNWKLines, Warning, TEXT("%s: condition '%s' has no condition JSON or alias; the line is unavailable"),
                    *Record.LineId.ToString(), *Record.VariantConditionText);
                continue;
            }
        }

        if (const int32* Known = CompiledConditions.Find(*Json))
        {
            Record.ConditionHandle = *Known;
            continue;
        }
        FString Error;
        const int32 Handle = ConditionSource->Compile(*Json, Error);
        if (Handle == ITNWKLineConditionSource::InvalidHandle)
        {
            UE_LOG(LogTNWKLines, Warning, TEXT("%s: condition %s does not compile (%s); the line is unavailable"),
                *Record.LineId.ToString(), **Json, *Error);
        }
        CompiledConditions.Add(*Json, Handle);
        Record.ConditionHandle = Handle;
    }
}

void UTNWKLineDatabase::WarnNoConditionSourceOnce() const
{
    if (!bWarnedNoConditionSource)
    {
        bWarnedNoConditionSource = true;
        UE_LOG(LogTNWKLines, Warning, TEXT("No line condition source is set: every conditioned line is unavailable"));
    }
}

bool UTNWKLineDatabase::IsLineAvailable(const FTNWKLineDbRecord& Record) const
{
    if (!Record.HasCondition())
    {
        return true;
    }
    if (ConditionSource == nullptr)
    {
        WarnNoConditionSourceOnce();
        return false;
    }
    return Record.ConditionHandle != ITNWKLineConditionSource::InvalidHandle && ConditionSource->Evaluate(Record.ConditionHandle);
}

const FTNWKLineDbRecord* UTNWKLineDatabase::ResolveAvailableLine(uint64 IdHash, const ITNWKLineStoryView* Story) const
{
    const FTNWKLineDbRecord* Record = ResolveLine(IdHash, Story);
    return (Record != nullptr && IsLineAvailable(*Record)) ? Record : nullptr;
}
