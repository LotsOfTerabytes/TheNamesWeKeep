// The Names We Keep: unofficial fan concept. Runtime line database (US-AUD-02, DLG-10, DLG-13).
#pragma once

#include "CoreMinimal.h"
#include "Lines/TNWKLineDbTypes.h"
#include "UObject/Object.h"
#include "TNWKLineDatabase.generated.h"

class ITNWKLineChunkProvider;
class ITNWKLineConditionSource;
class ITNWKLineStoryView;
struct FTNWKLineLoadState;

DECLARE_MULTICAST_DELEGATE_TwoParams(FTNWKOnLineChunkLoaded, FName /*ChunkId*/, bool /*bSucceeded*/);

/**
 * Every line the game can speak, held as per-chunk sorted hash arrays. Chunks (one per mission today; companion
 * arcs, zones and bark sets later) are built and finalized on a worker thread and installed on the game thread;
 * nothing here blocks the game thread except `WaitForPendingLoads`, which cover screens and tests call on purpose.
 *
 * Lookup is by the 64-bit ID hash: a binary search in each loaded chunk (at most 2 microseconds with 1,000,000
 * lines loaded, US-AUD-02 criterion 3). Returned pointers stay valid until that chunk is unloaded or replaced;
 * callers never keep them across frames.
 *
 * Game thread only, except where noted. The database never writes story state: name variants read a const
 * `ITNWKLineStoryView`, and conditions compile and evaluate through a const `ITNWKLineConditionSource`.
 */
UCLASS()
class TNWKAUDIO_API UTNWKLineDatabase : public UObject
{
    GENERATED_BODY()

public:
    UTNWKLineDatabase();

    /** Sets where chunks come from. Pending loads from a previous provider still complete. */
    void SetChunkProvider(TSharedPtr<ITNWKLineChunkProvider, ESPMode::ThreadSafe> InProvider);

    /** Uses `FTNWKLinesJsonProvider` over `Path`, or `Saved/Dialogue/lines.json` when empty. Parses lazily. */
    void UseReferenceLinesJson(const FString& Path = FString());

    const TSharedPtr<ITNWKLineChunkProvider, ESPMode::ThreadSafe>& GetChunkProvider() const { return Provider; }

    /** Starts loading a chunk off the game thread. True when loading, pending or already loaded. */
    bool RequestChunk(FName ChunkId);

    /** Drops a chunk, or cancels its pending load. Pointers into it become invalid. */
    void UnloadChunk(FName ChunkId);

    /** Installs every finished load. Called automatically on the game thread; safe to call any time. */
    int32 ProcessCompletedLoads();

    /** Blocks until every pending load finishes, then installs them. Cover screens and tests only. */
    void WaitForPendingLoads();

    /** Installs an already-built chunk at once (tests, tools). Finalizes it first; false lists the problems. */
    bool InstallChunkNow(FTNWKLineChunk&& Chunk, TArray<FString>& OutProblems);

    bool IsChunkLoaded(FName ChunkId) const;
    bool IsChunkPending(FName ChunkId) const;
    int32 GetPendingLoadCount() const;
    void GetLoadedChunkIds(TArray<FName>& OutChunkIds) const;
    const FTNWKLineChunk* FindChunk(FName ChunkId) const;
    int32 GetLoadedLineCount() const;

    /** Changes whenever a chunk is installed or unloaded, so caches of converted records know to drop. */
    uint32 GetContentSerial() const { return ContentSerial; }

    /** Lookup by hash across loaded chunks. Safe on any thread only while no chunk is installed or unloaded. */
    const FTNWKLineDbRecord* FindLineByHash(uint64 IdHash) const;
    const FTNWKLineDbRecord* FindLine(FName LineId) const;
    const FTNWKLineDbRecord* FindLine(FStringView LineId) const;

    /**
     * The line that should actually play for `IdHash`: a line tagged as naming someone resolves to the writer's
     * name variant once its rule's fact holds (Nell is Duarte once `nell.surname` is established by C2_05).
     * Without a story view, or when the variant is not loaded, the line itself.
     */
    const FTNWKLineDbRecord* ResolveLine(uint64 IdHash, const ITNWKLineStoryView* Story) const;
    const FTNWKLineDbRecord* ResolveLine(FName LineId, const ITNWKLineStoryView* Story) const;

    /**
     * Sets the condition source and recompiles every loaded line's condition through it (and every later chunk on
     * install). Null makes every conditioned line unavailable, with a warning. The source must outlive this
     * database or be cleared first.
     */
    void SetConditionSource(const ITNWKLineConditionSource* InSource);
    const ITNWKLineConditionSource* GetConditionSource() const { return ConditionSource; }

    /**
     * True when the line may play now: unconditioned lines always; conditioned lines only with a condition source,
     * a condition that compiled, and `Evaluate` true. Missing source or a failed compile means unavailable.
     */
    bool IsLineAvailable(const FTNWKLineDbRecord& Record) const;

    /** `ResolveLine`, then null when the resolved line is unavailable. What the director is served. */
    const FTNWKLineDbRecord* ResolveAvailableLine(uint64 IdHash, const ITNWKLineStoryView* Story) const;

    /** Writer phrase (`wages returned`) to world-state condition JSON, for lines without `ConditionJson`. */
    void SetConditionAliases(const TMap<FString, FString>& InAliases);
    const TMap<FString, FString>& GetConditionAliases() const { return ConditionAliases; }

    const TArray<FTNWKNameVariantRule>& GetNameVariantRules() const { return NameVariantRules; }
    void SetNameVariantRules(const TArray<FTNWKNameVariantRule>& InRules) { NameVariantRules = InRules; }

    /** Broadcast on the game thread after each load finishes, installed or not. */
    FTNWKOnLineChunkLoaded OnChunkLoaded;

private:
    void InstallChunk(TSharedPtr<FTNWKLineChunk, ESPMode::ThreadSafe> Chunk);
    void CompileConditions(FTNWKLineChunk& Chunk);
    void WarnNoConditionSourceOnce() const;

    /** Name-variant rules; default: `nell` reads `nell.surname`, established by C2_05. Tunable, never per-line code. */
    UPROPERTY(EditAnywhere, Category = "Lines")
    TArray<FTNWKNameVariantRule> NameVariantRules;

    /**
     * Writer phrase to condition JSON. Empty by default: the phrase-to-outcome mapping is narrative data (owned with
     * world-state), not code. Lines whose phrase has no alias and no `ConditionJson` stay unavailable.
     */
    UPROPERTY(EditAnywhere, Category = "Lines")
    TMap<FString, FString> ConditionAliases;

    TSharedPtr<ITNWKLineChunkProvider, ESPMode::ThreadSafe> Provider;
    TSharedPtr<FTNWKLineLoadState, ESPMode::ThreadSafe> LoadState;
    /** Mutable only for condition handles, which are written on the game thread. */
    TArray<TSharedPtr<FTNWKLineChunk, ESPMode::ThreadSafe>> Chunks;
    const ITNWKLineConditionSource* ConditionSource = nullptr;
    /** Condition JSON to handle, for the current source. */
    TMap<FString, int32> CompiledConditions;
    mutable bool bWarnedNoConditionSource = false;
    uint32 ContentSerial = 0;
};
