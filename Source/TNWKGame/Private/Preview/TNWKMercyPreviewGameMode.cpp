#include "Preview/TNWKMercyPreviewGameMode.h"

#if UE_BUILD_SHIPPING
ATNWKMercyPreviewGameMode::ATNWKMercyPreviewGameMode() = default;
#endif

#if !UE_BUILD_SHIPPING

#include "Camera/PlayerCameraManager.h"
#include "Components/InputComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "InputCoreTypes.h"
#include "Preview/TNWKMercyPreviewPawn.h"
#include "TimerManager.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryState.h"
#include "WorldState/TNWKStorySubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogMercyPreview, Log, All);

namespace
{
    const FName P01Button(TEXT("MercyP01"));
    const FName C404Button(TEXT("MercyC404"));
    constexpr float FadeSeconds = 0.18f;
}

ATNWKMercyPreviewGameMode::ATNWKMercyPreviewGameMode()
{
    DefaultPawnClass = ATNWKMercyPreviewPawn::StaticClass();
    PlayerControllerClass = ATNWKMercyPreviewController::StaticClass();
    HUDClass = ATNWKMercyPreviewHUD::StaticClass();
}

void ATNWKMercyPreviewGameMode::BeginPlay()
{
    Super::BeginPlay();
    ApplyBeat(false);
}

void ATNWKMercyPreviewGameMode::RequestBeat(bool bLater)
{
    if (bSwitching)
    {
        return;
    }

    APlayerController* Controller = GetWorld()->GetFirstPlayerController();
    APlayerCameraManager* Camera = Controller ? Controller->PlayerCameraManager.Get() : nullptr;
    if (!Camera)
    {
        ApplyBeat(bLater);
        return;
    }

    bSwitching = true;
    Camera->StartCameraFade(0.f, 1.f, FadeSeconds, FLinearColor::Black, false, true);
    GetWorldTimerManager().SetTimer(SwitchTimer,
        FTimerDelegate::CreateUObject(this, &ATNWKMercyPreviewGameMode::FinishSwitch, bLater), FadeSeconds, false);
}

void ATNWKMercyPreviewGameMode::FinishSwitch(bool bLater)
{
    ApplyBeat(bLater);
    if (APlayerController* Controller = GetWorld()->GetFirstPlayerController())
    {
        if (APlayerCameraManager* Camera = Controller->PlayerCameraManager)
        {
            Camera->StartCameraFade(1.f, 0.f, FadeSeconds, FLinearColor::Black, false, false);
        }
    }
    bSwitching = false;
}

bool ATNWKMercyPreviewGameMode::ApplyBeat(bool bLater)
{
    UTNWKStorySubsystem* Story = GetGameInstance()->GetSubsystem<UTNWKStorySubsystem>();
    FString Error;
    bool bSelected = false;
    if (Story && Story->IsReady())
    {
        Story->DebugProfile = bLater ? TEXT("qa.c4_04.low_fund") : TEXT("generous");
        bSelected = bLater
            ? Story->DebugSetBeat(TEXT("C4_04"), EStoryBeatPhase::Running, Error)
            : Story->DebugSetBeat(TEXT("P01"), EStoryBeatPhase::After, Error);
    }
    if (bSelected)
    {
        const IStoryState& State = *Story->GetStoryState();
        const FStoryVariantDef* Peg = State.Resolve(TEXT("mercy.reading_room.bea_peg"));
        const FStoryVariantDef* Jar = State.Resolve(TEXT("mercy.fund_jar"));
        const FStoryVariantDef* Table = State.Resolve(TEXT("mercy.table.short_leg"));
        if (Peg && Jar && Table)
        {
            for (TActorIterator<AActor> It(GetWorld()); It; ++It)
            {
                if (It->ActorHasTag(TEXT("TNWK.Yard.Hat")))
                {
                    It->SetActorHiddenInGame(Peg->Id != TEXT("bea_hat"));
                }
                if (It->ActorHasTag(TEXT("TNWK.Yard.JarHalf")))
                {
                    It->SetActorHiddenInGame(Jar->Id != TEXT("half"));
                }
                if (It->ActorHasTag(TEXT("TNWK.Yard.JarLow")))
                {
                    It->SetActorHiddenInGame(Jar->Id != TEXT("low"));
                }
            }
            BeatCaption = FString::Printf(TEXT("%s  |  %s"),
                *State.CurrentBeat().Mission.ToString(), *FStoryDay::Format(State.StoryDate()));
            UE_LOG(LogMercyPreview, Display, TEXT("%s: table=%s peg=%s jar=%s"),
                *BeatCaption, *Table->Id.ToString(), *Peg->Id.ToString(), *Jar->Id.ToString());
            return true;
        }
    }
    BeatCaption = TEXT("Story snapshot unavailable");
    UE_LOG(LogMercyPreview, Error, TEXT("Could not apply the requested Mercy yard beat. %s"), *Error);
    return false;
}

void ATNWKMercyPreviewController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindKey(EKeys::F1, IE_Pressed, this, &ATNWKMercyPreviewController::PickP01);
    InputComponent->BindKey(EKeys::F2, IE_Pressed, this, &ATNWKMercyPreviewController::PickC404);
    InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ATNWKMercyPreviewController::TogglePicker);
}

void ATNWKMercyPreviewController::TogglePicker()
{
    bPickerOpen = !bPickerOpen;
    bShowMouseCursor = bPickerOpen;
    bEnableClickEvents = bPickerOpen;
    SetIgnoreLookInput(bPickerOpen);
    SetIgnoreMoveInput(bPickerOpen);
    if (bPickerOpen)
    {
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false);
        SetInputMode(Mode);
    }
    else
    {
        SetInputMode(FInputModeGameOnly());
    }
}

void ATNWKMercyPreviewController::PickP01()
{
    Pick(false);
}

void ATNWKMercyPreviewController::PickC404()
{
    Pick(true);
}

void ATNWKMercyPreviewController::Pick(bool bLater)
{
    if (bPickerOpen)
    {
        TogglePicker();
    }
    if (ATNWKMercyPreviewGameMode* Mode = GetWorld()->GetAuthGameMode<ATNWKMercyPreviewGameMode>())
    {
        Mode->RequestBeat(bLater);
    }
}

void ATNWKMercyPreviewHUD::DrawHUD()
{
    Super::DrawHUD();
    const ATNWKMercyPreviewGameMode* Mode = GetWorld()->GetAuthGameMode<ATNWKMercyPreviewGameMode>();
    const ATNWKMercyPreviewController* Controller = Cast<ATNWKMercyPreviewController>(GetOwningPlayerController());
    if (!Canvas || !Mode || !Controller)
    {
        return;
    }

    UFont* Font = GEngine->GetLargeFont();
    const FLinearColor Panel(0.025f, 0.02f, 0.016f, 0.90f);
    const FLinearColor Text(0.96f, 0.92f, 0.81f);
    DrawRect(Panel, 20.f, 20.f, 510.f, 94.f);
    DrawText(Mode->GetBeatCaption(), Text, 36.f, 32.f, Font);
    DrawText(TEXT("WASD Walk   Mouse Look   Space Jump"), Text, 36.f, 60.f, Font);
    DrawText(TEXT("Tab Story picker   F1 P01   F2 C4_04"), Text, 36.f, 84.f, Font);

    if (Controller->IsPickerOpen())
    {
        const FVector2D Origin((Canvas->SizeX - 370.f) / 2.f, (Canvas->SizeY - 178.f) / 2.f);
        DrawRect(Panel, Origin.X, Origin.Y, 370.f, 178.f);
        DrawText(TEXT("Mercy yard story picker"), Text, Origin.X + 16.f, Origin.Y + 14.f, Font);
        const FVector2D First = Origin + FVector2D(16.f, 48.f);
        const FVector2D Second = Origin + FVector2D(16.f, 106.f);
        const FVector2D Size(338.f, 48.f);
        const FLinearColor Button(0.23f, 0.15f, 0.09f, 1.f);
        DrawRect(Button, First.X, First.Y, Size.X, Size.Y);
        DrawRect(Button, Second.X, Second.Y, Size.X, Size.Y);
        DrawText(TEXT("P01   18 April 1903"), Text, First.X + 12.f, First.Y + 12.f, Font);
        DrawText(TEXT("C4_04   2 September 1903"), Text, Second.X + 12.f, Second.Y + 12.f, Font);
        AddHitBox(First, Size, P01Button, true);
        AddHitBox(Second, Size, C404Button, true);
    }
}

void ATNWKMercyPreviewHUD::NotifyHitBoxClick(FName BoxName)
{
    if (ATNWKMercyPreviewController* Controller = Cast<ATNWKMercyPreviewController>(GetOwningPlayerController()))
    {
        if (BoxName == P01Button)
        {
            Controller->PickP01();
        }
        else if (BoxName == C404Button)
        {
            Controller->PickC404();
        }
    }
}

#endif
