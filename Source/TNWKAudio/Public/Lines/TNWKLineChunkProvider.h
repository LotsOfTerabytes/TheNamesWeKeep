// The Names We Keep: unofficial fan concept. Where line chunks come from (US-AUD-02).
#pragma once

#include "CoreMinimal.h"

struct FTNWKLineChunk;

/**
 * Source of compiled line chunks. `UTNWKLineDatabase` calls `BuildChunk` on a worker thread, so implementations
 * must be thread-safe. Today: `FTNWKLinesJsonProvider` over `Saved/Dialogue/lines.json`. Later: the US-TLS-01
 * importer's `DA_Lines_<chunk>` assets behind the same interface, so the database does not change.
 */
class ITNWKLineChunkProvider
{
public:
    virtual ~ITNWKLineChunkProvider() = default;

    /** Fills `OutChunk` for `ChunkId`. Any thread. Returns false with a reason when the chunk is unknown or invalid. */
    virtual bool BuildChunk(FName ChunkId, FTNWKLineChunk& OutChunk, FString& OutError) const = 0;

    /** Every chunk this provider can build. May read the source on first call; avoid it in per-frame code. */
    virtual void GetChunkIds(TArray<FName>& OutChunkIds) const = 0;
};
