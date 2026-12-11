#include "WorldState/TNWKWorldStateResolver.h"

#include "Algo/BinarySearch.h"
#include "Algo/Sort.h"
#include "TNWKLog.h"
#include "Templates/TypeHash.h"
#include "WorldState/TNWKSpanLayerCatalogue.h"
#include "WorldState/TNWKWorldLayerTags.h"
#include "WorldState/TNWKWorldStateLog.h"

DECLARE_CYCLE_STAT(TEXT("World state resolve"), STAT_TNWKWorldStateResolve, STATGROUP_TNWK);

namespace TNWKWorldStateResolver
{
    /** One flag or fact a pair of predicates reads, with every value worth trying. */
    struct FKeyDomain
    {
        FName Key;
        bool bFact = false;
        /** The values the predicates name, then one value they do not name. Index Values.Num() means unset. */
        TArray<FName, TInlineAllocator<4>> Values;
    };

    using FKeyDomains = TArray<FKeyDomain, TInlineAllocator<8>>;

    const FName& OtherValue()
    {
        static const FName Other(TEXT("<any other value>"));
        return Other;
    }

    void AddDomainTerms(const FTNWKLayerPredicate& Predicate, FKeyDomains& Domains)
    {
        for (const FTNWKLayerPredicateTerm& Term : Predicate.AllOf)
        {
            const bool bFact = Term.IsFactTerm();
            FKeyDomain* Domain = Domains.FindByPredicate([&Term, bFact](const FKeyDomain& Candidate)
            {
                return Candidate.Key == Term.Key && Candidate.bFact == bFact;
            });
            if (!Domain)
            {
                Domain = &Domains.AddDefaulted_GetRef();
                Domain->Key = Term.Key;
                Domain->bFact = bFact;
            }
            if (!Term.Value.IsNone())
            {
                Domain->Values.AddUnique(Term.Value);
            }
        }
    }

    FString DescribeCombination(const FKeyDomains& Domains, TConstArrayView<int32> Digits)
    {
        FString Text;
        for (int32 Index = 0; Index < Domains.Num(); ++Index)
        {
            if (Index > 0)
            {
                Text += TEXT(", ");
            }
            const FKeyDomain& Domain = Domains[Index];
            const int32 Digit = Digits[Index];
            Text += Domain.bFact ? TEXT("fact ") : TEXT("");
            Text += Domain.Key.ToString();
            Text += TEXT("=");
            Text += Digit < Domain.Values.Num() ? Domain.Values[Digit].ToString() : FString(TEXT("unset"));
        }
        return Text;
    }

    void ReportViolation(const FTNWKExclusivityViolation& Violation, const FTNWKResolveOptions& Options)
    {
        if (Options.OutViolations)
        {
            Options.OutViolations->Add(Violation);
            return;
        }
#if !UE_BUILD_SHIPPING
        const FString Message = Violation.Describe(Options.MissionOrder);
        UE_LOG(LogTNWKWorldState, Error, TEXT("%s"), *Message);
        ensureMsgf(false, TEXT("%s"), *Message);
#else
        (void)Violation;
#endif
    }
}

void FResolvedWorldState::RecomputeHash()
{
    uint32 Combined = 0x9E3779B9u;
    for (const FName& Name : SpanLayers)
    {
        Combined = HashCombineFast(Combined, GetTypeHash(Name));
    }
    Combined = HashCombineFast(Combined, static_cast<uint32>(SpanLayers.Num()));
    for (const FName& Name : SeasonLayers)
    {
        Combined = HashCombineFast(Combined, GetTypeHash(Name));
    }
    Hash = HashCombineFast(Combined, static_cast<uint32>(SeasonLayers.Num()));
}

void FTNWKLeafSeasonLayerSource::GetSeasonLayers(const ITNWKLayerPredicateContext& Story, TArray<FName, TInlineAllocator<4>>& OutLayers) const
{
    static const FName Leaf(TEXT("S_Leaf"));
    OutLayers.Add(Leaf);
}

FString FTNWKExclusivityViolation::Describe(TConstArrayView<FName> MissionOrder) const
{
    FString Text = FString::Printf(
        TEXT("exclusivity group %s: %s and %s are both active at [%s, %s)"),
        *TNWKWorldTags::LayerGroupShortName(Group),
        *LayerA.ToString(),
        *LayerB.ToString(),
        *SharedFrom.ToString(MissionOrder),
        *SharedTo.ToString(MissionOrder));
    if (!Condition.IsEmpty())
    {
        Text += TEXT(" when ");
        Text += Condition;
    }
    return Text;
}

FResolvedWorldState FWorldStateResolver::Resolve(
    TConstArrayView<FTNWKSpanLayerRow> SortedRows,
    FTNWKBeatPosition Position,
    const ITNWKLayerPredicateContext& Story,
    const FTNWKResolveOptions& Options)
{
    SCOPE_CYCLE_COUNTER(STAT_TNWKWorldStateResolve);

    FResolvedWorldState Result;
    Result.Position = Position;

    if (Position.IsValid())
    {
        // Rows are sorted by From: only rows before the first From > Position can contain it.
        const int32 CandidateCount = Algo::UpperBoundBy(SortedRows, Position.Ordinal,
            [](const FTNWKSpanLayerRow& Row) { return Row.From.Ordinal; });

        TArray<int32, TInlineAllocator<32>> Active;
        for (int32 Index = 0; Index < CandidateCount; ++Index)
        {
            const FTNWKSpanLayerRow& Row = SortedRows[Index];
            if (Position < Row.To && Row.Predicate.Evaluate(Story))
            {
                Active.Add(Index);
            }
        }

        // Runtime exclusivity assertion: at most one active layer per group.
        for (int32 First = 0; First < Active.Num(); ++First)
        {
            const FTNWKSpanLayerRow& RowA = SortedRows[Active[First]];
            for (int32 Second = First + 1; Second < Active.Num(); ++Second)
            {
                const FTNWKSpanLayerRow& RowB = SortedRows[Active[Second]];
                if (RowA.Group != RowB.Group)
                {
                    continue;
                }
                FTNWKExclusivityViolation Violation;
                Violation.Group = RowA.Group;
                Violation.LayerA = RowA.Name;
                Violation.LayerB = RowB.Name;
                Violation.SharedFrom = RowA.From < RowB.From ? RowB.From : RowA.From;
                Violation.SharedTo = RowA.To < RowB.To ? RowA.To : RowB.To;
                Violation.Condition = FString::Printf(TEXT("resolved at %s"), *Position.ToString(Options.MissionOrder));
                TNWKWorldStateResolver::ReportViolation(Violation, Options);
            }
        }

        for (const int32 Index : Active)
        {
            Result.SpanLayers.Add(SortedRows[Index].Name);
        }
        Algo::Sort(Result.SpanLayers, FNameLexicalLess());
    }

    if (Options.Seasons)
    {
        Options.Seasons->GetSeasonLayers(Story, Result.SeasonLayers);
        Algo::Sort(Result.SeasonLayers, FNameLexicalLess());
    }

    Result.RecomputeHash();
    return Result;
}

FResolvedWorldState FWorldStateResolver::Resolve(
    const UTNWKSpanLayerCatalogue& Catalogue,
    FTNWKBeatPosition Position,
    const ITNWKLayerPredicateContext& Story,
    const ITNWKSeasonLayerSource* Seasons)
{
    UE_CLOG(!Catalogue.IsBuilt(), LogTNWKWorldState, Warning,
        TEXT("%s is not built (bad rows or no Rebuild); resolving with no span layers."), *Catalogue.GetPathName());

    FTNWKResolveOptions Options;
    Options.Seasons = Seasons;
    Options.MissionOrder = Catalogue.RequiredMissionOrder;
    return Resolve(Catalogue.GetSortedRows(), Position, Story, Options);
}

void FWorldStateResolver::FindExclusivityViolations(TConstArrayView<FTNWKSpanLayerRow> SortedRows, TArray<FTNWKExclusivityViolation>& OutViolations)
{
    using namespace TNWKWorldStateResolver;

    for (int32 First = 0; First < SortedRows.Num(); ++First)
    {
        const FTNWKSpanLayerRow& RowA = SortedRows[First];
        for (int32 Second = First + 1; Second < SortedRows.Num(); ++Second)
        {
            const FTNWKSpanLayerRow& RowB = SortedRows[Second];
            if (!RowA.Group.IsValid() || RowA.Group != RowB.Group)
            {
                continue;
            }
            const FTNWKBeatPosition SharedFrom = RowA.From < RowB.From ? RowB.From : RowA.From;
            const FTNWKBeatPosition SharedTo = RowA.To < RowB.To ? RowA.To : RowB.To;
            if (!SharedFrom.IsValid() || !(SharedFrom < SharedTo))
            {
                continue;
            }

            FKeyDomains Domains;
            AddDomainTerms(RowA.Predicate, Domains);
            AddDomainTerms(RowB.Predicate, Domains);

            int64 Combinations = 1;
            for (FKeyDomain& Domain : Domains)
            {
                Domain.Values.Add(OtherValue());
                Combinations *= Domain.Values.Num() + 1; // + unset
                Combinations = FMath::Min(Combinations, MaxCombinationsPerPair + 1);
            }

            FTNWKExclusivityViolation Violation;
            Violation.Group = RowA.Group;
            Violation.LayerA = RowA.Name;
            Violation.LayerB = RowB.Name;
            Violation.SharedFrom = SharedFrom;
            Violation.SharedTo = SharedTo;

            if (Combinations > MaxCombinationsPerPair)
            {
                Violation.Condition = TEXT("their predicates read too many values to check exhaustively; simplify them");
                OutViolations.Add(MoveTemp(Violation));
                continue;
            }

            FTNWKStaticLayerPredicateContext Context;
            Context.Position = SharedFrom;
            TArray<int32, TInlineAllocator<8>> Digits;
            Digits.SetNumZeroed(Domains.Num());
            TArray<FString> BothActive;

            for (int64 Combination = 0; Combination < Combinations; ++Combination)
            {
                Context.Flags.Reset();
                Context.Facts.Reset();
                for (int32 Index = 0; Index < Domains.Num(); ++Index)
                {
                    const FKeyDomain& Domain = Domains[Index];
                    if (Digits[Index] < Domain.Values.Num())
                    {
                        (Domain.bFact ? Context.Facts : Context.Flags).Add(Domain.Key, Domain.Values[Digits[Index]]);
                    }
                }

                if (RowA.Predicate.Evaluate(Context) && RowB.Predicate.Evaluate(Context))
                {
                    BothActive.Add(DescribeCombination(Domains, Digits));
                }

                for (int32 Index = 0; Index < Domains.Num(); ++Index)
                {
                    if (++Digits[Index] <= Domains[Index].Values.Num())
                    {
                        break;
                    }
                    Digits[Index] = 0;
                }
            }

            if (!BothActive.IsEmpty())
            {
                Violation.Condition = Domains.IsEmpty() ? FString() : FString::Join(BothActive, TEXT("; "));
                OutViolations.Add(MoveTemp(Violation));
            }
        }
    }
}
