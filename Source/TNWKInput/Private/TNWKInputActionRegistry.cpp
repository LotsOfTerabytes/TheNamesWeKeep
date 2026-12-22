#include "TNWKInputActionRegistry.h"

#define LOCTEXT_NAMESPACE "TNWK.Input"

namespace TNWKInputRegistryPrivate
{
    struct FTables
    {
        TArray<FTNWKInputActionInfo> Infos;
        TArray<FTNWKInputBindingRow> Rows;

        FTables();

        FTNWKInputActionInfo& AddInfo(ETNWKInputAction Action, const TCHAR* Id, const FText& Label)
        {
            FTNWKInputActionInfo& Info = Infos[static_cast<int32>(Action)];
            Info.Action = Action;
            Info.Id = Id;
            Info.Label = Label;
            return Info;
        }

        void AddRow(ETNWKInputContext Context, ETNWKInputAction Action, const FKey& Kbm, const FKey& KbmSecond, const FKey& Pad,
            const FKey& PadSecond = FKey())
        {
            FTNWKInputBindingRow& Row = Rows.AddDefaulted_GetRef();
            Row.Context = Context;
            Row.Action = Action;
            Row.Defaults[0][0] = Kbm;
            Row.Defaults[0][1] = KbmSecond;
            Row.Defaults[1][0] = Pad;
            Row.Defaults[1][1] = PadSecond;
        }
    };

    FTables::FTables()
    {
        using EAction = ETNWKInputAction;
        using EContext = ETNWKInputContext;
        const FKey None;

        Infos.SetNum(TNWKInputActionCount);

        AddInfo(EAction::Move, TEXT("Move"), LOCTEXT("Move", "Move")).bAnalog = true;
        AddInfo(EAction::Look, TEXT("Look"), LOCTEXT("Look", "Look")).bAnalog = true;

        const auto AddDirection = [this](EAction Action, const TCHAR* Id, const FText& Label)
        {
            FTNWKInputActionInfo& Info = AddInfo(Action, Id, Label);
            Info.bContinuous = true;
            Info.bRequired = true;
        };
        AddDirection(EAction::MoveForward, TEXT("MoveForward"), LOCTEXT("MoveForward", "Move forward"));
        AddDirection(EAction::MoveBack, TEXT("MoveBack"), LOCTEXT("MoveBack", "Move back"));
        AddDirection(EAction::MoveLeft, TEXT("MoveLeft"), LOCTEXT("MoveLeft", "Move left"));
        AddDirection(EAction::MoveRight, TEXT("MoveRight"), LOCTEXT("MoveRight", "Move right"));

        FTNWKInputActionInfo& Run = AddInfo(EAction::Run, TEXT("Run"), LOCTEXT("Run", "Run"));
        Run.bCanToggle = true;
        Run.bContinuous = true;
        Run.bEndsWhenStill = true;
        AddInfo(EAction::WalkToggle, TEXT("WalkToggle"), LOCTEXT("WalkToggle", "Walk slowly"));

        FTNWKInputActionInfo& Primary = AddInfo(EAction::Primary, TEXT("Primary"), LOCTEXT("Primary", "Use"));
        Primary.bCanToggle = true;
        Primary.bRequired = true;
        FTNWKInputActionInfo& Back = AddInfo(EAction::Back, TEXT("Back"), LOCTEXT("Back", "Set down, or get up"));
        Back.bCanToggle = true;
        Back.bRequired = true;
        AddInfo(EAction::Adjust, TEXT("Adjust"), LOCTEXT("Adjust", "Reload, or take his gun")).bCanToggle = true;
        AddInfo(EAction::Mount, TEXT("Mount"), LOCTEXT("Mount", "Mount, or get down")).bCanToggle = true;

        FTNWKInputActionInfo& Aim = AddInfo(EAction::Aim, TEXT("Aim"), LOCTEXT("Aim", "Aim"));
        Aim.bCanToggle = true;
        Aim.bContinuous = true;
        AddInfo(EAction::Camera, TEXT("Camera"), LOCTEXT("Camera", "Centre the camera, or swap shoulder"));
        AddInfo(EAction::Whistle, TEXT("Whistle"), LOCTEXT("Whistle", "Whistle for the horse"));
        AddInfo(EAction::Map, TEXT("Map"), LOCTEXT("Map", "Map"));
        AddInfo(EAction::Journal, TEXT("Journal"), LOCTEXT("Journal", "Notebook"));
        AddInfo(EAction::Pause, TEXT("Pause"), LOCTEXT("Pause", "Pause")).bRequired = true;
        FTNWKInputActionInfo& Focus = AddInfo(EAction::Focus, TEXT("Focus"), LOCTEXT("Focus", "Look closer"));
        Focus.bCanToggle = true;
        Focus.bContinuous = true;

        AddInfo(EAction::Jump, TEXT("Jump"), LOCTEXT("Jump", "Jump"));
        AddInfo(EAction::Objective, TEXT("Objective"), LOCTEXT("Objective", "Show the objective again"));
        AddInfo(EAction::Zoom, TEXT("Zoom"), LOCTEXT("Zoom", "Camera closer or further")).bAnalog = true;
        AddInfo(EAction::Fire, TEXT("Fire"), LOCTEXT("Fire", "Fire, or shove when not aiming"));
        AddInfo(EAction::Hands, TEXT("Hands"), LOCTEXT("Hands", "Shove, or hold to take hold"));
        AddInfo(EAction::Warn, TEXT("Warn"), LOCTEXT("Warn", "Warn"));
        AddInfo(EAction::Draw, TEXT("Draw"), LOCTEXT("Draw", "Draw, or put it away"));

        // Shared: live on foot, riding and carrying. R1, R2 and the left mouse button are for fighting, on foot only (US-GPL-02).
        AddRow(EContext::Shared, EAction::Move, None, None, EKeys::Gamepad_Left2D);
        AddRow(EContext::Shared, EAction::MoveForward, EKeys::W, EKeys::Up, None);
        AddRow(EContext::Shared, EAction::MoveBack, EKeys::S, EKeys::Down, None);
        AddRow(EContext::Shared, EAction::MoveLeft, EKeys::A, EKeys::Left, None);
        AddRow(EContext::Shared, EAction::MoveRight, EKeys::D, EKeys::Right, None);
        AddRow(EContext::Shared, EAction::Look, EKeys::Mouse2D, None, EKeys::Gamepad_Right2D);
        AddRow(EContext::Shared, EAction::Camera, EKeys::V, EKeys::MiddleMouseButton, EKeys::Gamepad_RightThumbstick);
        AddRow(EContext::Shared, EAction::Whistle, EKeys::H, None, EKeys::Gamepad_DPad_Up);
        AddRow(EContext::Shared, EAction::Map, EKeys::M, None, EKeys::Gamepad_DPad_Right);
        AddRow(EContext::Shared, EAction::Journal, EKeys::J, None, EKeys::Gamepad_Special_Left);
        AddRow(EContext::Shared, EAction::Pause, EKeys::Escape, None, EKeys::Gamepad_Special_Right);
        AddRow(EContext::Shared, EAction::Focus, EKeys::C, EKeys::ThumbMouseButton, EKeys::Gamepad_LeftShoulder);

        AddRow(EContext::Shared, EAction::Objective, EKeys::Tab, None, None);
        AddRow(EContext::Shared, EAction::Zoom, EKeys::MouseWheelAxis, None, None);
        AddRow(EContext::OnFoot, EAction::Jump, EKeys::SpaceBar, None, EKeys::Gamepad_DPad_Down);
        AddRow(EContext::OnFoot, EAction::Fire, EKeys::LeftMouseButton, None, EKeys::Gamepad_RightTrigger);
        AddRow(EContext::OnFoot, EAction::Hands, EKeys::G, None, EKeys::Gamepad_RightShoulder);
        AddRow(EContext::OnFoot, EAction::Warn, EKeys::T, None, EKeys::Gamepad_DPad_Left);
        AddRow(EContext::OnFoot, EAction::Draw, EKeys::X, None, None); // On the pad, L2 draws and Circle puts it away.

        // One button per role, so the four face buttons mean the same thing on foot, riding and carrying.
        for (const EContext Context : { EContext::OnFoot, EContext::Riding, EContext::Carry })
        {
            AddRow(Context, EAction::Primary, EKeys::E, None, EKeys::Gamepad_FaceButton_Bottom);
            AddRow(Context, EAction::Back, EKeys::Q, None, EKeys::Gamepad_FaceButton_Right);
            AddRow(Context, EAction::Adjust, EKeys::R, None, EKeys::Gamepad_FaceButton_Left);
            AddRow(Context, EAction::Mount, EKeys::F, None, EKeys::Gamepad_FaceButton_Top);
        }
        for (const EContext Context : { EContext::OnFoot, EContext::Riding })
        {
            AddRow(Context, EAction::Run, EKeys::LeftShift, None, EKeys::Gamepad_LeftThumbstick);
            AddRow(Context, EAction::Aim, EKeys::RightMouseButton, None, EKeys::Gamepad_LeftTrigger);
        }
        for (const EContext Context : { EContext::OnFoot, EContext::Riding, EContext::Carry })
        {
            AddRow(Context, EAction::WalkToggle, EKeys::LeftControl, None, None);
        }

        AddRow(EContext::Menu, EAction::Move, None, None, EKeys::Gamepad_Left2D);
        AddRow(EContext::Menu, EAction::MoveForward, EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up);
        AddRow(EContext::Menu, EAction::MoveBack, EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down);
        AddRow(EContext::Menu, EAction::MoveLeft, EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left);
        AddRow(EContext::Menu, EAction::MoveRight, EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right);
        AddRow(EContext::Menu, EAction::Primary, EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom);
        AddRow(EContext::Menu, EAction::Back, EKeys::Escape, EKeys::BackSpace, EKeys::Gamepad_FaceButton_Right);
        AddRow(EContext::Menu, EAction::Adjust, EKeys::R, None, EKeys::Gamepad_FaceButton_Left);
        AddRow(EContext::Menu, EAction::Pause, None, None, EKeys::Gamepad_Special_Right);
    }

    /** Built on first use: EKeys are globals of another module, so a static table could run before them. */
    const FTables& Get()
    {
        static const FTables Tables;
        return Tables;
    }
}

const FTNWKInputActionInfo& FTNWKInputActionRegistry::GetInfo(ETNWKInputAction Action)
{
    return TNWKInputRegistryPrivate::Get().Infos[static_cast<int32>(Action)];
}

TConstArrayView<FTNWKInputBindingRow> FTNWKInputActionRegistry::GetRows()
{
    return TNWKInputRegistryPrivate::Get().Rows;
}

int32 FTNWKInputActionRegistry::FindRow(ETNWKInputContext Context, ETNWKInputAction Action)
{
    return TNWKInputRegistryPrivate::Get().Rows.IndexOfByPredicate([Context, Action](const FTNWKInputBindingRow& Row)
    {
        return Row.Context == Context && Row.Action == Action;
    });
}

const TCHAR* FTNWKInputActionRegistry::GetContextId(ETNWKInputContext Context)
{
    switch (Context)
    {
    case ETNWKInputContext::Shared: return TEXT("Shared");
    case ETNWKInputContext::OnFoot: return TEXT("OnFoot");
    case ETNWKInputContext::Riding: return TEXT("Riding");
    case ETNWKInputContext::Carry: return TEXT("Carry");
    case ETNWKInputContext::Menu: return TEXT("Menu");
    default: return TEXT("None");
    }
}

const TCHAR* FTNWKInputActionRegistry::GetFamilyId(ETNWKInputFamily Family)
{
    return Family == ETNWKInputFamily::Gamepad ? TEXT("Pad") : TEXT("KBM");
}

bool FTNWKInputActionRegistry::CanBeActiveTogether(ETNWKInputContext A, ETNWKInputContext B)
{
    if (A == B)
    {
        return true;
    }
    if (A == ETNWKInputContext::Menu || B == ETNWKInputContext::Menu)
    {
        return false;
    }
    return A == ETNWKInputContext::Shared || B == ETNWKInputContext::Shared;
}

ETNWKInputFamily FTNWKInputActionRegistry::GetKeyFamily(const FKey& Key)
{
    return Key.IsGamepadKey() ? ETNWKInputFamily::Gamepad : ETNWKInputFamily::KeyboardMouse;
}

FKey FTNWKInputActionRegistry::GetReservedKey(ETNWKInputAction Action, ETNWKInputFamily Family)
{
    return Action != ETNWKInputAction::Pause ? FKey() : Family == ETNWKInputFamily::Gamepad ? EKeys::Gamepad_Special_Right : EKeys::Escape;
}

bool FTNWKInputActionRegistry::IsReservedFrom(ETNWKInputContext Context, ETNWKInputAction Action, const FKey& Key)
{
    return Context != ETNWKInputContext::Menu && Action != ETNWKInputAction::Pause && (Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right);
}

bool FTNWKInputActionRegistry::IsStickDirection(const FKey& Key)
{
    return Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::Gamepad_LeftStick_Down
        || Key == EKeys::Gamepad_LeftStick_Left || Key == EKeys::Gamepad_LeftStick_Right
        || Key == EKeys::Gamepad_RightStick_Up || Key == EKeys::Gamepad_RightStick_Down
        || Key == EKeys::Gamepad_RightStick_Left || Key == EKeys::Gamepad_RightStick_Right;
}

bool FTNWKInputActionRegistry::IsBindableKey(const FKey& Key, ETNWKInputFamily Family)
{
    if (!Key.IsValid() || !Key.IsDigital() || Key.IsTouch() || Key.IsGesture() || Key.IsVirtual() || GetKeyFamily(Key) != Family)
    {
        return false;
    }
    return !IsStickDirection(Key) && Key != EKeys::AnyKey && Key != EKeys::Tilde && Key != EKeys::F11
        && Key != EKeys::LeftCommand && Key != EKeys::RightCommand;
}

#undef LOCTEXT_NAMESPACE
