#include "Prompts/TNWKPromptTypes.h"
#include "Prompts/TNWKSymbols.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

namespace TNWKPromptTests
{
    static constexpr EAutomationTestFlags Flags =
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

    static FTNWKPromptEntry Prompt(const TCHAR* Verb, ETNWKPromptRole InRole)
    {
        FTNWKPromptEntry Entry;
        Entry.Verb = FText::FromString(Verb);
        Entry.Role = InRole;
        return Entry;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKPromptHoldTest, "TNWK.UI.Prompts.Hold", TNWKPromptTests::Flags)

bool FTNWKPromptHoldTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("The default leaves authored times alone"), FTNWKHoldPolicy::EffectiveSeconds(1.2f, 0.8f), 1.2f, 0.001f);
    TestEqual(TEXT("Never under 0.3 s"), FTNWKHoldPolicy::EffectiveSeconds(0.4f, 0.3f), 0.3f, 0.001f);
    TestEqual(TEXT("Never over 2 s"), FTNWKHoldPolicy::EffectiveSeconds(1.6f, 2.0f), 2.0f, 0.001f);

    constexpr float Frame = 1.0f / 30.0f;
    for (const float Seconds : { 0.3f, 0.8f, 2.0f })
    {
        FTNWKHoldTracker Hold;
        int32 Frames = 1;
        while (!Hold.Update(true, Frame, Seconds, false) && Frames < 200) { ++Frames; }
        TestTrue(TEXT("Closes within one frame of the set time"), FMath::Abs(static_cast<float>(Frames) * Frame - Seconds) <= Frame + 0.001f);
        TestFalse(TEXT("And only once while still held"), Hold.Update(true, Seconds, Seconds, false));
    }

    FTNWKHoldTracker Toggle;
    Toggle.Update(true, Frame, 0.8f, true);
    Toggle.Update(false, Frame, 0.8f, true);
    TestTrue(TEXT("Toggle keeps going with the button up"), Toggle.GetProgress() > 0.0f);
    Toggle.Update(true, Frame, 0.8f, true);
    TestEqual(TEXT("A second press lets go"), Toggle.GetProgress(), 0.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKPromptSwitchTest, "TNWK.UI.Prompts.SymbolSwitch", TNWKPromptTests::Flags)

bool FTNWKPromptSwitchTest::RunTest(const FString& Parameters)
{
    FTNWKSymbolSwitch Switch;
    TestTrue(TEXT("A button switches"), Switch.OnKeyOrButton(EKeys::Gamepad_FaceButton_Bottom) && Switch.IsController());
    TestFalse(TEXT("49 px of mouse doesn't"), Switch.OnMouseTravel(49.0f));
    TestTrue(TEXT("50 px does"), Switch.OnMouseTravel(1.0f) && !Switch.IsController());
    TestFalse(TEXT("A drifting stick doesn't"), Switch.OnStick(0.1f));
    TestTrue(TEXT("A pushed one does"), Switch.OnStick(-0.8f) && Switch.IsController());
    TestTrue(TEXT("A click switches back"), Switch.OnKeyOrButton(EKeys::LeftMouseButton) && !Switch.IsController());

    TestTrue(TEXT("Cross is a shape"), TNWKSymbols::ForKey(EKeys::Gamepad_FaceButton_Bottom).Symbol == ETNWKSymbol::Cross);
    TestTrue(TEXT("E is a key cap that says E"), TNWKSymbols::ForKey(EKeys::E).Symbol == ETNWKSymbol::KeyCap
        && TNWKSymbols::ForKey(EKeys::E).Label.ToString() == TEXT("E"));
    TestTrue(TEXT("No key, no symbol"), TNWKSymbols::ForKey(FKey()).Symbol == ETNWKSymbol::None);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKPromptArrangeTest, "TNWK.UI.Prompts.Arrange", TNWKPromptTests::Flags)

bool FTNWKPromptArrangeTest::RunTest(const FString& Parameters)
{
    using TNWKPromptTests::Prompt;

    const TArray<FTNWKPromptEntry> All = { Prompt(TEXT("Mount"), ETNWKPromptRole::Doors), Prompt(TEXT("Set down"), ETNWKPromptRole::Back),
        Prompt(TEXT(""), ETNWKPromptRole::Primary), Prompt(TEXT("Carry"), ETNWKPromptRole::Primary), Prompt(TEXT("Turn"), ETNWKPromptRole::Adjust) };
    TArray<FTNWKPromptEntry> Shown = All;
    TNWKPrompts::Arrange(Shown, ETNWKHudMode::Normal, ETNWKPromptRole::Primary);
    TestEqual(TEXT("Three at most"), Shown.Num(), 3);
    TestEqual(TEXT("The primary verb first"), Shown[0].Verb.ToString(), FString(TEXT("Carry")));
    Shown = All;
    TNWKPrompts::Arrange(Shown, ETNWKHudMode::OnlyRole, ETNWKPromptRole::Primary);
    TestEqual(TEXT("One for the walk and the visit"), Shown.Num(), 1);
    Shown = All;
    TNWKPrompts::Arrange(Shown, ETNWKHudMode::Nothing, ETNWKPromptRole::Primary);
    TestEqual(TEXT("Nothing for the transition"), Shown.Num(), 0);

    for (const TCHAR* Fine : { TEXT("Lift the pins"), TEXT("Go into Mercy"), TEXT("Clean the press"), TEXT("Set down") })
    {
        TestEqual(FString(Fine) + TEXT(" passes"), TNWKPrompts::LintVerb(Fine).Num(), 0);
    }
    for (const TCHAR* Wrong : { TEXT("Press E to lift"), TEXT("Interact"), TEXT("Lift The Pins"), TEXT("LIFT"), TEXT("Forgive him"),
        TEXT("Lift the bar off the two stirrups"), TEXT("") })
    {
        TestTrue(FString(Wrong) + TEXT(" fails"), TNWKPrompts::LintVerb(Wrong).Num() > 0);
    }
    return true;
}

#endif
