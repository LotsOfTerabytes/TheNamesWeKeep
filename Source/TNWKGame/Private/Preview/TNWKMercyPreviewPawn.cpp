#include "Preview/TNWKMercyPreviewPawn.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"

ATNWKMercyPreviewPawn::ATNWKMercyPreviewPawn()
{
    PrimaryActorTick.bCanEverTick = false;
    GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);
    bUseControllerRotationYaw = true;
    GetCharacterMovement()->bOrientRotationToMovement = false;
    GetCharacterMovement()->MaxWalkSpeed = 300.0f;

    USpringArmComponent* Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
    Arm->SetupAttachment(GetCapsuleComponent());
    Arm->TargetArmLength = 320.0f;
    Arm->SetRelativeLocation(FVector(0.0f, 0.0f, 70.0f));
    Arm->bUsePawnControlRotation = true;

    UCameraComponent* Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(Arm, USpringArmComponent::SocketName);
    Camera->bUsePawnControlRotation = false;
}

void ATNWKMercyPreviewPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &ATNWKMercyPreviewPawn::MoveForward);
    PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &ATNWKMercyPreviewPawn::MoveRight);
    PlayerInputComponent->BindAxis(TEXT("Turn"), this, &ATNWKMercyPreviewPawn::Turn);
    PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &ATNWKMercyPreviewPawn::LookUp);
}

void ATNWKMercyPreviewPawn::MoveForward(float Value)
{
    if (Controller && Value != 0.0f)
    {
        AddMovementInput(GetActorForwardVector(), Value);
    }
}

void ATNWKMercyPreviewPawn::MoveRight(float Value)
{
    if (Controller && Value != 0.0f)
    {
        AddMovementInput(GetActorRightVector(), Value);
    }
}

void ATNWKMercyPreviewPawn::Turn(float Value)
{
    AddControllerYawInput(Value);
}

void ATNWKMercyPreviewPawn::LookUp(float Value)
{
    AddControllerPitchInput(Value);
}
