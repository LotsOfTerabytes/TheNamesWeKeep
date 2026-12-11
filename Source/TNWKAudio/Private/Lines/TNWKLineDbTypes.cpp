// The Names We Keep: unofficial fan concept. Chunk finalize: hashing, sorting and checks (US-AUD-02).
#include "Lines/TNWKLineDbTypes.h"

#include "Lines/TNWKLineHash.h"

namespace TNWKLineDbTypesPrivate
{
    FString DescribeLine(const FTNWKLineDbRecord& Record)
    {
        return FString::Printf(TEXT("%s (source line %d)"), *Record.LineId.ToString(), Record.SourceLine);
    }
}

bool FTNWKLineChunk::Finalize(TArray<FString>& OutProblems)
{
    const int32 ProblemsBefore = OutProblems.Num();
    const FString ChunkName = ChunkId.ToString();

    if (Records.Num() > MaxLinesPerChunk)
    {
        OutProblems.Add(FString::Printf(TEXT("%s: %d lines, above the %d-line chunk limit"), *ChunkName, Records.Num(), MaxLinesPerChunk));
    }

    for (FTNWKLineDbRecord& Record : Records)
    {
        TStringBuilder<128> IdText;
        Record.LineId.AppendString(IdText);
        if (Record.LineId.IsNone() || !TNWKLineHash::IsValidLineId(IdText.ToView()))
        {
            OutProblems.Add(FString::Printf(TEXT("%s: line ID '%s' is not lower-case ASCII letters, digits and underscores"), *ChunkName, IdText.ToString()));
        }
        Record.IdHash = TNWKLineHash::Hash(IdText.ToView());
        if (Record.IdHash == 0)
        {
            OutProblems.Add(FString::Printf(TEXT("%s: %s hashes to zero, which is reserved"), *ChunkName, *TNWKLineDbTypesPrivate::DescribeLine(Record)));
        }
        if (Record.TextKey.IsNone())
        {
            Record.TextKey = Record.LineId;
        }
        if (Record.Speaker.IsNone())
        {
            OutProblems.Add(FString::Printf(TEXT("%s: %s has no speaker"), *ChunkName, *TNWKLineDbTypesPrivate::DescribeLine(Record)));
        }
        if (Record.SourceText.IsEmpty())
        {
            OutProblems.Add(FString::Printf(TEXT("%s: %s has no subtitle"), *ChunkName, *TNWKLineDbTypesPrivate::DescribeLine(Record)));
        }

        int32 Previous = 0;
        for (const uint16 Mark : Record.PhraseMarks)
        {
            if (Mark < Previous || Mark > Record.SourceText.Len())
            {
                OutProblems.Add(FString::Printf(TEXT("%s: %s has phrase mark %d out of order or past the text"), *ChunkName, *TNWKLineDbTypesPrivate::DescribeLine(Record), static_cast<int32>(Mark)));
                break;
            }
            Previous = Mark;
        }

        if (Record.ChoiceIndex != INDEX_NONE && !Choices.IsValidIndex(Record.ChoiceIndex))
        {
            OutProblems.Add(FString::Printf(TEXT("%s: %s points at a missing choice"), *ChunkName, *TNWKLineDbTypesPrivate::DescribeLine(Record)));
        }
        Record.NameVariantHash = Record.NameVariantId.IsNone() ? 0 : TNWKLineHash::Hash(Record.NameVariantId);
    }

    Records.Sort([](const FTNWKLineDbRecord& A, const FTNWKLineDbRecord& B) { return A.IdHash < B.IdHash; });

    SortedHashes.Reset(Records.Num());
    for (int32 Index = 0; Index < Records.Num(); ++Index)
    {
        const FTNWKLineDbRecord& Record = Records[Index];
        if (Index > 0 && Records[Index - 1].IdHash == Record.IdHash)
        {
            const FTNWKLineDbRecord& Other = Records[Index - 1];
            OutProblems.Add(Other.LineId == Record.LineId
                ? FString::Printf(TEXT("%s: duplicate line ID %s"), *ChunkName, *TNWKLineDbTypesPrivate::DescribeLine(Record))
                : FString::Printf(TEXT("%s: hash collision between %s and %s"), *ChunkName, *TNWKLineDbTypesPrivate::DescribeLine(Other), *TNWKLineDbTypesPrivate::DescribeLine(Record)));
        }
        SortedHashes.Add(Record.IdHash);
    }

    // Name variants live in the same chunk, belong to the same speaker and are never themselves tagged.
    for (const FTNWKLineDbRecord& Record : Records)
    {
        if (Record.NameVariantHash == 0)
        {
            continue;
        }
        if (Record.NameTag.IsNone())
        {
            OutProblems.Add(FString::Printf(TEXT("%s: %s has a name variant but no name tag"), *ChunkName, *TNWKLineDbTypesPrivate::DescribeLine(Record)));
        }
        const FTNWKLineDbRecord* Variant = FindByHash(Record.NameVariantHash);
        if (Variant == nullptr)
        {
            OutProblems.Add(FString::Printf(TEXT("%s: %s names variant %s, which is not in the chunk"), *ChunkName, *TNWKLineDbTypesPrivate::DescribeLine(Record), *Record.NameVariantId.ToString()));
        }
        else if (Variant->Kind != ETNWKLineRecordKind::NameVariant || Variant->Speaker != Record.Speaker || Variant->NameVariantHash != 0)
        {
            OutProblems.Add(FString::Printf(TEXT("%s: name variant %s must be a nameVariant line by %s with no variant of its own"), *ChunkName, *TNWKLineDbTypesPrivate::DescribeLine(*Variant), *Record.Speaker.ToString()));
        }
    }

    for (FTNWKLineDbChoice& Choice : Choices)
    {
        if (Choice.Options.Num() < 2 || Choice.Options.Num() > 3)
        {
            OutProblems.Add(FString::Printf(TEXT("%s: choice %s has %d options (2 or 3 allowed)"), *ChunkName, *Choice.ChoiceId.ToString(), Choice.Options.Num()));
        }
        Choice.OptionLineIds.SetNum(Choice.Options.Num());
    }

    return OutProblems.Num() == ProblemsBefore;
}
