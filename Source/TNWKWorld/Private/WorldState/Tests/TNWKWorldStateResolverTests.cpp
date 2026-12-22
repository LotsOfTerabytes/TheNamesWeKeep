#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/Sort.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "WorldState/TNWKBeatPosition.h"
#include "WorldState/TNWKLayerPredicate.h"
#include "WorldState/TNWKSpanLayerCatalogue.h"
#include "WorldState/TNWKWorldChangePolicy.h"
#include "WorldState/TNWKWorldLayerTags.h"
#include "WorldState/TNWKWorldStateResolver.h"

// Headless: no world, no map, no rendering. Runs in the editor, a commandlet, or a -nullrhi game.
#define TNWK_WORLD_RESOLVER_TEST_FLAGS \
    (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext \
        | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

namespace TNWKWorldResolverTests
{
    /** A short required-mission order for the seeded tests (the golden test reads the real order from its fixture). */
    TArray<FName> ShortMissionOrder()
    {
        return {
            FName(TEXT("P01")), FName(TEXT("P02")), FName(TEXT("C1_01")), FName(TEXT("C1_02")),
            FName(TEXT("C1_03")), FName(TEXT("C1_04")), FName(TEXT("C1_05"))
        };
    }

    FTNWKSpanLayerRow MakeRow(const TCHAR* Name, const TCHAR* Group, const TCHAR* From, const TCHAR* To)
    {
        FTNWKSpanLayerRow Row;
        Row.Name = FName(Name);
        Row.Group = TNWKWorldTags::FindLayerGroup(Group);
        Row.FromText = From;
        Row.ToText = To;
        return Row;
    }

    /** A row with its bounds already parsed, for checks that skip BuildSortedRows. */
    FTNWKSpanLayerRow MakeParsedRow(TConstArrayView<FName> Order, const TCHAR* Name, const TCHAR* Group, const TCHAR* From, const TCHAR* To)
    {
        FTNWKSpanLayerRow Row = MakeRow(Name, Group, From, To);
        FTNWKBeatPosition::TryParse(Row.FromText, Order, Row.From);
        FTNWKBeatPosition::TryParse(Row.ToText, Order, Row.To);
        return Row;
    }

    FTNWKLayerPredicateTerm MakeTerm(ETNWKLayerPredicateOp Op, const TCHAR* Key, const TCHAR* Value)
    {
        FTNWKLayerPredicateTerm Term;
        Term.Op = Op;
        Term.Key = FName(Key);
        Term.Value = Value ? FName(Value) : NAME_None;
        return Term;
    }

    /** A JSON scalar as the name the story context reports: strings as written, numbers and booleans as JSON text. */
    bool JsonScalarToName(const TSharedPtr<FJsonValue>& Value, FName& OutName)
    {
        if (!Value.IsValid() || Value->IsNull())
        {
            return false;
        }
        switch (Value->Type)
        {
        case EJson::String:
            OutName = FName(*Value->AsString());
            return true;
        case EJson::Boolean:
            OutName = FName(Value->AsBool() ? TEXT("true") : TEXT("false"));
            return true;
        case EJson::Number:
        {
            const double Number = Value->AsNumber();
            const FString Text = Number == FMath::RoundToDouble(Number)
                ? FString::Printf(TEXT("%lld"), static_cast<int64>(Number))
                : FString::SanitizeFloat(Number);
            OutName = FName(*Text);
            return true;
        }
        default:
            return false;
        }
    }

    /**
     * The fixture's world-state condition (`{ flag, eq }`, `{ not: … }`, `{ all: [...] }`, `{ fact[, eq] }`) as M1
     * predicate terms. `not` over `all` (an `any`) is outside the M1 form and fails the test.
     */
    bool ParsePredicate(const TSharedPtr<FJsonObject>& Node, bool bNegate, TArray<FTNWKLayerPredicateTerm>& OutTerms, FString& OutError)
    {
        if (!Node.IsValid())
        {
            OutError = TEXT("predicate is not an object");
            return false;
        }

        const TArray<TSharedPtr<FJsonValue>>* AllOf = nullptr;
        if (Node->TryGetArrayField(TEXT("all"), AllOf))
        {
            if (bNegate)
            {
                OutError = TEXT("'not' over 'all' is outside the M1 layer predicate form");
                return false;
            }
            for (const TSharedPtr<FJsonValue>& Item : *AllOf)
            {
                const TSharedPtr<FJsonObject>* Child = nullptr;
                if (!Item.IsValid() || !Item->TryGetObject(Child) || !ParsePredicate(*Child, false, OutTerms, OutError))
                {
                    if (OutError.IsEmpty())
                    {
                        OutError = TEXT("'all' holds a non-object");
                    }
                    return false;
                }
            }
            return true;
        }

        const TSharedPtr<FJsonObject>* Negated = nullptr;
        if (Node->TryGetObjectField(TEXT("not"), Negated))
        {
            return ParsePredicate(*Negated, !bNegate, OutTerms, OutError);
        }

        FString Key;
        if (Node->TryGetStringField(TEXT("flag"), Key))
        {
            FTNWKLayerPredicateTerm Term;
            Term.Op = bNegate ? ETNWKLayerPredicateOp::FlagNotEquals : ETNWKLayerPredicateOp::FlagEquals;
            Term.Key = FName(*Key);
            if (!JsonScalarToName(Node->TryGetField(TEXT("eq")), Term.Value))
            {
                OutError = FString::Printf(TEXT("flag '%s' predicate has no 'eq' (only flag equals and not-equals are in the M1 form)"), *Key);
                return false;
            }
            OutTerms.Add(Term);
            return true;
        }

        if (Node->TryGetStringField(TEXT("fact"), Key))
        {
            FTNWKLayerPredicateTerm Term;
            Term.Op = bNegate ? ETNWKLayerPredicateOp::FactIsNot : ETNWKLayerPredicateOp::FactIs;
            Term.Key = FName(*Key);
            JsonScalarToName(Node->TryGetField(TEXT("eq")), Term.Value); // optional
            OutTerms.Add(Term);
            return true;
        }

        OutError = TEXT("unsupported predicate (the M1 form reads flag eq, not, all and fact)");
        return false;
    }

    bool SameNames(TConstArrayView<FName> A, TConstArrayView<FName> B)
    {
        if (A.Num() != B.Num())
        {
            return false;
        }
        for (int32 Index = 0; Index < A.Num(); ++Index)
        {
            if (A[Index] != B[Index])
            {
                return false;
            }
        }
        return true;
    }

    FString JoinNames(TConstArrayView<FName> Names)
    {
        FString Text;
        for (const FName& Name : Names)
        {
            if (!Text.IsEmpty())
            {
                Text += TEXT(", ");
            }
            Text += Name.ToString();
        }
        return Text;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// TNWK.World.Resolver.Golden: every row of world-state/fixtures/layers-golden.json (US-WLD-02, criterion 1)
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWorldResolverGoldenTest, "TNWK.World.Resolver.Golden", TNWK_WORLD_RESOLVER_TEST_FLAGS)

bool FTNWKWorldResolverGoldenTest::RunTest(const FString& Parameters)
{
    using namespace TNWKWorldResolverTests;

    const FString SourcePath = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("world-state/fixtures/layers-golden.json")));
    const FString PackagedPath = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectContentDir(), TEXT("World/Fixtures/layers-golden.json")));
    const FString Path = IFileManager::Get().FileExists(*SourcePath) ? SourcePath : PackagedPath;
    FString Text;
    if (!FFileHelper::LoadFileToString(Text, *Path))
    {
        AddError(FString::Printf(TEXT("Cannot read %s or %s. Generate it with: node tools/layer-golden.js"), *SourcePath, *PackagedPath));
        return false;
    }

    TSharedPtr<FJsonObject> Root;
    const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
    if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
    {
        AddError(FString::Printf(TEXT("%s is not valid JSON."), *Path));
        return false;
    }

    // ---- positions: END = 2N ----
    const TSharedPtr<FJsonObject>* Positions = nullptr;
    int32 EndOrdinal = 0;
    if (!Root->TryGetObjectField(TEXT("positions"), Positions) || !(*Positions)->TryGetNumberField(TEXT("END"), EndOrdinal)
        || EndOrdinal <= 0 || EndOrdinal % 2 != 0)
    {
        AddError(TEXT("Fixture has no valid positions.END."));
        return false;
    }
    const int32 MissionCount = EndOrdinal / 2;

    const TArray<TSharedPtr<FJsonValue>>* GoldenRows = nullptr;
    if (!Root->TryGetArrayField(TEXT("rows"), GoldenRows) || GoldenRows->IsEmpty())
    {
        AddError(TEXT("Fixture has no rows."));
        return false;
    }

    // ---- required-mission order: the label of every running position (even ordinal) is its mission ID ----
    TArray<FName> MissionOrder;
    MissionOrder.SetNum(MissionCount);
    for (const TSharedPtr<FJsonValue>& RowValue : *GoldenRows)
    {
        const TSharedPtr<FJsonObject> Row = RowValue.IsValid() ? RowValue->AsObject() : TSharedPtr<FJsonObject>();
        int32 Index = INDEX_NONE;
        FString Label;
        if (!Row.IsValid() || !Row->TryGetNumberField(TEXT("index"), Index) || !Row->TryGetStringField(TEXT("position"), Label))
        {
            AddError(TEXT("A fixture row has no index or position."));
            return false;
        }
        if (Index >= 0 && Index < EndOrdinal && Index % 2 == 0)
        {
            MissionOrder[Index / 2] = FName(*Label);
        }
    }
    for (int32 Index = 0; Index < MissionCount; ++Index)
    {
        if (MissionOrder[Index].IsNone())
        {
            AddError(FString::Printf(TEXT("Fixture has no row for running position %d, so mission %d has no ID."), 2 * Index, Index));
            return false;
        }
    }

    // ---- catalogue: the fixture's copy of the architecture catalogue, through the same parse as the asset ----
    const TArray<TSharedPtr<FJsonValue>>* CatalogueJson = nullptr;
    if (!Root->TryGetArrayField(TEXT("catalogue"), CatalogueJson) || CatalogueJson->IsEmpty())
    {
        AddError(TEXT("Fixture has no catalogue."));
        return false;
    }

    TArray<FTNWKSpanLayerRow> Authored;
    TMap<FName, TPair<int32, int32>> ExpectedBounds;
    for (const TSharedPtr<FJsonValue>& EntryValue : *CatalogueJson)
    {
        const TSharedPtr<FJsonObject> Entry = EntryValue.IsValid() ? EntryValue->AsObject() : TSharedPtr<FJsonObject>();
        FString Name;
        FString Group;
        FString From;
        FString To;
        int32 FromIndex = INDEX_NONE;
        int32 ToIndex = INDEX_NONE;
        if (!Entry.IsValid() || !Entry->TryGetStringField(TEXT("name"), Name) || !Entry->TryGetStringField(TEXT("group"), Group)
            || !Entry->TryGetStringField(TEXT("from"), From) || !Entry->TryGetStringField(TEXT("to"), To)
            || !Entry->TryGetNumberField(TEXT("fromIndex"), FromIndex) || !Entry->TryGetNumberField(TEXT("toIndex"), ToIndex))
        {
            AddError(TEXT("A catalogue entry is missing name, group, from, to, fromIndex or toIndex."));
            return false;
        }

        FTNWKSpanLayerRow Row;
        Row.Name = FName(*Name);
        Row.Group = TNWKWorldTags::FindLayerGroup(Group);
        Row.FromText = From;
        Row.ToText = To;
        if (!Row.Group.IsValid())
        {
            AddError(FString::Printf(TEXT("%s: group '%s' is not a native World.Layer.Group tag (add it to TNWKWorldLayerTags)."), *Name, *Group));
        }

        const TSharedPtr<FJsonObject>* Predicate = nullptr;
        if (Entry->TryGetObjectField(TEXT("predicate"), Predicate))
        {
            FString Error;
            if (!ParsePredicate(*Predicate, false, Row.Predicate.AllOf, Error))
            {
                AddError(FString::Printf(TEXT("%s: %s"), *Name, *Error));
            }
        }

        ExpectedBounds.Add(Row.Name, TPair<int32, int32>(FromIndex, ToIndex));
        Authored.Add(MoveTemp(Row));
    }
    if (HasAnyErrors())
    {
        return false;
    }

    TArray<FTNWKSpanLayerRow> SortedRows;
    TArray<FString> BuildErrors;
    if (!UTNWKSpanLayerCatalogue::BuildSortedRows(MissionOrder, Authored, SortedRows, BuildErrors))
    {
        for (const FString& Error : BuildErrors)
        {
            AddError(Error); // includes any exclusivity overlap, with both names and the shared positions
        }
        return false;
    }

    for (const FTNWKSpanLayerRow& Row : SortedRows)
    {
        const TPair<int32, int32>& Bounds = ExpectedBounds.FindChecked(Row.Name);
        TestEqual(FString::Printf(TEXT("%s parses '%s' to the fixture's fromIndex"), *Row.Name.ToString(), *Row.FromText), Row.From.Ordinal, Bounds.Key);
        TestEqual(FString::Printf(TEXT("%s parses '%s' to the fixture's toIndex"), *Row.Name.ToString(), *Row.ToText), Row.To.Ordinal, Bounds.Value);
    }

    // ---- every beat x flag-value row ----
    TArray<FTNWKExclusivityViolation> Violations;
    FTNWKResolveOptions Options;
    Options.OutViolations = &Violations;
    Options.MissionOrder = MissionOrder;

    FTNWKStaticLayerPredicateContext Context;
    int32 Checked = 0;
    int32 Mismatches = 0;
    constexpr int32 MaxReported = 20;

    for (const TSharedPtr<FJsonValue>& RowValue : *GoldenRows)
    {
        const TSharedPtr<FJsonObject> Row = RowValue->AsObject();
        int32 Index = INDEX_NONE;
        FString Label;
        Row->TryGetNumberField(TEXT("index"), Index);
        Row->TryGetStringField(TEXT("position"), Label);

        Context.Position = FTNWKBeatPosition(Index);
        Context.Flags.Reset();
        Context.Facts.Reset();

        FString FlagText;
        const TSharedPtr<FJsonObject>* Flags = nullptr;
        if (Row->TryGetObjectField(TEXT("flags"), Flags))
        {
            for (const auto& Flag : (*Flags)->Values)
            {
                FName Value;
                const bool bSet = JsonScalarToName(Flag.Value, Value);
                if (bSet)
                {
                    Context.Flags.Add(FName(*Flag.Key), Value);
                }
                FlagText += FString::Printf(TEXT("%s%s=%s"), FlagText.IsEmpty() ? TEXT("") : TEXT(", "), *Flag.Key, bSet ? *Value.ToString() : TEXT("unset"));
            }
        }

        TArray<FName> Expected;
        const TSharedPtr<FJsonObject>* Active = nullptr;
        if (Row->TryGetObjectField(TEXT("active"), Active))
        {
            for (const auto& Group : (*Active)->Values)
            {
                FString Names;
                if (Group.Value.IsValid() && Group.Value->TryGetString(Names))
                {
                    TArray<FString> Parts;
                    Names.ParseIntoArray(Parts, TEXT("+"), true);
                    for (FString& Part : Parts)
                    {
                        Part.TrimStartAndEndInline();
                        Expected.Add(FName(*Part));
                    }
                }
            }
        }
        Algo::Sort(Expected, FNameLexicalLess());

        const FString OwnLabel = Context.Position.ToString(MissionOrder);
        if (OwnLabel != Label)
        {
            AddError(FString::Printf(TEXT("Position %d: FBeatPosition labels it %s, the fixture %s."), Index, *OwnLabel, *Label));
        }

        Violations.Reset();
        const FResolvedWorldState Resolved = FWorldStateResolver::Resolve(SortedRows, Context.Position, Context, Options);
        ++Checked;

        for (const FTNWKExclusivityViolation& Violation : Violations)
        {
            AddError(FString::Printf(TEXT("%s (%s): %s"), *Label, *FlagText, *Violation.Describe(MissionOrder)));
        }
        if (!SameNames(Resolved.SpanLayers, Expected))
        {
            ++Mismatches;
            if (Mismatches <= MaxReported)
            {
                AddError(FString::Printf(TEXT("%s (%s): resolved [%s], golden [%s]."),
                    *Label, *FlagText, *JoinNames(Resolved.SpanLayers), *JoinNames(Expected)));
            }
        }
        if (!Resolved.SeasonLayers.IsEmpty())
        {
            AddError(FString::Printf(TEXT("%s: season layers resolved with no season source."), *Label));
        }
    }

    if (Mismatches > MaxReported)
    {
        AddError(FString::Printf(TEXT("%d of %d rows differ from the golden table (first %d shown)."), Mismatches, Checked, MaxReported));
    }
    AddInfo(FString::Printf(TEXT("Checked %d golden rows over %d positions and %d catalogue rows; %d mismatches."),
        Checked, EndOrdinal, SortedRows.Num(), Mismatches));
    return Mismatches == 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// TNWK.World.Resolver.Exclusivity: a seeded bad catalogue (US-WLD-02, criterion 2) and predicate-aware cases
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWorldResolverExclusivityTest, "TNWK.World.Resolver.Exclusivity", TNWK_WORLD_RESOLVER_TEST_FLAGS)

bool FTNWKWorldResolverExclusivityTest::RunTest(const FString& Parameters)
{
    using namespace TNWKWorldResolverTests;
    const TArray<FName> Order = ShortMissionOrder();

    // Two Mercy.Build layers overlapping on [C1_02, C1_04+).
    {
        const TArray<FTNWKSpanLayerRow> Authored = {
            MakeRow(TEXT("L_Test_BuildA"), TEXT("Mercy.Build"), TEXT("P01"), TEXT("C1_04+")),
            MakeRow(TEXT("L_Test_BuildB"), TEXT("Mercy.Build"), TEXT("C1_02"), TEXT("C1_05")),
            MakeRow(TEXT("L_Test_Press"), TEXT("Mercy.Press"), TEXT("P01"), TEXT("END"))
        };
        TArray<FTNWKSpanLayerRow> Sorted;
        TArray<FString> Errors;
        TestFalse(TEXT("A catalogue with overlapping Mercy.Build layers fails to build"),
            UTNWKSpanLayerCatalogue::BuildSortedRows(Order, Authored, Sorted, Errors));
        TestEqual(TEXT("Exactly one problem is reported"), Errors.Num(), 1);
        if (Errors.Num() == 1)
        {
            TestTrue(TEXT("The message names the first layer"), Errors[0].Contains(TEXT("L_Test_BuildA")));
            TestTrue(TEXT("The message names the second layer"), Errors[0].Contains(TEXT("L_Test_BuildB")));
            TestTrue(TEXT("The message gives the shared positions"), Errors[0].Contains(TEXT("[C1_02, C1_04+)")));
            AddInfo(Errors[0]);
        }

        TArray<FTNWKExclusivityViolation> Violations;
        FWorldStateResolver::FindExclusivityViolations(Sorted, Violations);
        if (TestEqual(TEXT("The static check finds one overlapping pair"), Violations.Num(), 1))
        {
            TestEqual(TEXT("Shared span starts at C1_02"), Violations[0].SharedFrom.ToString(Order), FString(TEXT("C1_02")));
            TestEqual(TEXT("Shared span ends at C1_04+"), Violations[0].SharedTo.ToString(Order), FString(TEXT("C1_04+")));
        }

        // The runtime assertion, reported instead of ensured because OutViolations is set.
        FTNWKStaticLayerPredicateContext Context;
        Context.Position = FTNWKBeatPosition::Running(4); // C1_03
        TArray<FTNWKExclusivityViolation> RuntimeViolations;
        FTNWKResolveOptions Options;
        Options.OutViolations = &RuntimeViolations;
        Options.MissionOrder = Order;
        const FResolvedWorldState Resolved = FWorldStateResolver::Resolve(Sorted, Context.Position, Context, Options);
        TestEqual(TEXT("The runtime check fires at C1_03"), RuntimeViolations.Num(), 1);
        TestEqual(TEXT("All three layers resolve at C1_03"), Resolved.SpanLayers.Num(), 3);

        Context.Position = FTNWKBeatPosition::Complete(5); // C1_04+: BuildA has ended
        RuntimeViolations.Reset();
        FWorldStateResolver::Resolve(Sorted, Context.Position, Context, Options);
        TestEqual(TEXT("No runtime violation at C1_04+"), RuntimeViolations.Num(), 0);
    }

    // Predicates: `= cooperative` and `!= elsewhere` overlap only when the flag is cooperative.
    {
        FTNWKSpanLayerRow Coop = MakeParsedRow(Order, TEXT("L_Test_Coop"), TEXT("Mercy.Build"), TEXT("C1_05+"), TEXT("END"));
        Coop.Predicate.AllOf.Add(MakeTerm(ETNWKLayerPredicateOp::FlagEquals, TEXT("c6_02.mercy_status"), TEXT("cooperative")));
        FTNWKSpanLayerRow NotLost = MakeParsedRow(Order, TEXT("L_Test_NotLost"), TEXT("Mercy.Build"), TEXT("C1_05+"), TEXT("END"));
        NotLost.Predicate.AllOf.Add(MakeTerm(ETNWKLayerPredicateOp::FlagNotEquals, TEXT("c6_02.mercy_status"), TEXT("elsewhere")));

        TArray<FTNWKExclusivityViolation> Violations;
        FWorldStateResolver::FindExclusivityViolations(TArray<FTNWKSpanLayerRow>{ Coop, NotLost }, Violations);
        if (TestEqual(TEXT("= cooperative and != elsewhere overlap"), Violations.Num(), 1))
        {
            TestTrue(TEXT("The overlap is under cooperative"), Violations[0].Condition.Contains(TEXT("c6_02.mercy_status=cooperative")));
            TestFalse(TEXT("Not when the flag is unset"), Violations[0].Condition.Contains(TEXT("unset")));
            AddInfo(Violations[0].Describe(Order));
        }
    }

    // Disjoint predicates never overlap: the three 1910 Mercy layers' form.
    {
        FTNWKSpanLayerRow Coop = MakeParsedRow(Order, TEXT("L_Test_Coop"), TEXT("Mercy.Build"), TEXT("C1_05+"), TEXT("END"));
        Coop.Predicate.AllOf.Add(MakeTerm(ETNWKLayerPredicateOp::FlagEquals, TEXT("c6_02.mercy_status"), TEXT("cooperative")));
        FTNWKSpanLayerRow Lease = MakeParsedRow(Order, TEXT("L_Test_Lease"), TEXT("Mercy.Build"), TEXT("C1_05+"), TEXT("END"));
        Lease.Predicate.AllOf.Add(MakeTerm(ETNWKLayerPredicateOp::FlagEquals, TEXT("c6_02.mercy_status"), TEXT("lease")));
        FTNWKSpanLayerRow Lost = MakeParsedRow(Order, TEXT("L_Test_Lost"), TEXT("Mercy.Build"), TEXT("C1_05+"), TEXT("END"));
        Lost.Predicate.AllOf.Add(MakeTerm(ETNWKLayerPredicateOp::FlagEquals, TEXT("c6_02.mercy_status"), TEXT("elsewhere")));
        FTNWKSpanLayerRow Fact = MakeParsedRow(Order, TEXT("L_Test_Fact"), TEXT("Road"), TEXT("P01"), TEXT("END"));
        Fact.Predicate.AllOf.Add(MakeTerm(ETNWKLayerPredicateOp::FactIs, TEXT("bea.died"), nullptr));
        FTNWKSpanLayerRow NoFact = MakeParsedRow(Order, TEXT("L_Test_NoFact"), TEXT("Road"), TEXT("P01"), TEXT("END"));
        NoFact.Predicate.AllOf.Add(MakeTerm(ETNWKLayerPredicateOp::FactIsNot, TEXT("bea.died"), nullptr));

        TArray<FTNWKExclusivityViolation> Violations;
        FWorldStateResolver::FindExclusivityViolations(TArray<FTNWKSpanLayerRow>{ Coop, Lease, Lost, Fact, NoFact }, Violations);
        TestEqual(TEXT("Disjoint flag values and a fact with its negation never overlap"), Violations.Num(), 0);
    }

    // Spans that only touch ([P01, C1_04+) then [C1_04+, END)) do not overlap.
    {
        TArray<FTNWKExclusivityViolation> Violations;
        FWorldStateResolver::FindExclusivityViolations(TArray<FTNWKSpanLayerRow>{
            MakeParsedRow(Order, TEXT("L_Test_Before"), TEXT("Mercy.Build"), TEXT("P01"), TEXT("C1_04+")),
            MakeParsedRow(Order, TEXT("L_Test_After"), TEXT("Mercy.Build"), TEXT("C1_04+"), TEXT("END"))
        }, Violations);
        TestEqual(TEXT("Touching spans [P01, C1_04+) and [C1_04+, END) do not overlap"), Violations.Num(), 0);
    }

    return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// TNWK.World.Resolver.BeatPosition: parsing and labels of M, M+ and END
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWorldResolverBeatPositionTest, "TNWK.World.Resolver.BeatPosition", TNWK_WORLD_RESOLVER_TEST_FLAGS)

bool FTNWKWorldResolverBeatPositionTest::RunTest(const FString& Parameters)
{
    using namespace TNWKWorldResolverTests;
    const TArray<FName> Order = ShortMissionOrder();

    struct FCase
    {
        const TCHAR* Text;
        int32 Ordinal;
    };
    const FCase Valid[] = {
        { TEXT("P01"), 0 }, { TEXT("P01+"), 1 }, { TEXT("P02"), 2 }, { TEXT("C1_04"), 10 },
        { TEXT("C1_04+"), 11 }, { TEXT("C1_05+"), 13 }, { TEXT("END"), 14 }, { TEXT("  C1_02 "), 6 }
    };
    for (const FCase& Case : Valid)
    {
        FTNWKBeatPosition Position;
        TestTrue(FString::Printf(TEXT("'%s' parses"), Case.Text), FTNWKBeatPosition::TryParse(Case.Text, Order, Position));
        TestEqual(FString::Printf(TEXT("'%s' is position %d"), Case.Text, Case.Ordinal), Position.Ordinal, Case.Ordinal);
    }

    const TCHAR* Invalid[] = { TEXT(""), TEXT("+"), TEXT("C1_04++"), TEXT("C9_99"), TEXT("END+"),
#if WITH_CASE_PRESERVING_NAME // Packaged builds can't tell capitals apart in names.
        TEXT("c1_04"), TEXT("end"),
#endif
    };
    for (const TCHAR* Text : Invalid)
    {
        FTNWKBeatPosition Position(5);
        TestFalse(FString::Printf(TEXT("'%s' is rejected"), Text), FTNWKBeatPosition::TryParse(Text, Order, Position));
        TestFalse(FString::Printf(TEXT("'%s' leaves an invalid position"), Text), Position.IsValid());
    }

    for (int32 Ordinal = 0; Ordinal <= 2 * Order.Num(); ++Ordinal)
    {
        const FString Label = FTNWKBeatPosition(Ordinal).ToString(Order);
        FTNWKBeatPosition RoundTrip;
        TestTrue(FString::Printf(TEXT("Label %s parses back"), *Label), FTNWKBeatPosition::TryParse(Label, Order, RoundTrip));
        TestEqual(FString::Printf(TEXT("Label %s round-trips"), *Label), RoundTrip.Ordinal, Ordinal);
    }

    FTNWKSpanLayerRow Row = MakeRow(TEXT("L_Test_Span"), TEXT("Mercy.Press"), TEXT("C1_04+"), TEXT("END"));
    FTNWKBeatPosition::TryParse(Row.FromText, Order, Row.From);
    FTNWKBeatPosition::TryParse(Row.ToText, Order, Row.To);
    TestFalse(TEXT("[C1_04+, END) does not contain C1_04"), Row.Contains(FTNWKBeatPosition(10)));
    TestTrue(TEXT("[C1_04+, END) contains C1_04+"), Row.Contains(FTNWKBeatPosition(11)));
    TestFalse(TEXT("[C1_04+, END) does not contain END"), Row.Contains(FTNWKBeatPosition(14)));

    TestTrue(TEXT("L_Mercy_1910_Coop is a valid layer name"), UTNWKSpanLayerCatalogue::IsValidLayerName(FName(TEXT("L_Mercy_1910_Coop"))));
    TestFalse(TEXT("L_Mercy is not (no state)"), UTNWKSpanLayerCatalogue::IsValidLayerName(FName(TEXT("L_Mercy"))));
    TestFalse(TEXT("S_Leaf is not a span layer name"), UTNWKSpanLayerCatalogue::IsValidLayerName(FName(TEXT("S_Leaf"))));
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// TNWK.World.Resolver.ChangeSet: predicate semantics against the reference evaluator, and the Director's diff
// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWorldResolverChangeSetTest, "TNWK.World.Resolver.ChangeSet", TNWK_WORLD_RESOLVER_TEST_FLAGS)

bool FTNWKWorldResolverChangeSetTest::RunTest(const FString& Parameters)
{
    using namespace TNWKWorldResolverTests;

    // world-state/src/rules.js evalCond: an unset flag equals nothing, so { not: { flag, eq } } holds when unset.
    FTNWKStaticLayerPredicateContext Context;
    const FTNWKLayerPredicateTerm Equals = MakeTerm(ETNWKLayerPredicateOp::FlagEquals, TEXT("c6_02.mercy_status"), TEXT("elsewhere"));
    const FTNWKLayerPredicateTerm NotEquals = MakeTerm(ETNWKLayerPredicateOp::FlagNotEquals, TEXT("c6_02.mercy_status"), TEXT("elsewhere"));
    TestFalse(TEXT("Unset flag: = elsewhere is false"), Equals.Evaluate(Context));
    TestTrue(TEXT("Unset flag: != elsewhere is true"), NotEquals.Evaluate(Context));
    Context.Flags.Add(FName(TEXT("c6_02.mercy_status")), FName(TEXT("elsewhere")));
    TestTrue(TEXT("elsewhere: = elsewhere is true"), Equals.Evaluate(Context));
    TestFalse(TEXT("elsewhere: != elsewhere is false"), NotEquals.Evaluate(Context));

    const FTNWKLayerPredicateTerm Fact = MakeTerm(ETNWKLayerPredicateOp::FactIs, TEXT("bea.died"), nullptr);
    TestFalse(TEXT("Fact not established"), Fact.Evaluate(Context));
    Context.Facts.Add(FName(TEXT("bea.died")), FName(TEXT("true")));
    TestTrue(TEXT("Fact established"), Fact.Evaluate(Context));

    FTNWKLayerPredicate Empty;
    TestTrue(TEXT("An empty predicate always holds"), Empty.Evaluate(Context));

    // Diff: P01's yard to C4_04's yard (architecture, "First deliverable"), with S_Leaf unchanged.
    FResolvedWorldState P01;
    P01.SpanLayers = { FName(TEXT("L_Mercy_OldWindows")), FName(TEXT("L_Mercy_Unfinished")) };
    P01.SeasonLayers = { FName(TEXT("S_Leaf")) };
    P01.RecomputeHash();
    FResolvedWorldState C4_04;
    C4_04.SpanLayers = { FName(TEXT("L_Mercy_Aftermath")), FName(TEXT("L_Mercy_NewWindows")), FName(TEXT("L_Mercy_PressRoom")) };
    C4_04.SeasonLayers = { FName(TEXT("S_Leaf")) };
    C4_04.RecomputeHash();

    const FWorldStateChangeSet Forward = FWorldStateChangeSet::Make(P01, C4_04, EWorldStateChangeReason::Debug);
    TestEqual(TEXT("Three layers added"), Forward.Added.Num(), 3);
    TestEqual(TEXT("Two layers removed"), Forward.Removed.Num(), 2);
    TestFalse(TEXT("S_Leaf is neither added nor removed"), Forward.Added.Contains(FName(TEXT("S_Leaf"))) || Forward.Removed.Contains(FName(TEXT("S_Leaf"))));
    TestTrue(TEXT("The press room is added"), Forward.Added.Contains(FName(TEXT("L_Mercy_PressRoom"))));
    TestTrue(TEXT("The unfinished reading room is removed"), Forward.Removed.Contains(FName(TEXT("L_Mercy_Unfinished"))));

    const FWorldStateChangeSet Back = FWorldStateChangeSet::Make(C4_04, P01, EWorldStateChangeReason::Debug);
    TestEqual(TEXT("Back: two added"), Back.Added.Num(), 2);
    TestEqual(TEXT("Back: three removed"), Back.Removed.Num(), 3);

    TestTrue(TEXT("Same layers compare equal"), P01.HasSameLayers(FWorldStateChangeSet::Make(C4_04, P01, EWorldStateChangeReason::Load).Target));
    TestFalse(TEXT("Different layers compare unequal"), P01.HasSameLayers(C4_04));
    TestTrue(TEXT("No change, no change set"), FWorldStateChangeSet::Make(P01, P01, EWorldStateChangeReason::Beat).IsEmpty());
    return true;
}

#undef TNWK_WORLD_RESOLVER_TEST_FLAGS

#endif // WITH_DEV_AUTOMATION_TESTS
