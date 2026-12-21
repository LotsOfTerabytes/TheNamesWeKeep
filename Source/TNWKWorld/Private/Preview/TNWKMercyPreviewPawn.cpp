#include "Preview/TNWKMercyPreviewPawn.h"

#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

ATNWKMercyPreviewPawn::ATNWKMercyPreviewPawn()
{
    PrimaryActorTick.bCanEverTick = true;
    bUseControllerRotationYaw = true;
    GetCharacterMovement()->MaxWalkSpeed = 380.f;
    GetCharacterMovement()->JumpZVelocity = 370.f;
    GetCharacterMovement()->bOrientRotationToMovement = false;

    PreviewCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("PreviewCamera"));
    PreviewCamera->SetupAttachment(RootComponent);
    PreviewCamera->SetRelativeLocation(FVector(0.0, 0.0, 62.0));
    PreviewCamera->bUsePawnControlRotation = true;
}

void ATNWKMercyPreviewPawn::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    APlayerController* Player = Cast<APlayerController>(Controller);
    if (!Player || !Player->IsLocalController() || Player->IsMoveInputIgnored() || Player->IsLookInputIgnored())
    {
        return;
    }

    const float Forward = (Player->IsInputKeyDown(EKeys::W) ? 1.f : 0.f) -
        (Player->IsInputKeyDown(EKeys::S) ? 1.f : 0.f) + Player->GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
    const float Right = (Player->IsInputKeyDown(EKeys::D) ? 1.f : 0.f) -
        (Player->IsInputKeyDown(EKeys::A) ? 1.f : 0.f) + Player->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
    FVector2D Move(Forward, Right);
    if (Move.SizeSquared() > 1.0)
    {
        Move.Normalize();
    }
    AddMovementInput(GetActorForwardVector(), Move.X);
    AddMovementInput(GetActorRightVector(), Move.Y);

    float MouseX = 0.f;
    float MouseY = 0.f;
    Player->GetInputMouseDelta(MouseX, MouseY);
    constexpr float TurnSpeed = 95.f;
    constexpr float MouseSensitivity = 0.16f;
    const auto StickValue = [Player](const FKey& Key)
    {
        const float Value = Player->GetInputAnalogKeyState(Key);
        return FMath::Abs(Value) > 0.15f ? Value : 0.f;
    };
    AddControllerYawInput(MouseX * MouseSensitivity + StickValue(EKeys::Gamepad_RightX) * TurnSpeed * DeltaSeconds);
    AddControllerPitchInput(-MouseY * MouseSensitivity + StickValue(EKeys::Gamepad_RightY) * TurnSpeed * DeltaSeconds);

    if (Player->WasInputKeyJustPressed(EKeys::SpaceBar) || Player->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom))
    {
        Jump();
    }
    else if (Player->WasInputKeyJustReleased(EKeys::SpaceBar) || Player->WasInputKeyJustReleased(EKeys::Gamepad_FaceButton_Bottom))
    {
        StopJumping();
    }
}
