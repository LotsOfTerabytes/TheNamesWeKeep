// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01, CIN-01, CIN-04, D-WS-04).
// Snapshot and variant selection from a fake story state.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Scene/TNWKSceneAsset.h"
#include "Scene/TNWKSceneRules.h"
#include "Scene/Tests/TNWKSceneTestFakes.h"
#include "UObject/Package.h"

namespace
{
    FTNWKSceneCondition MakeCondition(ETNWKSceneConditionSource Source, const TCHAR* Key, ETNWKSceneConditionOp Op, const TCHAR* Value)
    {
        FTNWKSceneCondition Condition;
        Condition.Source = Source;
        Condition.Key = FName(Key);
        Condition.Op = Op;
        Condition.Value = Value;
        return Condition;
    }

    FTNWKSceneVariantRule MakeRule(const TCHAR* VariantId, std::initializer_list<FTNWKSceneCondition> Conditions)
    {
        FTNWKSceneVariantRule Rule;
        Rule.VariantId = FName(VariantId);
        Rule.AllOf = Conditions;
        return Rule;
    }

    /** SC_Test_YardSupper: CIN-01's lent wagon. */
    UTNWKSceneAsset* MakeYardSupper()
    {
        UTNWKSceneAsset* Scene = NewObject<UTNWKSceneAsset>(GetTransientPackage());
        Scene->SceneId = TEXT("SC_Test_YardSupper");
        Scene->ReadsOutcomeKeys.Add(TEXT("c1_02.wagon_lent"));
        Scene->ReadsObjectIds.Add(TEXT("mercy.yard.wagon_2"));
        Scene->VariantRules.Add(MakeRule(TEXT("WagonAbsent"),
            { MakeCondition(ETNWKSceneConditionSource::ObjectVariant, TEXT("mercy.yard.wagon_2"), ETNWKSceneConditionOp::Equals, TEXT("absent_lent")) }));
        Scene->DefaultVariant = TEXT("WagonPresent");
        return Scene;
    }

    /** C6_05's visit, one asset with three tones (CIN-04; `c6_05.visit_tone` frozen at C6_05 start). */
    UTNWKSceneAsset* MakeVisit()
    {
        UTNWKSceneAsset* Scene = NewObject<UTNWKSceneAsset>(GetTransientPackage());
        Scene->SceneId = TEXT("SC_Test_Visit");
        Scene->MissionId = TEXT("C6_05");
        Scene->ReadsOutcomeKeys.Add(TEXT("c6_05.visit_tone"));
        static const TCHAR* const Tones[] = { TEXT("warm"), TEXT("careful"), TEXT("formal") };
        for (const TCHAR* Tone : Tones)
        {
            Scene->VariantRules.Add(MakeRule(Tone,
                { MakeCondition(ETNWKSceneConditionSource::Outcome, TEXT("c6_05.visit_tone"), ETNWKSceneConditionOp::Equals, Tone) }));
        }
        Scene->DefaultVariant = TEXT("careful");
        return Scene;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKSceneVariantTest,
    "TNWK.Cinematics.Scene.VariantSelection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FTNWKSceneVariantTest::RunTest(const FString& Parameters)
{
    // CIN-01: the lent wagon.
    {
        UTNWKSceneAsset* Supper = MakeYardSupper();
        TArray<FString> Errors;
        TestTrue(TEXT("Supper rules read only listed keys"), Supper->ValidateScene(Errors) || !Errors.ContainsByPredicate(
            [](const FString& Error) { return Error.Contains(TEXT("does not list")); }));

        FTNWKFakeSceneStory Lent;
        Lent.Outcomes.Add(TEXT("c1_02.wagon_lent"), TEXT("true"));
        Lent.Objects.Add(TEXT("mercy.yard.wagon_2"), TEXT("absent_lent"));
        const FTNWKSceneSnapshot LentSnapshot = FTNWKScenePlaybackRules::TakeSnapshot(*Supper, &Lent);
        TestTrue(TEXT("Snapshot came from story"), LentSnapshot.bFromStory);
        TestTrue(TEXT("Snapshot holds the beat"), LentSnapshot.CurrentBeat == FName(TEXT("C2_01")));
        TestTrue(TEXT("Snapshot holds the flag"), LentSnapshot.FindOutcome(TEXT("c1_02.wagon_lent")) && *LentSnapshot.FindOutcome(TEXT("c1_02.wagon_lent")) == TEXT("true"));
        TestTrue(TEXT("Wagon lent: absent variant"), FTNWKScenePlaybackRules::SelectVariant(*Supper, LentSnapshot) == FName(TEXT("WagonAbsent")));

        FTNWKFakeSceneStory Home;
        Home.Outcomes.Add(TEXT("c1_02.wagon_lent"), TEXT("false"));
        Home.Objects.Add(TEXT("mercy.yard.wagon_2"), TEXT("present"));
        const FTNWKSceneSnapshot HomeSnapshot = FTNWKScenePlaybackRules::TakeSnapshot(*Supper, &Home);
        TestTrue(TEXT("Wagon home: present variant"), FTNWKScenePlaybackRules::SelectVariant(*Supper, HomeSnapshot) == FName(TEXT("WagonPresent")));

        // D-WS-04 / AC 2: a change after the scene starts does not reach the scene.
        Lent.Objects.Add(TEXT("mercy.yard.wagon_2"), TEXT("present"));
        Lent.Outcomes.Add(TEXT("c1_02.wagon_lent"), TEXT("false"));
        TestTrue(TEXT("Snapshot is frozen at scene start"), FTNWKScenePlaybackRules::SelectVariant(*Supper, LentSnapshot) == FName(TEXT("WagonAbsent")));

        // Unlisted keys are never read.
        Lent.Outcomes.Add(TEXT("c2_05.unlisted"), TEXT("true"));
        const FTNWKSceneSnapshot Again = FTNWKScenePlaybackRules::TakeSnapshot(*Supper, &Lent);
        TestNull(TEXT("Snapshot holds only listed keys"), Again.FindOutcome(TEXT("c2_05.unlisted")));

        const FTNWKSceneSnapshot NoStory = FTNWKScenePlaybackRules::TakeSnapshot(*Supper, nullptr);
        TestFalse(TEXT("No reader: snapshot marked empty"), NoStory.bFromStory);
        TestTrue(TEXT("No reader: default variant"), FTNWKScenePlaybackRules::SelectVariant(*Supper, NoStory) == FName(TEXT("WagonPresent")));
    }

    // CIN-04: C6_05's tones from one asset.
    {
        UTNWKSceneAsset* Visit = MakeVisit();
        static const TCHAR* const Tones[] = { TEXT("warm"), TEXT("careful"), TEXT("formal") };
        for (const TCHAR* Tone : Tones)
        {
            FTNWKFakeSceneStory Story;
            Story.Beat = TEXT("C6_05");
            Story.Outcomes.Add(TEXT("c6_05.visit_tone"), Tone);
            const FTNWKSceneSnapshot Snapshot = FTNWKScenePlaybackRules::TakeSnapshot(*Visit, &Story);
            TestTrue(FString::Printf(TEXT("Tone %s selects its take"), Tone), FTNWKScenePlaybackRules::SelectVariant(*Visit, Snapshot) == FName(Tone));
        }
        FTNWKFakeSceneStory Unset;
        const FTNWKSceneSnapshot UnsetSnapshot = FTNWKScenePlaybackRules::TakeSnapshot(*Visit, &Unset);
        TestTrue(TEXT("Unset tone falls back to the default take"), FTNWKScenePlaybackRules::SelectVariant(*Visit, UnsetSnapshot) == FName(TEXT("careful")));

        // A rule that reads a key the scene does not list fails validation.
        Visit->VariantRules.Add(MakeRule(TEXT("Sneaky"),
            { MakeCondition(ETNWKSceneConditionSource::Outcome, TEXT("c5_04.injuries"), ETNWKSceneConditionOp::IsSet, TEXT("")) }));
        TArray<FString> Errors;
        Visit->ValidateScene(Errors);
        TestTrue(TEXT("Unlisted key is a validation error"), Errors.ContainsByPredicate([](const FString& Error) { return Error.Contains(TEXT("c5_04.injuries")); }));
    }

    // Condition operators.
    {
        FTNWKSceneSnapshot Snapshot;
        Snapshot.CurrentBeat = TEXT("C2_03+");
        Snapshot.Outcomes.Add(TEXT("k"), TEXT("Warm"));
        Snapshot.ObjectVariants.Add(TEXT("o"), NAME_None);

        auto Eval = [&Snapshot](ETNWKSceneConditionSource Source, const TCHAR* Key, ETNWKSceneConditionOp Op, const TCHAR* Value)
        {
            return FTNWKScenePlaybackRules::EvaluateCondition(MakeCondition(Source, Key, Op, Value), Snapshot);
        };
        TestTrue(TEXT("Equals ignores case"), Eval(ETNWKSceneConditionSource::Outcome, TEXT("k"), ETNWKSceneConditionOp::Equals, TEXT("warm")));
        TestTrue(TEXT("NotEquals"), Eval(ETNWKSceneConditionSource::Outcome, TEXT("k"), ETNWKSceneConditionOp::NotEquals, TEXT("formal")));
        TestTrue(TEXT("NotEquals holds for an unset key"), Eval(ETNWKSceneConditionSource::Outcome, TEXT("missing"), ETNWKSceneConditionOp::NotEquals, TEXT("x")));
        TestFalse(TEXT("Equals fails for an unset key"), Eval(ETNWKSceneConditionSource::Outcome, TEXT("missing"), ETNWKSceneConditionOp::Equals, TEXT("")));
        TestTrue(TEXT("IsSet"), Eval(ETNWKSceneConditionSource::Outcome, TEXT("k"), ETNWKSceneConditionOp::IsSet, TEXT("")));
        TestTrue(TEXT("IsUnset"), Eval(ETNWKSceneConditionSource::Outcome, TEXT("missing"), ETNWKSceneConditionOp::IsUnset, TEXT("")));
        TestTrue(TEXT("Unresolved object is unset"), Eval(ETNWKSceneConditionSource::ObjectVariant, TEXT("o"), ETNWKSceneConditionOp::IsUnset, TEXT("")));
        TestTrue(TEXT("Beat equals"), Eval(ETNWKSceneConditionSource::Beat, TEXT(""), ETNWKSceneConditionOp::Equals, TEXT("C2_03+")));
    }

    return true;
}

#endif
