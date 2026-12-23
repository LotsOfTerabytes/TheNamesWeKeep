#include "Player/TNWKPlayerCharacter.h"

#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Horse/TNWKHorse.h"
#include "Horse/TNWKHorseRiderComponent.h"
#include "TimerManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interaction/TNWKInteractableComponent.h"
#include "Interaction/TNWKInteractableSubsystem.h"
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
    constexpr float FallbackWalk = 165.0f;
    constexpr float FallbackJog = 390.0f;
    constexpr float FallbackRun = 620.0f;

    bool IsUnderway(ETNWKInteractionResult Result)
    {
        return Result == ETNWKInteractionResult::Started
            || Result == ETNWKInteractionResult::Continued
            || Result == ETNWKInteractionResult::Resumed
            || Result == ETNWKInteractionResult::Committed;
    }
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
    // Full speed in about a fifth of a second and a stop within a step: weight belongs to the figure, not the keys.
    Move->RotationRate = FRotator(0.0f, 900.0f, 0.0f);
    Move->MaxWalkSpeed = FallbackJog;
    Move->MaxAcceleration = 2600.0f;
    Move->BrakingDecelerationWalking = 2600.0f;
    Move->GroundFriction = 9.0f;
    Move->MaxStepHeight = 50.0f;
    Move->SetWalkableFloorAngle(50.0f);
    Move->JumpZVelocity = 430.0f;
    Move->GravityScale = 1.25f;
    Move->AirControl = 0.4f;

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

    Focus->OnFocusChanged.AddDynamic(this, &ATNWKPlayerCharacter::HandleFocusChanged);
    if (UWorld* World = GetWorld())
    {
        if (UTNWKInteractableSubsystem* Interactables = World->GetSubsystem<UTNWKInteractableSubsystem>())
        {
            InteractionEventHandle = Interactables->OnInteractionEvent().AddUObject(this, &ATNWKPlayerCharacter::HandleInteractionEvent);
        }
    }
}

void ATNWKPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ReleaseAllVerbs();
    if (UWorld* World = GetWorld())
    {
        if (UTNWKInteractableSubsystem* Interactables = World->GetSubsystem<UTNWKInteractableSubsystem>())
        {
            Interactables->OnInteractionEvent().Remove(InteractionEventHandle);
        }
    }
    InteractionEventHandle.Reset();
    Super::EndPlay(EndPlayReason);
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
        if (USkeletalMesh* PlayableMesh = Definition->Mesh.LoadSynchronous())
        {
            GetMesh()->SetSkeletalMeshAsset(PlayableMesh);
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
    ReleaseAllVerbs();
    ApplyDefinition(NewProtagonist);
    OnProtagonistChanged.Broadcast(NewProtagonist, Old);
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Camera target and interactor

FVector ATNWKPlayerCharacter::GetCameraPivotLocation() const
{
    // Riding: the horse's capsule at saddle height, steady through every gait.
    if (const ATNWKHorse* Horse = CurrentHorse.Get())
    {
        return Horse->GetActorLocation() + FVector(0.0, 0.0, SaddleHeightOffset);
    }
    return GetActorLocation();
}

FVector ATNWKPlayerCharacter::GetCameraPivotBob() const
{
    // The saddle's movement over the steady pivot; the camera adds it only with the head-bob option on.
    const ATNWKHorse* Horse = CurrentHorse.Get();
    const UTNWKHorseRiderComponent* RiderComponent = Horse ? Horse->GetRiderComponent() : nullptr;
    if (!RiderComponent)
    {
        return FVector::ZeroVector;
    }
    const double SaddleZ = RiderComponent->GetSaddleTransform().GetLocation().Z;
    return FVector(0.0, 0.0, SaddleZ - (Horse->GetActorLocation().Z + SaddleHeightOffset));
}

float ATNWKPlayerCharacter::GetCameraFacingYaw() const
{
    if (const ATNWKHorse* Horse = CurrentHorse.Get())
    {
        return static_cast<float>(Horse->GetActorRotation().Yaw);
    }
    return static_cast<float>(GetActorRotation().Yaw);
}

FVector ATNWKPlayerCharacter::GetCameraTargetVelocity() const
{
    if (const ATNWKHorse* Horse = CurrentHorse.Get())
    {
        return Horse->GetVelocity();
    }
    return GetVelocity();
}

FTNWKHoldSettings ATNWKPlayerCharacter::GetHoldSettings() const
{
    FTNWKHoldSettings Hold = PlayerHold;
    Hold.bAssist = Hold.bAssist || (Focus && Focus->IsAssistMode());
    return Hold;
}

// ---------------------------------------------------------------------------------------------------------------
// Movement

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
    if (ATNWKHorse* Horse = CurrentHorse.Get())
    {
        Horse->ClearIntents();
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

    if (PendingHorse.IsValid())
    {
        // Mounting or dismounting: no locomotion until the seat or the ground is reached.
        Intent = FTNWKLocomotionIntent();
        Intent.CameraYaw = CameraYaw;
        return;
    }

    if (ATNWKHorse* Horse = CurrentHorse.Get())
    {
        // Held intents only (HRS-08): pace from the stick's deflection, or a held key; never a tap count.
        // The horse goes where the rider looks and pushes, the same as on foot, so nothing has to be relearnt.
        const float Push = FMath::Clamp(static_cast<float>(Frame.Move.Size()), 0.0f, 1.0f);
        if (Push < 0.05f)
        {
            Horse->ClearIntents();
        }
        else
        {
            bDismountWanted = false;
            const float Pace = Frame.bMoveFromStick
                ? (Frame.bRunActive ? FMath::Min(1.0f, Push * 1.25f) : Push)
                : (Frame.bRunActive ? 1.0f : bWalkToggled ? KeyboardWalkPace : KeyboardPace);
            Horse->SetHeadingIntent(CameraYaw + FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Frame.Move.X), static_cast<float>(Frame.Move.Y))), Pace);
        }
        if (bDismountWanted && !TryDismountHorse())
        {
            // Pulling up: the same press that asked is remembered until the horse has stopped.
            DismountPatience -= GetWorld()->GetDeltaSeconds();
            bDismountWanted = DismountPatience > 0.0f;
        }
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

    if (Frame.bJumpPressed && !bAiming)
    {
        Jump(); // CanJump refuses it in the air or while seated.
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
    const bool bNew = bAim && !IsMounted();
    if (bNew == bAiming)
    {
        return;
    }
    bAiming = bNew;
    UCharacterMovementComponent* Move = GetCharacterMovement();
    Move->bOrientRotationToMovement = !bAiming;
    Move->bUseControllerDesiredRotation = bAiming;
    GameplayCamera->SetModeActive(ETNWKCameraMode::Aim, bAiming);
}

// ---------------------------------------------------------------------------------------------------------------
// Verbs

ETNWKButtonRole ATNWKPlayerCharacter::ToButtonRole(ETNWKVerbRole VerbRole)
{
    switch (VerbRole)
    {
    case ETNWKVerbRole::Back:
        return ETNWKButtonRole::Back;
    case ETNWKVerbRole::Adjust:
        return ETNWKButtonRole::Adjust;
    case ETNWKVerbRole::Mount:
        return ETNWKButtonRole::MountOrDoor;
    default:
        return ETNWKButtonRole::Primary;
    }
}

void ATNWKPlayerCharacter::HandleFocusChanged(USceneComponent* NewFocus, USceneComponent* OldFocus)
{
    FocusedInteractable = Focus ? Focus->GetFocusedInteractable() : nullptr;
    RefreshFocusedVerbs();
}

void ATNWKPlayerCharacter::RefreshFocusedVerbs()
{
    FocusedVerbs.Reset();
    UTNWKInteractableComponent* Interactable = FocusedInteractable.Get();
    if (Interactable)
    {
        Interactable->GetAvailableVerbs(ITNWKInteractor::MakeContext(this), FocusedVerbs);
    }
    OnFocusVerbsChanged.Broadcast(Interactable, FocusedVerbs);
}

bool ATNWKPlayerCharacter::TryPressInteractable(ETNWKVerbRole VerbRole)
{
    UTNWKInteractableComponent* Interactable = FocusedInteractable.Get();
    if (!Interactable || IsMounted())
    {
        return false;
    }
    const ETNWKButtonRole ButtonRole = ToButtonRole(VerbRole);
    const FTNWKAvailableVerb* Verb = FocusedVerbs.FindByPredicate([ButtonRole](const FTNWKAvailableVerb& Candidate)
    {
        return Candidate.ButtonRole == ButtonRole;
    });
    if (!Verb)
    {
        return false;
    }

    const FTNWKInteractorContext Context = ITNWKInteractor::MakeContext(this);
    const ETNWKInteractionResult Result = Interactable->PressVerb(Context, Verb->VerbId);
    if (!IsUnderway(Result) && Result != ETNWKInteractionResult::Paused)
    {
        return Result != ETNWKInteractionResult::Unavailable;
    }

    const int32 Index = static_cast<int32>(VerbRole);
    HeldVerb[Index] = Verb->VerbId;
    HeldInteractable[Index] = Interactable;

    FTNWKCloseViewFraming Framing;
    FTransform CameraWorld;
    if (IsUnderway(Result) && Interactable->GetCloseView(Verb->VerbId, Framing, CameraWorld))
    {
        GameplayCamera->BeginFixedCloseView(CameraWorld, Framing.FieldOfViewDegrees, Framing.BlendInSeconds);
        CloseViewVerb = Verb->VerbId;
    }
    return true;
}

void ATNWKPlayerCharacter::ReleaseHeldVerb(ETNWKVerbRole VerbRole)
{
    const int32 Index = static_cast<int32>(VerbRole);
    if (HeldVerb[Index].IsNone())
    {
        return;
    }
    if (UTNWKInteractableComponent* Interactable = HeldInteractable[Index].Get())
    {
        Interactable->ReleaseVerb(ITNWKInteractor::MakeContext(this), HeldVerb[Index]);
    }
    HeldVerb[Index] = NAME_None;
    HeldInteractable[Index].Reset();
}

void ATNWKPlayerCharacter::ReleaseAllVerbs()
{
    for (int32 Index = 0; Index < RoleCount; ++Index)
    {
        ReleaseHeldVerb(static_cast<ETNWKVerbRole>(Index));
        bPrevDown[Index] = false;
    }
    if (!CloseViewVerb.IsNone())
    {
        GameplayCamera->EndFixedCloseView();
        CloseViewVerb = NAME_None;
    }
}

void ATNWKPlayerCharacter::UpdateVerbButtons(const FTNWKPlayerInputFrame& Frame)
{
    const bool Pressed[RoleCount] = { Frame.bPrimaryPressed, Frame.bBackPressed, Frame.bAdjustPressed, Frame.bMountPressed };
    const bool Down[RoleCount] = { Frame.bPrimaryDown, Frame.bBackDown, Frame.bAdjustDown, Frame.bMountDown };
    for (int32 Index = 0; Index < RoleCount; ++Index)
    {
        const ETNWKVerbRole VerbRole = static_cast<ETNWKVerbRole>(Index);
        if (Pressed[Index] && !TryPressInteractable(VerbRole))
        {
            RequestVerb(VerbRole);
        }
        if (bPrevDown[Index] && !Down[Index])
        {
            ReleaseHeldVerb(VerbRole);
        }
        bPrevDown[Index] = Down[Index];
    }
}

void ATNWKPlayerCharacter::HandleInteractionEvent(const FTNWKInteractionEvent& Event)
{
    if (Event.Interactor.Get() == static_cast<UObject*>(this))
    {
        const bool bEnded = Event.Type == ETNWKInteractionEventType::VerbCompleted
            || Event.Type == ETNWKInteractionEventType::VerbCancelled
            || Event.Type == ETNWKInteractionEventType::VerbFailed
            || Event.Type == ETNWKInteractionEventType::VerbInterrupted;
        const bool bPaused = Event.Type == ETNWKInteractionEventType::HoldPaused;
        if ((bEnded || bPaused) && Event.VerbId == CloseViewVerb)
        {
            GameplayCamera->EndFixedCloseView();
            CloseViewVerb = NAME_None;
        }
        if (bEnded)
        {
            for (int32 Index = 0; Index < RoleCount; ++Index)
            {
                if (HeldVerb[Index] == Event.VerbId)
                {
                    HeldVerb[Index] = NAME_None;
                    HeldInteractable[Index].Reset();
                }
            }
        }
    }

    // Any change on the focused object can change which verbs are offered (a pin out, a door off).
    if (FocusedInteractable.IsValid() && Event.Source.Get() == FocusedInteractable.Get())
    {
        RefreshFocusedVerbs();
    }
}

void ATNWKPlayerCharacter::RequestVerb(ETNWKVerbRole VerbRole)
{
    if (VerbRole == ETNWKVerbRole::Mount)
    {
        if (CurrentHorse.IsValid())
        {
            // At a canter this pulls the horse up first; riding on again forgets it.
            bDismountWanted = !TryDismountHorse();
            DismountPatience = 4.0f;
        }
        else if (CurrentMount.IsValid())
        {
            Dismount();
        }
        else if (PendingHorse.IsValid())
        {
            // A mount or dismount is under way; one press, nothing repeated.
        }
        else if (!TryMountNearbyHorse())
        {
            // No horse near: the mount stub is the fallback (US-HOR-01 replaces it).
            if (const UTNWKFocusTargetComponent* Target = Focus ? Focus->GetFocusedTarget() : nullptr)
            {
                if (Target->Kind == ETNWKFocusKind::Mount)
                {
                    MountStub(Cast<ATNWKMountStub>(Target->GetOwner()));
                }
            }
        }
    }
    OnVerbRequested.Broadcast(VerbRole, Focus ? Focus->GetFocusedComponent() : nullptr);
}

// ---------------------------------------------------------------------------------------------------------------
// Mount stub

bool ATNWKPlayerCharacter::MountStub(ATNWKMountStub* Mount)
{
    if (!Mount || IsMounted())
    {
        return false;
    }
    SetAiming(false);
    ReleaseAllVerbs();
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

// ---------------------------------------------------------------------------------------------------------------
// Horse rider (US-HOR-01, HRS-03)

FName ATNWKPlayerCharacter::GetRiderCharacterId() const
{
    return Protagonist == ETNWKPlayableCharacter::Nell ? FName(TEXT("nell")) : FName(TEXT("amos"));
}

bool ATNWKPlayerCharacter::TryMountNearbyHorse()
{
    UWorld* World = GetWorld();
    if (!World || IsMounted())
    {
        return false;
    }

    ATNWKHorse* Nearest = nullptr;
    double NearestDistSq = FMath::Square(static_cast<double>(MountSearchRadius));
    for (TActorIterator<ATNWKHorse> It(World); It; ++It)
    {
        ATNWKHorse* Horse = *It;
        const UTNWKHorseRiderComponent* RiderComponent = Horse ? Horse->GetRiderComponent() : nullptr;
        if (!RiderComponent || RiderComponent->GetMountState() != ETNWKMountState::Riderless)
        {
            continue;
        }
        const double DistSq = FVector::DistSquared(Horse->GetActorLocation(), GetActorLocation());
        if (DistSq < NearestDistSq)
        {
            NearestDistSq = DistSq;
            Nearest = Horse;
        }
    }
    if (!Nearest)
    {
        return false;
    }

    UTNWKHorseRiderComponent* RiderComponent = Nearest->GetRiderComponent();
    const double LeftDist = FVector::DistSquared(RiderComponent->GetMountPointTransform(ETNWKMountSide::Left).GetLocation(), GetActorLocation());
    const double RightDist = FVector::DistSquared(RiderComponent->GetMountPointTransform(ETNWKMountSide::Right).GetLocation(), GetActorLocation());
    const ETNWKMountSide Near = LeftDist <= RightDist ? ETNWKMountSide::Left : ETNWKMountSide::Right;
    const ETNWKMountSide Far = Near == ETNWKMountSide::Left ? ETNWKMountSide::Right : ETNWKMountSide::Left;

    for (const ETNWKMountSide Side : { Near, Far })
    {
        const ETNWKMountRefusal Refusal = RiderComponent->CanMount(this, Side);
        if (Refusal == ETNWKMountRefusal::None)
        {
            return RiderComponent->BeginMount(this, Side);
        }
        UE_LOG(LogTNWKPlayer, Log, TEXT("Mount from %s refused: %s."), Side == ETNWKMountSide::Left ? TEXT("left") : TEXT("right"),
            *UEnum::GetValueAsString(Refusal));
    }
    return false;
}

bool ATNWKPlayerCharacter::TryDismountHorse()
{
    ATNWKHorse* Horse = CurrentHorse.Get();
    UTNWKHorseRiderComponent* RiderComponent = Horse ? Horse->GetRiderComponent() : nullptr;
    if (!RiderComponent)
    {
        return false;
    }
    for (const ETNWKMountSide Side : { ETNWKMountSide::Left, ETNWKMountSide::Right })
    {
        if (RiderComponent->CanDismount(Side) == ETNWKMountRefusal::None)
        {
            Horse->ClearIntents();
            return RiderComponent->BeginDismount(Side);
        }
    }
    return false;
}

void ATNWKPlayerCharacter::OnHorseMountBegin(ATNWKHorse* Horse, ETNWKMountSide Side)
{
    PendingHorse = Horse;
    SetAiming(false);
    ReleaseAllVerbs();
    StopLocomotion();
    // No mount animation exists yet (character-animation): complete after a short beat instead of on a callback.
    GetWorldTimerManager().SetTimer(MountTimer, this, &ATNWKPlayerCharacter::HandleMountTimeout, MountTimeoutSeconds, false);
}

void ATNWKPlayerCharacter::HandleMountTimeout()
{
    ATNWKHorse* Horse = PendingHorse.Get();
    UTNWKHorseRiderComponent* RiderComponent = Horse ? Horse->GetRiderComponent() : nullptr;
    if (!RiderComponent || RiderComponent->GetMountState() != ETNWKMountState::Mounting || RiderComponent->GetRider() != this)
    {
        PendingHorse.Reset();
        return;
    }
    // The horse walked off before the seat was reached: cancel rather than snap across the gap.
    const double Gap = FVector::Dist(RiderComponent->GetMountPointTransform(RiderComponent->GetMountSide()).GetLocation(), GetActorLocation());
    if (Gap > MountSearchRadius)
    {
        RiderComponent->CancelMount();
        PendingHorse.Reset();
        UE_LOG(LogTNWKPlayer, Log, TEXT("Mount cancelled: the horse moved %.0f cm away."), Gap);
        return;
    }
    RiderComponent->CompleteMount();
}

void ATNWKPlayerCharacter::OnHorseMounted(ATNWKHorse* Horse, ETNWKMountSide Side)
{
    GetWorldTimerManager().ClearTimer(MountTimer);
    PendingHorse.Reset();
    CurrentHorse = Horse;
    GetCharacterMovement()->DisableMovement();
    SetActorEnableCollision(false);
    if (const UTNWKHorseRiderComponent* RiderComponent = Horse ? Horse->GetRiderComponent() : nullptr)
    {
        SaddleHeightOffset = static_cast<float>(RiderComponent->GetSaddleTransform().GetLocation().Z - Horse->GetActorLocation().Z);
    }
    // The horse cannot implement the camera target interface, so the rider drives the Mounted profile.
    GameplayCamera->SetRiddenActor(Horse);
    GameplayCamera->SetModeActive(ETNWKCameraMode::Mounted, true);
    Focus->SetFocusSuspended(true);
}

void ATNWKPlayerCharacter::OnHorseDismountBegin(ATNWKHorse* Horse, ETNWKMountSide Side)
{
    PendingHorse = Horse;
    GetWorldTimerManager().SetTimer(MountTimer, this, &ATNWKPlayerCharacter::HandleDismountTimeout, MountTimeoutSeconds, false);
}

void ATNWKPlayerCharacter::HandleDismountTimeout()
{
    ATNWKHorse* Horse = PendingHorse.Get();
    UTNWKHorseRiderComponent* RiderComponent = Horse ? Horse->GetRiderComponent() : nullptr;
    if (RiderComponent && RiderComponent->GetMountState() == ETNWKMountState::Dismounting)
    {
        RiderComponent->CompleteDismount();
        return;
    }
    // The horse went away mid-dismount: stand up where we are.
    DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    RestoreOnFoot();
}

void ATNWKPlayerCharacter::OnHorseDismounted(ATNWKHorse* Horse, ETNWKMountSide Side)
{
    GetWorldTimerManager().ClearTimer(MountTimer);
    if (Horse)
    {
        Horse->ClearIntents();
    }
    RestoreOnFoot();
}

void ATNWKPlayerCharacter::RestoreOnFoot()
{
    // Getting down puts him beside the horse at the height of his feet. On flat ground the floor pushes him back up; on a hillside he
    // would be waist-deep and stuck. Stand him on whatever is really under him.
    const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); // Not the actor's own answer: his collision is still off from riding, and that says 0.
    FCollisionQueryParams Under(SCENE_QUERY_STAT(TNWKDismount), false, this);
    if (const ATNWKHorse* Left = CurrentHorse.Get()) { Under.AddIgnoredActor(Left); }
    if (const ATNWKHorse* Tried = PendingHorse.Get()) { Under.AddIgnoredActor(Tried); }
    const FVector Here = GetActorLocation();
    FHitResult Ground;
    if (GetWorld()->SweepSingleByObjectType(Ground, Here + FVector(0, 0, 260), Here - FVector(0, 0, 400), FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(20.0f), Under)
        && Ground.ImpactNormal.Z > 0.5 && Here.Z < Ground.ImpactPoint.Z + Half + 1.0)
    {
        SetActorLocation(FVector(Here.X, Here.Y, Ground.ImpactPoint.Z + Half + 4.0), false, nullptr, ETeleportType::TeleportPhysics);
    }
    PendingHorse.Reset();
    CurrentHorse.Reset();
    bDismountWanted = false;
    SetActorEnableCollision(true);
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    GameplayCamera->SetRiddenActor(nullptr);
    GameplayCamera->SetModeActive(ETNWKCameraMode::Mounted, false);
    Focus->SetFocusSuspended(false);
}

void ATNWKPlayerCharacter::ApplyRiderPosture(const FTNWKRiderPostureTarget& Posture)
{
    // Kept for the rider animation layer (character-animation), which blends toward it.
    RiderPosture = Posture;
}
