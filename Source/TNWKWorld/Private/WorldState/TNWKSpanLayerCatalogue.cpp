#include "WorldState/TNWKSpanLayerCatalogue.h"

#include "Algo/Sort.h"
#include "WorldState/TNWKWorldLayerTags.h"
#include "WorldState/TNWKWorldStateLog.h"
#include "WorldState/TNWKWorldStateResolver.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

namespace TNWKSpanLayerCatalogue
{
    bool IsNameSegmentChar(TCHAR Char)
    {
        return FChar::IsAlnum(Char);
    }
}

bool UTNWKSpanLayerCatalogue::IsValidLayerName(FName LayerName)
{
    if (LayerName.IsNone())
    {
        return false;
    }
    const FString Text = LayerName.ToString();
    if (!Text.StartsWith(TEXT("L_"), ESearchCase::CaseSensitive))
    {
        return false;
    }

    // L_<Area>_<State>: Area is one or more letters or digits; State is letters, digits and underscores, not empty.
    int32 Index = 2;
    const int32 AreaStart = Index;
    while (Index < Text.Len() && TNWKSpanLayerCatalogue::IsNameSegmentChar(Text[Index]))
    {
        ++Index;
    }
    if (Index == AreaStart || Index >= Text.Len() || Text[Index] != TEXT('_'))
    {
        return false;
    }
    ++Index;
    if (Index >= Text.Len())
    {
        return false;
    }
    bool bHasStateChar = false;
    for (; Index < Text.Len(); ++Index)
    {
        const TCHAR Char = Text[Index];
        if (TNWKSpanLayerCatalogue::IsNameSegmentChar(Char))
        {
            bHasStateChar = true;
        }
        else if (Char != TEXT('_'))
        {
            return false;
        }
    }
    return bHasStateChar;
}

bool UTNWKSpanLayerCatalogue::BuildSortedRows(
    TConstArrayView<FName> MissionOrder,
    TConstArrayView<FTNWKSpanLayerRow> AuthoredRows,
    TArray<FTNWKSpanLayerRow>& OutSortedRows,
    TArray<FString>& OutErrors)
{
    const int32 ErrorsBefore = OutErrors.Num();
    OutSortedRows.Reset(AuthoredRows.Num());

    if (MissionOrder.IsEmpty())
    {
        OutErrors.Add(TEXT("span-layer catalogue: RequiredMissionOrder is empty, so no span bound can be read"));
    }

    TSet<FName> SeenNames;
    for (int32 RowIndex = 0; RowIndex < AuthoredRows.Num(); ++RowIndex)
    {
        FTNWKSpanLayerRow Row = AuthoredRows[RowIndex];
        const FString Where = Row.Name.IsNone()
            ? FString::Printf(TEXT("catalogue row %d"), RowIndex)
            : FString::Printf(TEXT("catalogue row %s"), *Row.Name.ToString());

        if (!IsValidLayerName(Row.Name))
        {
            OutErrors.Add(FString::Printf(TEXT("%s: name does not follow L_<Area>_<State>"), *Where));
        }
        bool bAlreadySeen = false;
        SeenNames.Add(Row.Name, &bAlreadySeen);
        if (bAlreadySeen)
        {
            OutErrors.Add(FString::Printf(TEXT("%s: duplicate layer name"), *Where));
        }

        const FGameplayTag GroupRoot = TNWKWorldTags::LayerGroup;
        if (!Row.Group.IsValid() || !Row.Group.MatchesTag(GroupRoot) || Row.Group == GroupRoot)
        {
            OutErrors.Add(FString::Printf(TEXT("%s: group '%s' is not a tag under World.Layer.Group"), *Where, *Row.Group.ToString()));
        }

        if (!FTNWKBeatPosition::TryParse(Row.FromText, MissionOrder, Row.From))
        {
            OutErrors.Add(FString::Printf(TEXT("%s: span start '%s' is not a required mission, M+ or END"), *Where, *Row.FromText));
        }
        if (!FTNWKBeatPosition::TryParse(Row.ToText, MissionOrder, Row.To))
        {
            OutErrors.Add(FString::Printf(TEXT("%s: span end '%s' is not a required mission, M+ or END"), *Where, *Row.ToText));
        }
        if (Row.From.IsValid() && Row.To.IsValid() && !(Row.From < Row.To))
        {
            OutErrors.Add(FString::Printf(TEXT("%s: span [%s, %s) is empty"), *Where, *Row.FromText, *Row.ToText));
        }

        for (const FTNWKLayerPredicateTerm& Term : Row.Predicate.AllOf)
        {
            if (Term.Key.IsNone())
            {
                OutErrors.Add(FString::Printf(TEXT("%s: predicate term has no flag or fact key"), *Where));
            }
            if (!Term.IsFactTerm() && Term.Value.IsNone())
            {
                OutErrors.Add(FString::Printf(TEXT("%s: predicate term on flag '%s' has no value"), *Where, *Term.Key.ToString()));
            }
        }

        OutSortedRows.Add(MoveTemp(Row));
    }

    Algo::Sort(OutSortedRows, [](const FTNWKSpanLayerRow& A, const FTNWKSpanLayerRow& B)
    {
        if (A.From.Ordinal != B.From.Ordinal)
        {
            return A.From.Ordinal < B.From.Ordinal;
        }
        return A.Name.LexicalLess(B.Name);
    });

    TArray<FTNWKExclusivityViolation> Violations;
    FWorldStateResolver::FindExclusivityViolations(OutSortedRows, Violations);
    for (const FTNWKExclusivityViolation& Violation : Violations)
    {
        OutErrors.Add(Violation.Describe(MissionOrder));
    }

    return OutErrors.Num() == ErrorsBefore;
}

bool UTNWKSpanLayerCatalogue::Rebuild(TArray<FString>* OutErrors)
{
    TArray<FString> Errors;
    TArray<FTNWKSpanLayerRow> Sorted;
    const bool bOk = BuildSortedRows(RequiredMissionOrder, Rows, Sorted, Errors);

    SortedRows.Reset();
    SortedIndexByName.Reset();
    bBuilt = bOk;
    if (bOk)
    {
        SortedRows = MoveTemp(Sorted);
        SortedIndexByName.Reserve(SortedRows.Num());
        for (int32 Index = 0; Index < SortedRows.Num(); ++Index)
        {
            SortedIndexByName.Add(SortedRows[Index].Name, Index);
        }
    }
    else
    {
        for (const FString& Error : Errors)
        {
            UE_LOG(LogTNWKWorldState, Error, TEXT("%s: %s"), *GetPathName(), *Error);
        }
    }

    if (OutErrors)
    {
        OutErrors->Append(Errors);
    }
    return bOk;
}

const FTNWKSpanLayerRow* UTNWKSpanLayerCatalogue::FindRow(FName LayerName) const
{
    const int32* Index = SortedIndexByName.Find(LayerName);
    return Index ? &SortedRows[*Index] : nullptr;
}

void UTNWKSpanLayerCatalogue::PostLoad()
{
    Super::PostLoad();
    Rebuild();
}

#if WITH_EDITOR
void UTNWKSpanLayerCatalogue::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
    Super::PostEditChangeProperty(PropertyChangedEvent);
    TArray<FString> Ignored;
    TArray<FTNWKSpanLayerRow> Sorted;
    // Quietly rebuild while authoring; IsDataValid reports problems on save and in validation.
    bBuilt = BuildSortedRows(RequiredMissionOrder, Rows, Sorted, Ignored);
    SortedRows.Reset();
    SortedIndexByName.Reset();
    if (bBuilt)
    {
        SortedRows = MoveTemp(Sorted);
        for (int32 Index = 0; Index < SortedRows.Num(); ++Index)
        {
            SortedIndexByName.Add(SortedRows[Index].Name, Index);
        }
    }
}

EDataValidationResult UTNWKSpanLayerCatalogue::IsDataValid(FDataValidationContext& Context) const
{
    EDataValidationResult Result = Super::IsDataValid(Context);

    TArray<FString> Errors;
    TArray<FTNWKSpanLayerRow> Sorted;
    if (!BuildSortedRows(RequiredMissionOrder, Rows, Sorted, Errors))
    {
        for (const FString& Error : Errors)
        {
            Context.AddError(FText::FromString(Error));
        }
        return EDataValidationResult::Invalid;
    }

    for (const FTNWKSpanLayerRow& Row : Sorted)
    {
        if (Row.Layer.IsNull())
        {
            Context.AddWarning(FText::FromString(FString::Printf(TEXT("%s: not built (no Data Layer asset yet)"), *Row.Name.ToString())));
        }
    }
    return Result == EDataValidationResult::Invalid ? Result : EDataValidationResult::Valid;
}
#endif
