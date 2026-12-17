// The Names We Keep: unofficial fan concept. Reference loader for `Saved/Dialogue/lines.json` (US-AUD-02).
#pragma once

#include "CoreMinimal.h"
#include "HAL/CriticalSection.h"
#include "Lines/TNWKLineChunkProvider.h"
#include "Lines/TNWKLineDbTypes.h"

/** Counts over a whole script, for the import tests and reports (US-AUD-02 criterion 1). */
struct FTNWKLineScriptSummary
{
    int32 Scenes = 0;
    int32 Lines = 0;
    int32 Choices = 0;
    int32 ChoiceOptionLines = 0;
    /** Lines inside variant blocks. */
    int32 VariantLines = 0;
    /** Variant blocks that contain at least one spoken line. */
    int32 SpokenVariantGroups = 0;
    /** Length of the file's top-level `variants` array when present (every block, spoken or not), else INDEX_NONE. */
    int32 DeclaredVariants = INDEX_NONE;
    int32 FixedLines = 0;
    int32 Speakers = 0;
    int32 UnlistedSpeakers = 0;
    /** Lines whose subtitle is longer than `TNWKSubtitle::MaxCharsPerPage`. */
    int32 LongSubtitles = 0;
};

/**
 * Reads the reference line database written by `node tools/import-screenplay.js` and serves one chunk per mission.
 * Interim: the C++ screenplay importer on US-TLS-01's framework replaces this with compiled assets.
 *
 * Fields read per line: `id`, `scene`, `mission`, `speaker`, `subtitle`, `directions`, `fixed`, `phraseMarks`,
 * `source`, `kind` (`line`, `choice`, `variant`), `unlistedSpeaker`, `choicePrompt`, `option`, `condition`.
 * Optional fields the importer does not write yet (proposed for it): `delivery` (an `ETNWKScriptDelivery` name),
 * `nameTag` and `nameVariant` on a line that names someone, `kind: "nameVariant"` on the writer's variant,
 * `conditionJson` (a world-state condition, as an object or a string) and a top-level `variants` array listing
 * every variant block.
 *
 * The file is parsed once, on the first call from any thread, under a lock; afterwards every call is read-only.
 */
class TNWKAUDIO_API FTNWKLinesJsonProvider final : public ITNWKLineChunkProvider
{
public:
    /** `Saved/Dialogue/lines.json` under the project folder. */
    static FString DefaultPath();

    explicit FTNWKLinesJsonProvider(FString InPath = DefaultPath());

    /** Parses now (if not yet) and returns false with the problems when the file is missing or breaks a rule. */
    bool Load(FString& OutError) const;

    /** Parses JSON text directly (tests, tools). Replaces anything loaded. */
    bool LoadFromString(const FString& JsonText, FString& OutError);

    /** Valid after a successful `Load`. */
    FTNWKLineScriptSummary GetSummary() const;

    const FString& GetPath() const { return Path; }

    virtual bool BuildChunk(FName ChunkId, FTNWKLineChunk& OutChunk, FString& OutError) const override;
    virtual void GetChunkIds(TArray<FName>& OutChunkIds) const override;

private:
    bool EnsureParsedLocked(FString& OutError) const;
    bool ParseLocked(const FString& JsonText, FString& OutError) const;

    FString Path;
    mutable FCriticalSection Lock;
    mutable bool bParsed = false;
    mutable bool bParseSucceeded = false;
    mutable FString ParseError;
    mutable TArray<FName> ChunkOrder;
    mutable TMap<FName, FTNWKLineChunk> Chunks;
    mutable FTNWKLineScriptSummary Summary;
};
