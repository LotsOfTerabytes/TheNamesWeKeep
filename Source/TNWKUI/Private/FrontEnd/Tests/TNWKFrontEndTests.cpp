#include "FrontEnd/TNWKBindingList.h"
#include "FrontEnd/TNWKPlayerSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

namespace TNWKFrontEndTests
{
    static constexpr EAutomationTestFlags Flags =
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

    static FTNWKBindingRow Binding(const TCHAR* Action, const FKey& Keyboard, const FKey& Pad)
    {
        FTNWKBindingRow Row;
        Row.Action = FName(Action);
        Row.Label = FText::FromString(Action);
        Row.Keyboard = Keyboard;
        Row.Pad = Pad;
        return Row;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKFrontEndSettingsTest, "TNWK.UI.Settings.Rows", TNWKFrontEndTests::Flags)

bool FTNWKFrontEndSettingsTest::RunTest(const FString& Parameters)
{
    const TArray<FTNWKSettingsPage>& Pages = FTNWKSettingsPage::All();
    TestEqual(TEXT("Every page"), Pages.Num(), static_cast<int32>(ETNWKSettingsPage::Count));

    const FTNWKPlayerSettings Fresh;
    TSet<FName> Seen;
    for (int32 Index = 0; Index < Pages.Num(); ++Index)
    {
        TestEqual(TEXT("Pages are in the enum's order"), static_cast<int32>(Pages[Index].Page), Index);
        for (const FTNWKSettingRow& Row : Pages[Index].Rows)
        {
            const FString Name = Row.Id.ToString();
            TestFalse(Name + TEXT(" is used once"), Seen.Contains(Row.Id));
            Seen.Add(Row.Id);
            TestTrue(Name + TEXT(" is worded"), !Row.Label.IsEmpty() && !Row.Help.IsEmpty() && !Row.ValueText(Fresh).IsEmpty());
            TestTrue(Name + TEXT(" starts inside its range"), Row.Get(Fresh) >= Row.Min && Row.Get(Fresh) <= Row.Max);

            // Every row can be moved, and moving it changes that row and no other.
            FTNWKPlayerSettings Moved;
            TestTrue(Name + TEXT(" moves"), Row.StepBy(Moved, 1) || Row.StepBy(Moved, -1));
            for (const FTNWKSettingsPage& Page : Pages)
            {
                for (const FTNWKSettingRow& Other : Page.Rows)
                {
                    if (Other.Id != Row.Id) { TestEqual(Name + TEXT(" leaves ") + Other.Id.ToString() + TEXT(" alone"), Other.Get(Moved), Other.Get(Fresh)); }
                }
            }
            Pages[Index].Reset(Moved);
            TestEqual(Name + TEXT(" goes back"), Row.Get(Moved), Row.Get(Fresh));
        }
    }

    const FTNWKSettingRow* View = FTNWKSettingsPage::FindRow(FName(TEXT("field_of_view")));
    if (TestNotNull(TEXT("Field of view"), View))
    {
        FTNWKPlayerSettings Settings;
        View->SetShare(Settings, 1.0f);
        TestEqual(TEXT("Up to 100"), Settings.FieldOfView, 100.0f);
        TestFalse(TEXT("And no further"), View->StepBy(Settings, 1));
        View->SetShare(Settings, 0.0f);
        TestEqual(TEXT("Down to 70"), Settings.FieldOfView, 70.0f);
    }

    FTNWKPlayerSettings Broken;
    Broken.MouseX = 900.0f;
    Broken.HoldSeconds = 0.0f;
    Broken.TextSize = static_cast<ETNWKTextSize>(77);
    Broken.Sanitise();
    TestTrue(TEXT("A damaged file is put right"), Broken.MouseX <= 4.0f && Broken.HoldSeconds >= 0.3f && Broken.TextSize == ETNWKTextSize::Percent150);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKFrontEndRemapTest, "TNWK.UI.Settings.Remap", TNWKFrontEndTests::Flags)

bool FTNWKFrontEndRemapTest::RunTest(const FString& Parameters)
{
    using TNWKFrontEndTests::Binding;
    using EState = FTNWKRemapModel::EState;

    FTNWKRemapModel Remap;
    Remap.SetList(MakeShared<FTNWKBindingsInMemory>(TArray<FTNWKBindingRow>{ Binding(TEXT("Use"), EKeys::E, EKeys::Gamepad_FaceButton_Bottom),
        Binding(TEXT("Back"), EKeys::Q, EKeys::Gamepad_FaceButton_Right) }));

    TestFalse(TEXT("Keys pass by until asked for"), Remap.OnKey(EKeys::T));
    TestTrue(TEXT("Listening"), Remap.Begin(0, false) && Remap.GetState() == EState::Listening);
    TestTrue(TEXT("The other device is ignored, and kept from the screen"), Remap.OnKey(EKeys::Gamepad_FaceButton_Top) && Remap.GetState() == EState::Listening);
    Remap.OnKey(EKeys::T);
    TestTrue(TEXT("Bound"), Remap.GetState() == EState::Idle && Remap.GetRows()[0].Keyboard == EKeys::T);

    Remap.Begin(0, false);
    Remap.OnKey(EKeys::Q);
    TestTrue(TEXT("Taken: it asks"), Remap.GetState() == EState::Asking && Remap.GetRows()[1].Keyboard == EKeys::Q);
    Remap.Answer(false);
    TestTrue(TEXT("Left alone"), Remap.GetRows()[0].Keyboard == EKeys::T && Remap.GetRows()[1].Keyboard == EKeys::Q);
    Remap.Begin(0, false);
    Remap.OnKey(EKeys::Q);
    Remap.Answer(true);
    TestTrue(TEXT("Swapped, and neither is empty"), Remap.GetRows()[0].Keyboard == EKeys::Q && Remap.GetRows()[1].Keyboard == EKeys::T);

    Remap.Begin(1, true);
    Remap.OnKey(EKeys::Gamepad_Special_Right);
    TestTrue(TEXT("Options leaves it"), Remap.GetState() == EState::Idle && Remap.GetRows()[1].Pad == EKeys::Gamepad_FaceButton_Right);
    Remap.ResetDevice(false);
    TestTrue(TEXT("Back as it came"), Remap.GetRows()[0].Keyboard == EKeys::E && Remap.GetRows()[1].Keyboard == EKeys::Q);

    TestFalse(TEXT("A stick can't be a button"), FTNWKRemapModel::IsBindable(EKeys::Gamepad_LeftStick_Up, true));
    TestTrue(TEXT("A trigger can"), FTNWKRemapModel::IsBindable(EKeys::Gamepad_RightTrigger, true));
    TestTrue(TEXT("So can a mouse button"), FTNWKRemapModel::IsBindable(EKeys::ThumbMouseButton, false));
    TestFalse(TEXT("The mouse's movement can't"), FTNWKRemapModel::IsBindable(EKeys::MouseX, false));
    return true;
}

#endif
