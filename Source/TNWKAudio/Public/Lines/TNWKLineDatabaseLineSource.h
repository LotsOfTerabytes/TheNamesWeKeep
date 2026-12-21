// The Names We Keep: unofficial fan concept. Line database seen through the director's line source (US-AUD-02/03).
#pragma once

#include "CoreMinimal.h"
#include "Conversation/TNWKLineSource.h"
#include "Templates/UniquePtr.h"
#include "UObject/WeakObjectPtrTemplates.h"

class ITNWKLineStoryView;
class UTNWKLineDatabase;
struct FTNWKLineDbRecord;

/**
 * Serves the conversation director's `ITNWKLineSource` from `UTNWKLineDatabase`. This is the only Lines file that
 * includes a director header; everything else in `Lines/` stands alone.
 *
 * `FindLine` returns null for a line whose condition is unavailable (`UTNWKLineDatabase::IsLineAvailable`), so the
 * director skips it and its converted `Condition` is always None. It resolves name variants through the story view (so after C2_05 a tagged line returns the Duarte
 * variant's record, with the variant's line ID), converts the database record to the director's `FTNWKLineRecord`
 * once, and caches it. The cache is dropped whenever the database installs or unloads a chunk; the director never
 * keeps returned pointers across frames, and chunks only change between frames.
 *
 * Not converted yet: phrase marks and word boundaries in seconds, duration and the voice asset, which arrive with
 * audio (`TEMP_` voice and the alignment tool). Until then `PhraseMarks` and `WordBoundaries` are empty and
 * `DurationSeconds` is zero.
 */
class TNWKAUDIO_API FTNWKLineDatabaseLineSource final : public ITNWKLineSource
{
public:
    explicit FTNWKLineDatabaseLineSource(const UTNWKLineDatabase* InDatabase, const ITNWKLineStoryView* InStory = nullptr);
    virtual ~FTNWKLineDatabaseLineSource() override;

    // Exported classes instantiate every member, and the cache owns its records, so say plainly it cannot be copied.
    FTNWKLineDatabaseLineSource(const FTNWKLineDatabaseLineSource&) = delete;
    FTNWKLineDatabaseLineSource& operator=(const FTNWKLineDatabaseLineSource&) = delete;

    /** The story view must outlive this source, or be cleared first. Null disables name variants. */
    void SetStoryView(const ITNWKLineStoryView* InStory);

    void ResetCache();

    virtual const FTNWKLineRecord* FindLine(FName LineId) const override;

    /** The conversion `FindLine` applies, exposed for tools and tests. */
    static void ConvertRecord(const FTNWKLineDbRecord& Source, FTNWKLineRecord& OutRecord);

private:
    TWeakObjectPtr<const UTNWKLineDatabase> Database;
    const ITNWKLineStoryView* Story = nullptr;
    mutable uint32 CachedSerial = 0;
    mutable TMap<uint64, TUniquePtr<FTNWKLineRecord>> Cache;
};
