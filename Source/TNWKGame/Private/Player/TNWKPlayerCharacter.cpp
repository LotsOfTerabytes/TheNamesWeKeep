#include "Player/TNWKPlayerCharacter.h"

#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Player/TNWKFocusTargetComponent.h"
#include "Player/TNWKGameplayCameraComponent.h"
#include "Player/TNWKInteractionFocusComponent.h"
#include "Player/TNWKMountStub.h"
#include "Player/TNWKPlayableCharacterDefinition.h"
#include "UObject/ConstructorHelpers.h"

FTNWKIsCoveredQuery ATNWKPlayerCharacter::IsCoveredQuery;

namespace
{
    constexpr float CapsuleRadius = 34.0f;
    constexpr float CapsuleHalfHeight = 88.0f;
    constexpr float FallbackWalk = 150.0f;
    constexpr float FallbackJog = 320.0f;
    constexpr float FallbackRun = 520.0f;
}

ATNWKPlayerCharacter::ATNWKPlayerCharacter(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    // Movement ticks as a component; the actor itself has nothing to do per frame.
    PrimaryActorTick.bCanEverTick = false;

    GetCapsuleComponent()->InitCapsuleSize(CapsuleRadius, CapsuleHalfHeight);

    bUseControllerRotationPitch = false;
    bUseControllerRotationYaw = false;
    bUseControllerRotationRoll = false;

    UCharacterMovementComponent* Move = GetCharacterMovement();
    Move->bOrientRotationToMovement = true;
    Move->bUseControllerDesiredRotation = false;
    Move->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
    Move->MaxWalkSpeed = FallbackJog;
    Move->MaxAcceleration = 1400.0f;
    Move->BrakingDecelerationWalking = 1600.0f;

    GetMesh()->SetRelativeLocation(FVector(0.0, 0.0, -CapsuleHalfHeight));
    GetMesh()->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));

    TempBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TEMP_Body"));
    TempBody->SetupAttachment(GetCapsuleComponent());
    TempBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TempBody->SetCanEverAffectNavigation(false);
    // Engine basic cylinder (100 cm), scaled to the capsule.
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if (Cylinder.Succeeded())
    {
        TempBody->SetStaticMesh(Cylinder.Object);
    }
    TempBody->SetRelativeScale3D(FVector(CapsuleRadius * 2.0 / 100.0, CapsuleRadius * 2.0 / 100.0, CapsuleHalfHeight * 2.0 / 100.0));

    GameplayCamera = CreateDefaultSubobject<UTNWKGameplayCameraComponent>(TEXT("GameplayCamera"));
    GameplayCamera->SetupAttachment(GetCapsuleComponent());

    Focus = CreateDefaultSubobject<UTNWKInteractionFocusComponent>(TEXT("Focus"));
}

void ATNWKPlayerCharacter::BeginPlay()
{
    Super::BeginPlay();
    ApplyDefinition(Protagonist);
    GameplayCamera->AddFadeSubject(GetMesh());
    GameplayCamera->AddFadeSubject(TempBody);
}

const UTNWKPlayableCharacterDefinition* ATNWKPlayerCharacter::GetDefinition(ETNWKPlayableCharacter Which) const
{
    return Which == ETNWKPlayableCharacter::Nell ? NellDefinition.Get() : AmosDefinition.Get();
}

void ATNWKPlayerCharacter::ApplyDefinition(ETNWKPlayableCharacter Which)
{
    Protagonist = Which;
    const UTNWKPlayableCharacterDefinition* Definition = GetDefinition(Which);

    bool bHasMesh = false;
    if (Definition)
    {
        // Loads happen under cover (swaps) or at start; never mid-play in view.
        if (USkeletalMesh* Mesh = Definition->Mesh.LoadSynchronous())
        {
            GetMesh()->SetSkeletalMeshAsset(Mesh);
            bHasMesh = true;
        }
        if (UClass* AnimClass = Definition->AnimClass.LoadSynchronous())
        {
            GetMesh()->SetAnimInstanceClass(AnimClass);
        }
    }
    TempBody->SetVisibility(!bHasMesh);
    GameplayCamera->SetPlayableCharacter(Which, Definition ? Definition->CameraProfiles.Get() : nullptr);
}

bool ATNWKPlayerCharacter::SwapProtagonist(ETNWKPlayableCharacter NewProtagonist)
{
    if (NewProtagonist == Protagonist)
    {
        return true;
    }
    if (IsCoveredQuery.IsBound())
    {
        if (!IsCoveredQuery.Execute(GetWorld()))
        {
            UE_LOG(LogTNWKPlayer, Warning, TEXT("Protagonist swap refused: the screen is not covered (D-WS-04)."));
            return false;
        }
    }
    else
    {
        UE_LOG(LogTNWKPlayer, Warning, TEXT("Protagonist swap with no Cover API bound; allowed for the prototype only."));
    }

    const ETNWKPlayableCharacter Old = Protagonist;
    ApplyDefinition(NewProtagonist);
    OnProtagonistChanged.Broadcast(NewProtagonist, Old);
    return true;
}

FVector ATNWKPlayerCharacter::GetCameraPivotLocation() const
{
    return GetActorLocation();
}

float ATNWKPlayerCharacter::GetCameraFacingYaw() const
{
    return static_cast<float>(GetActorRotation().Yaw);
}

FVector ATNWKPlayerCharacter::GetCameraTargetVelocity() const
{
    return GetVelocity();
}

ETNWKMoveGait ATNWKPlayerCharacter::ResolveGait(float Magnitude, bool bFromStick, bool bWalkToggled, bool bRunActive)
{
    if (Magnitude < 0.05f)
    {
        return ETNWKMoveGait::Idle;
    }
    if (bRunActive)
    {
        return ETNWKMoveGait::Run;
    }
    if (bWalkToggled)
    {
        return ETNWKMoveGait::Walk;
    }
    if (!bFromStick)
    {
        return ETNWKMoveGait::Jog;
    }
    if (Magnitude < 0.55f)
    {
        return ETNWKMoveGait::Walk;
    }
    if (Magnitude < 0.9f)
    {
        return ETNWKMoveGait::Jog;
    }
    return ETNWKMoveGait::Run;
}

void ATNWKPlayerCharacter::StopLocomotion()
{
    Intent = FTNWKLocomotionIntent();
    if (LocomotionIntentHandler.IsBound())
    {
        LocomotionIntentHandler.Execute(Intent);
    }
    if (ATNWKMountStub* Mount = CurrentMount.Get())
    {
        Mount->SetRiderInput(FVector2D::ZeroVector);
    }
}

void ATNWKPlayerCharacter::ApplyInputFrame(const FTNWKPlayerInputFrame& Frame, float CameraYaw)
{
    if (Frame.bWalkTogglePressed)
    {
        bWalkToggled = !bWalkToggled;
    }

    if (ATNWKMountStub* Mount = CurrentMount.Get())
    {
        Mount->SetRiderInput(Frame.Move);
        Intent = FTNWKLocomotionIntent();
        Intent.CameraYaw = CameraYaw;
        return;
    }

    const float Magnitude = FMath::Clamp(static_cast<float>(Frame.Move.Size()), 0.0f, 1.0f);
    ETNWKMoveGait Gait = ResolveGait(Magnitude, Frame.bMoveFromStick, bWalkToggled, Frame.bRunActive);
    if (bAiming && Gait == ETNWKMoveGait::Run)
    {
        Gait = ETNWKMoveGait::Jog;
    }

    const FRotator YawRotation(0.0f, CameraYaw, 0.0f);
    const FVector Forward = YawRotation.RotateVector(FVector::ForwardVector);
    const FVector Right = YawRotation.RotateVector(FVector::RightVector);
    const FVector Direction = (Forward * Frame.Move.Y + Right * Frame.Move.X).GetSafeNormal2D();

    const UTNWKPlayableCharacterDefinition* Definition = GetDefinition(Protagonist);
    float Speed = 0.0f;
    switch (Gait)
    {
    case ETNWKMoveGait::Walk:
        Speed = Definition ? Definition->WalkSpeed : FallbackWalk;
        break;
    case ETNWKMoveGait::Jog:
        Speed = Definition ? Definition->JogSpeed : FallbackJog;
        break;
    case ETNWKMoveGait::Run:
        Speed = Definition ? Definition->RunSpeed : FallbackRun;
        break;
    default:
        break;
    }

    Intent.WorldDirection = Gait == ETNWKMoveGait::Idle ? FVector::ZeroVector : Direction;
    Intent.Magnitude = Gait == ETNWKMoveGait::Idle ? 0.0f : (Frame.bMoveFromStick ? Magnitude : 1.0f);
    Intent.Gait = Gait;
    Intent.DesiredSpeed = Speed;
    Intent.CameraYaw = CameraYaw;
    Intent.bStrafe = bAiming;
    Intent.bFromStick = Frame.bMoveFromStick;

    if (LocomotionIntentHandler.IsBound())
    {
        LocomotionIntentHandler.Execute(Intent);
        return;
    }

    // Stand-in until US-ANI-03: Character Movement moves the capsule from the intent.
    if (Gait != ETNWKMoveGait::Idle)
    {
        GetCharacterMovement()->MaxWalkSpeed = Speed;
        AddMovementInput(Direction, 1.0f);
    }
}

void ATNWKPlayerCharacter::SetAiming(bool bAim)
{
    if (bAim == bAiming)
    {
        return;
    }
    bAiming = bAim && !IsMounted();
    UCharacterMovementComponent* Move = GetCharacterMovement();
    Move->bOrientRotationToMovement = !bAiming;
    Move->bUseControllerDesiredRotation = bAiming;
    GameplayCamera->SetModeActive(ETNWKCameraMode::Aim, bAiming);
}

void ATNWKPlayerCharacter::RequestVerb(ETNWKVerbRole Role)
{
    UTNWKFocusTargetComponent* Focused = Focus ? Focus->GetFocusedTarget() : nullptr;
    if (Role == ETNWKVerbRole::Mount)
    {
        if (IsMounted())
        {
            Dismount();
        }
        else if (Focused && Focused->Kind == ETNWKFocusKind::Mount)
        {
            MountStub(Cast<ATNWKMountStub>(Focused->GetOwner()));
        }
    }
    OnVerbRequested.Broadcast(Role, Focused);
}

bool ATNWKPlayerCharacter::MountStub(ATNWKMountStub* Mount)
{
    if (!Mount || IsMounted())
    {
        return false;
    }
    SetAiming(false);
    CurrentMount = Mount;
    GetCharacterMovement()->DisableMovement();
    SetActorEnableCollision(false);
    AttachToComponent(Mount->GetSaddle(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
    GameplayCamera->SetCameraTarget(Mount);
    Focus->SetFocusSuspended(true);
    return true;
}

void ATNWKPlayerCharacter::Dismount()
{
    ATNWKMountStub* Mount = CurrentMount.Get();
    CurrentMount.Reset();
    DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    if (Mount)
    {
        Mount->ClearRider();
        const FVector Side = -Mount->GetActorRightVector() * 120.0;
        SetActorLocationAndRotation(Mount->GetActorLocation() + Side + FVector(0.0, 0.0, CapsuleHalfHeight + 5.0),
            FRotator(0.0, Mount->GetActorRotation().Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
    }
    SetActorEnableCollision(true);
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    GameplayCamera->SetCameraTarget(nullptr);
    Focus->SetFocusSuspended(false);
}
