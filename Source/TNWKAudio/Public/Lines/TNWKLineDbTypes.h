// The Names We Keep: unofficial fan concept. Compiled line records and chunks for the line database (US-AUD-02).
#pragma once

#include "CoreMinimal.h"
#include "TNWKLineDbTypes.generated.h"

/**
 * Naming note: the conversation director (US-AUD-03) already owns `FTNWKLineRecord` in
 * `Conversation/TNWKConversationTypes.h` as the per-language view it plays. This file holds the database's own
 * compiled record, `FTNWKLineDbRecord`; `FTNWKLineDatabaseLineSource` converts one into the other.
 */

/** What a record is in the script. */
UENUM()
enum class ETNWKLineRecordKind : uint8
{
    /** An ordinary spoken line (`**SPEAKER:** text`). */
    Line,
    /** A spoken choice option (`> - **Option.** **AMOS:** ...`). */
    ChoiceOption,
    /** A line inside a `> **Variant, condition:**` block. */
    Variant,
    /** A writer's name variant of another line (Duarte after C2_05). Never scheduled directly. */
    NameVariant,
    /** A character's own resume line (DLG-03). */
    Bridge,
    /** A free-roam bark (DLG-12). */
    Bark
};

/**
 * How a line is delivered, as written in the script. Same values and order as the director's
 * `ETNWKLineDelivery`; kept separate so the database does not depend on director headers in flux.
 */
UENUM()
enum class ETNWKScriptDelivery : uint8
{
    Spoken,
    Whispered,
    Muttered,
    Shouted,
    CalledOut,
    ReadAloud,
    Sung
};

/** Recording status per line (one language until per-language status lands). */
UENUM()
enum class ETNWKRecordingStatus : uint8
{
    Draft,
    Locked,
    Temp,
    Recorded,
    Edited,
    Implemented,
    Approved,
    Stale
};

/** One compiled line. Records in a chunk are sorted by `IdHash`. */
USTRUCT()
struct TNWKAUDIO_API FTNWKLineDbRecord
{
    GENERATED_BODY()

    /** FNV-1a 64 of `LineId` (`TNWKLineHash::Hash`). Filled by `FTNWKLineChunk::Finalize`. */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    uint64 IdHash = 0;

    /** Stable ID `<context>_<speaker>_<sequence>`. Never reused, retired when deleted. */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    FName LineId;

    /** World-state person ID where one exists (`nell`), else the importer's slug (`road_man`). */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    FName Speaker;

    /** Scene in the script (`p01`). */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    FName SceneId;

    /** The bible's mission ID (`P01`), or None for free roam and barks. */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    FName MissionId;

    /** Subtitle localisation key. Keyed by line ID (US-AUD-02 gather). */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    FName TextKey;

    /**
     * Source-language subtitle with stage directions and `{pm}` removed. Prototype only: production text resolves
     * from `TextKey`, and the compiled `DA_Lines_<chunk>` asset drops this field to meet the 34 MB line budget.
     */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    FString SourceText;

    /** Performance directions kept out of the subtitle (for the `TEMP_` voice and actors). */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    TArray<FString> Directions;

    UPROPERTY(VisibleAnywhere, Category = "Line")
    ETNWKScriptDelivery Delivery = ETNWKScriptDelivery::Spoken;

    UPROPERTY(VisibleAnywhere, Category = "Line")
    ETNWKLineRecordKind Kind = ETNWKLineRecordKind::Line;

    UPROPERTY(VisibleAnywhere, Category = "Line")
    ETNWKRecordingStatus RecordingStatus = ETNWKRecordingStatus::Draft;

    /**
     * Phrase marks as UTF-16 offsets into `SourceText`, ascending: the end of each phrase (after its punctuation)
     * or a forced `{pm}`. Subtitles split here. Audio-time marks arrive per language with the alignment tool.
     */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    TArray<uint16> PhraseMarks;

    /** Quoted from the bible: locked, never re-worded by import. */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    bool bFixed = false;

    /** The speaker is not a person in `world-state/data/world.json` (supporting part). */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    bool bUnlistedSpeaker = false;

    /**
     * Variant condition exactly as the writer wrote it (`wages returned`). When `ConditionJson` is empty, the
     * database's `ConditionAliases` maps this phrase to world-state condition JSON.
     */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    FString VariantConditionText;

    /** World-state condition JSON (`common.schema.json#/$defs/condition`). Wins over the writer's phrase. */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    FString ConditionJson;

    /**
     * Handle from `ITNWKLineConditionSource::Compile`, set by `UTNWKLineDatabase` on the game thread when the chunk
     * is installed or the source changes. INDEX_NONE for unconditioned lines and for conditions that failed.
     */
    UPROPERTY(Transient)
    int32 ConditionHandle = INDEX_NONE;

    /** Unused: availability is enforced by `UTNWKLineDatabase::IsLineAvailable`, so the director sees None. */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    FName ConditionId;

    /** Variant block within the chunk (lines of one `> **Variant, ...:**` paragraph share it), or INDEX_NONE. */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    int32 VariantGroup = INDEX_NONE;

    /** Index into the chunk's `Choices` for `ChoiceOption` lines, else INDEX_NONE. */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    int32 ChoiceIndex = INDEX_NONE;

    /** Option index inside that choice, else INDEX_NONE. */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    int32 ChoiceOptionIndex = INDEX_NONE;

    /** Option label as the script writes it (`Pay a token`). */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    FString ChoiceOptionLabel;

    /** Person this line names, for name-variant rules (`nell`). None when the line names nobody tagged. */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    FName NameTag;

    /** The writer's name variant (Duarte after C2_05), in the same chunk. None when there is none. */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    FName NameVariantId;

    /** Hash of `NameVariantId`, filled by `Finalize`; zero when there is none. */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    uint64 NameVariantHash = 0;

    /** Line number in the source script, for reports. */
    UPROPERTY(VisibleAnywhere, Category = "Line")
    int32 SourceLine = 0;

    /** True when the line plays only under a condition (JSON or the writer's phrase). */
    bool HasCondition() const { return !ConditionJson.IsEmpty() || !VariantConditionText.IsEmpty(); }
};

/** One player choice in a scene. At most three options; no timer, colour, icon or score is ever stored. */
USTRUCT()
struct TNWKAUDIO_API FTNWKLineDbChoice
{
    GENERATED_BODY()

    /** `<scene>_choice_<nn>` in script order (proposed ID form; the importer's tag write-back makes it stable). */
    UPROPERTY(VisibleAnywhere, Category = "Choice")
    FName ChoiceId;

    UPROPERTY(VisibleAnywhere, Category = "Choice")
    FName SceneId;

    /** The script's prompt (`how Amos clears the road`); a writer's note, not on-screen text. */
    UPROPERTY(VisibleAnywhere, Category = "Choice")
    FString Prompt;

    /** Option labels in script order. */
    UPROPERTY(VisibleAnywhere, Category = "Choice")
    TArray<FString> Options;

    /** First spoken line of each option, None when the option is an action without a line. Same size as `Options`. */
    UPROPERTY(VisibleAnywhere, Category = "Choice")
    TArray<FName> OptionLineIds;
};

/** A person a line can name, and the fact after which the writer's variant plays. */
USTRUCT()
struct TNWKAUDIO_API FTNWKNameVariantRule
{
    GENERATED_BODY()

    /** `FTNWKLineDbRecord::NameTag` this rule applies to (`nell`). */
    UPROPERTY(EditAnywhere, Category = "Name variant")
    FName NameTag;

    /** Fact read through `ITNWKLineStoryView::HasFact` (`nell.surname`). */
    UPROPERTY(EditAnywhere, Category = "Name variant")
    FName FactId;

    /** Mission that establishes the fact (`C2_05`). Documentation and lint only; the fact decides. */
    UPROPERTY(EditAnywhere, Category = "Name variant")
    FName EstablishedBy;
};

/**
 * One compiled chunk: a mission, companion arc, zone or bark set. Loaded and finalized off the game thread, then
 * installed read-only. Today one chunk per mission from `Saved/Dialogue/lines.json`; later `DA_Lines_<chunk>`.
 */
USTRUCT()
struct TNWKAUDIO_API FTNWKLineChunk
{
    GENERATED_BODY()

    /** Mission ID for mission chunks (`P01`); arc, zone or bark-set ID otherwise. */
    UPROPERTY(VisibleAnywhere, Category = "Chunk")
    FName ChunkId;

    UPROPERTY(VisibleAnywhere, Category = "Chunk")
    FName MissionId;

    UPROPERTY(VisibleAnywhere, Category = "Chunk")
    TArray<FName> SceneIds;

    /** Sorted by `IdHash` after `Finalize`. */
    UPROPERTY(VisibleAnywhere, Category = "Chunk")
    TArray<FTNWKLineDbRecord> Records;

    /** `Records[i].IdHash`, kept apart so a lookup touches 8 bytes per probe. */
    UPROPERTY(VisibleAnywhere, Category = "Chunk")
    TArray<uint64> SortedHashes;

    UPROPERTY(VisibleAnywhere, Category = "Chunk")
    TArray<FTNWKLineDbChoice> Choices;

    /** At most 65,535 lines per chunk (US-AUD-02 capacity headroom). */
    static constexpr int32 MaxLinesPerChunk = 65535;

    /**
     * Hashes every ID, sorts records, builds `SortedHashes`, links name variants, and checks IDs, duplicates,
     * hash collisions, phrase marks, choice sizes and the line limit. Safe on any thread; idempotent.
     * Returns false with every problem listed; a chunk that fails is never installed.
     */
    bool Finalize(TArray<FString>& OutProblems);

    /** Index into `Records` for a hash, or INDEX_NONE. */
    int32 FindIndexByHash(uint64 Hash) const { return FindSortedHash(SortedHashes, Hash); }

    const FTNWKLineDbRecord* FindByHash(uint64 Hash) const
    {
        const int32 Index = FindIndexByHash(Hash);
        return Index == INDEX_NONE ? nullptr : &Records[Index];
    }

    /** Binary search over an ascending hash array. */
    static int32 FindSortedHash(TConstArrayView<uint64> Sorted, uint64 Hash)
    {
        int32 Low = 0;
        int32 High = Sorted.Num();
        while (Low < High)
        {
            const int32 Mid = Low + ((High - Low) >> 1);
            if (Sorted[Mid] < Hash)
            {
                Low = Mid + 1;
            }
            else
            {
                High = Mid;
            }
        }
        return (Low < Sorted.Num() && Sorted[Low] == Hash) ? Low : INDEX_NONE;
    }
};
