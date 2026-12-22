#include "Behaviour/TNWKHorseBehaviourComponent.h"
#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "Horse/TNWKHorse.h"
#include "Horse/TNWKHorseLog.h"
#include "Horse/TNWKHorseRiderComponent.h"
#include "Horse/TNWKHorseSteering.h"
#include "TNWKLog.h"

DECLARE_CYCLE_STAT(TEXT("Horse behaviour"), STAT_TNWKHorseBehaviour, STATGROUP_TNWK);

namespace TNWKHorseMind
{
    static constexpr float ThinkSeconds = 0.1f;
    /** A whistled horse stops this far off, out of arm's reach of nobody. */
    static constexpr float ArriveMetres = 2.3f;
    static constexpr float GiveUpComingSeconds = 120.0f;
    static constexpr float AlertSeconds = 2.0f;

    static float YawTo(const FVector& From, const FVector& To)
    {
        const FVector Way = To - From;
        return static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)));
    }

    static float Vary(const FRandomStream& Stream, float Low, float High)
    {
        return FMath::Lerp(Low, High, Stream.GetFraction());
    }

    static float Metres2D(const FVector& A, const FVector& B)
    {
        return static_cast<float>(FVector::Dist2D(A, B) / 100.0);
    }
}

UTNWKHorseBehaviourComponent::UTNWKHorseBehaviourComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickInterval = TNWKHorseMind::ThinkSeconds;
}

void UTNWKHorseBehaviourComponent::BeginPlay()
{
    Super::BeginPlay();
    Spirit.Initialize(static_cast<int32>(GetTypeHash(GetOwner()->GetName())));
    // Horses think on different frames.
    SetComponentTickInterval(TNWKHorseMind::ThinkSeconds * TNWKHorseMind::Vary(Spirit, 0.9f, 1.1f));
    if (UTNWKHorseSenseSubsystem* Senses = UTNWKHorseSenseSubsystem::Get(this))
    {
        Senses->AddHorse(*this);
    }
}

void UTNWKHorseBehaviourComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UTNWKHorseSenseSubsystem* Senses = UTNWKHorseSenseSubsystem::Get(this))
    {
        Senses->RemoveHorse(*this);
    }
    Super::EndPlay(EndPlayReason);
}

ATNWKHorse* UTNWKHorseBehaviourComponent::GetHorse() const
{
    return Cast<ATNWKHorse>(GetOwner());
}

// ---------------------------------------------------------------------------------------------------------------
// Orders

void UTNWKHorseBehaviourComponent::SetTask(ETNWKHorseTask NewTask, AActor* Who)
{
    const bool bChanged = Task != NewTask;
    Task = NewTask;
    Companion = Who;
    bCompanionSeen = false;
    CompanionSpeed = 0.0f;
    TaskSeconds = 0.0f;
    bOnTheMove = false;
    bHeadDown = false;
    bNarrow = false;
    NarrowFor = 0.0f;
    Journey.Reset();
    TalkRange = FTNWKTalkRange();
    if (ATNWKHorse* Horse = GetHorse())
    {
        Horse->ClearIntents();
    }
    if (bChanged)
    {
        OnTaskChanged.Broadcast(NewTask);
    }
}

void UTNWKHorseBehaviourComponent::Stay()
{
    SetTask(ETNWKHorseTask::Wait);
}

void UTNWKHorseBehaviourComponent::Graze(float RadiusMetres)
{
    SetTask(ETNWKHorseTask::Graze);
    GrazeHome = GetOwner()->GetActorLocation();
    GrazeSpot = GrazeHome;
    GrazeRadiusCm = FMath::Max(100.0f, RadiusMetres * 100.0f);
    NextGrazeStep = TNWKHorseMind::Vary(Spirit, 4.0f, 12.0f);
}

void UTNWKHorseBehaviourComponent::ComeTo(AActor* Who)
{
    const ATNWKHorse* Horse = GetHorse();
    if (!Who || !Horse)
    {
        return;
    }
    SetTask(ETNWKHorseTask::Come, Who);
    ResponseDelay = FTNWKHorseTemper::ResponseSeconds(Horse->GetBond());
}

void UTNWKHorseBehaviourComponent::Follow(AActor* Who)
{
    if (Who)
    {
        SetTask(ETNWKHorseTask::Follow, Who);
    }
}

void UTNWKHorseBehaviourComponent::Lead(AActor* Who)
{
    if (Who)
    {
        SetTask(ETNWKHorseTask::Led, Who);
    }
}

void UTNWKHorseBehaviourComponent::Tie()
{
    SetTask(ETNWKHorseTask::Tied);
}

void UTNWKHorseBehaviourComponent::RideWith(AActor* Leader, ETNWKRideShape Shape, int32 Place, int32 Side)
{
    if (!Leader || Leader == GetOwner())
    {
        return;
    }
    SetTask(ETNWKHorseTask::RideWith, Leader);
    RideShape = Shape;
    RidePlace = FMath::Max(1, Place);
    if (Side != 0)
    {
        RideSide = FMath::Sign(Side);
    }
    else
    {
        // Whichever side it is on already, so it never crosses the leader's path to join.
        const FVector Out = GetOwner()->GetActorLocation() - Leader->GetActorLocation();
        RideSide = FVector::DotProduct(Out, Leader->GetActorRightVector()) >= 0.0 ? 1 : -1;
    }
}

bool UTNWKHorseBehaviourComponent::TakeCare(ETNWKHorseCare Care)
{
    ATNWKHorse* Horse = GetHorse();
    const UWorld* World = GetWorld();
    if (!Horse || !World || Care == ETNWKHorseCare::Ride)
    {
        return false;
    }
    const bool bMoving = Horse->GetVelocity().SizeSquared2D() > FMath::Square(40.0);
    if (Care != ETNWKHorseCare::Calm && (bMoving || IsReacting()))
    {
        return false;
    }
    double& Last = LastCare[static_cast<int32>(Care)];
    const double Now = World->GetTimeSeconds();
    Horse->AddBond(FTNWKHorseTemper::BondGain(Care, Horse->GetBond(), static_cast<float>(FMath::Min(Now - Last, 1.0e6))));
    Last = Now;
    Fright.Soothe();
    return true;
}

void UTNWKHorseBehaviourComponent::SetHeldByScene(bool bHeld)
{
    bHeldByScene = bHeld;
    Fright.Reset();
    SetMood(ETNWKHorseMood::Settled, 0.0f);
    if (ATNWKHorse* Horse = GetHorse())
    {
        Horse->SetReflex(FTNWKHorseReflex());
    }
}

ETNWKWhistleResult UTNWKHorseBehaviourComponent::HearWhistle(AActor* Whistler)
{
    const ATNWKHorse* Horse = GetHorse();
    if (!Horse || !Whistler)
    {
        return ETNWKWhistleResult::NoHorse;
    }
    const bool bRidden = Horse->GetRiderComponent() && Horse->GetRiderComponent()->GetMountState() != ETNWKMountState::Riderless;
    if (bHeldByScene || bRidden || IsReacting() || Task == ETNWKHorseTask::Tied || Task == ETNWKHorseTask::Led)
    {
        return ETNWKWhistleResult::CannotCome;
    }
    const float Away = TNWKHorseMind::Metres2D(Horse->GetActorLocation(), Whistler->GetActorLocation());
    if (Away > FTNWKHorseTemper::WhistleRangeMetres(Horse->GetBond()))
    {
        return ETNWKWhistleResult::NoAnswer;
    }
    ComeTo(Whistler);
    return ETNWKWhistleResult::Coming;
}

// ---------------------------------------------------------------------------------------------------------------
// Fright

bool UTNWKHorseBehaviourComponent::IsReacting() const
{
    return Mood == ETNWKHorseMood::Shying || Mood == ETNWKHorseMood::Bolting || Mood == ETNWKHorseMood::Rearing;
}

void UTNWKHorseBehaviourComponent::SetMood(ETNWKHorseMood NewMood, float Seconds)
{
    MoodLeft = Seconds;
    if (Mood != NewMood)
    {
        Mood = NewMood;
        if (Mood != ETNWKHorseMood::Settled)
        {
            bHeadDown = false;
        }
        OnMoodChanged.Broadcast(Mood);
    }
}

void UTNWKHorseBehaviourComponent::Startle(ETNWKHorseStimulus Kind, const FVector& Location, float Strength, float RangeMetres)
{
    const ATNWKHorse* Horse = GetHorse();
    if (!Horse || bHeldByScene)
    {
        return;
    }
    const float Reaching = FTNWKHorseTemper::Reaching(Strength, TNWKHorseMind::Metres2D(Horse->GetActorLocation(), Location), RangeMetres);
    const bool bRidden = Horse->GetRiderComponent() && Horse->GetRiderComponent()->HasSeatedRider();
    const float Nerve = FTNWKHorseTemper::NerveAgainst(Horse->GetBond(), bRidden, TNWKHorseMind::Vary(Spirit, -1.0f, 1.0f));
    const ETNWKHorseMood Reaction = Fright.Startle(Reaching, Nerve);
    UE_LOG(LogTNWKHorses, Verbose, TEXT("%s is startled (kind %d): reaction %d."), *GetNameSafe(Horse), static_cast<int32>(Kind), static_cast<int32>(Reaction));
    if (Reaction != ETNWKHorseMood::Settled)
    {
        React(Reaction, Location);
    }
}

void UTNWKHorseBehaviourComponent::React(ETNWKHorseMood Reaction, const FVector& From)
{
    ATNWKHorse* Horse = GetHorse();
    if (!Horse || IsReacting())
    {
        return;
    }
    FrightFrom = From;
    const bool bRidden = Horse->GetRiderComponent() && Horse->GetRiderComponent()->HasSeatedRider();
    const bool bHeldFast = Task == ETNWKHorseTask::Tied || Task == ETNWKHorseTask::Led;
    if (bHeldFast && Reaction != ETNWKHorseMood::Alert)
    {
        // On a rope it cannot run: it throws its head up, or rears against it.
        Reaction = Reaction == ETNWKHorseMood::Shying ? ETNWKHorseMood::Alert : ETNWKHorseMood::Rearing;
    }
    if (Reaction == ETNWKHorseMood::Rearing)
    {
        if (TryThrow())
        {
            Reaction = ETNWKHorseMood::Bolting;
        }
        else if (Horse->RequestRear())
        {
            SetMood(ETNWKHorseMood::Rearing, Horse->GetGaitTable().RearDurationSeconds);
            return;
        }
        else
        {
            Reaction = ETNWKHorseMood::Bolting; // Too fast to rear.
        }
    }

    const float Facing = static_cast<float>(Horse->GetActorRotation().Yaw);
    const float Away = TNWKHorseMind::YawTo(From, Horse->GetActorLocation());
    const float Turn = FTNWKHorseSteering::HeadingError(Facing, Away);
    switch (Reaction)
    {
    case ETNWKHorseMood::Shying:
        // A quick step aside, not a new direction: the rider has the horse back in a moment.
        ReactionYaw = Facing + FMath::Clamp(Turn, -70.0f, 70.0f);
        ReactionPace = Horse->GetGaitTable().Get(ETNWKHorseGait::Trot).PaceThreshold + 0.02f;
        SetMood(ETNWKHorseMood::Shying, bRidden ? 0.5f : 0.9f);
        break;
    case ETNWKHorseMood::Bolting:
        ReactionYaw = bRidden ? Facing + FMath::Clamp(Turn, -100.0f, 100.0f) : Away;
        ReactionPace = Horse->GetGaitTable().Get(ETNWKHorseGait::Canter).PaceThreshold + 0.02f;
        Journey.Reset();
        SetMood(ETNWKHorseMood::Bolting, bRidden ? 1.6f : 4.5f);
        break;
    default:
        SetMood(ETNWKHorseMood::Alert, TNWKHorseMind::AlertSeconds);
        if (!bRidden && (Task == ETNWKHorseTask::Wait || Task == ETNWKHorseTask::Graze || Task == ETNWKHorseTask::Tied))
        {
            Horse->FaceHeading(Facing + FMath::Clamp(FTNWKHorseSteering::HeadingError(Facing, Away + 180.0f), -60.0f, 60.0f)); // Looks at it.
        }
        break;
    }
}

bool UTNWKHorseBehaviourComponent::TryThrow()
{
    ATNWKHorse* Horse = GetHorse();
    UTNWKHorseRiderComponent* Saddle = Horse ? Horse->GetRiderComponent() : nullptr;
    const UWorld* World = GetWorld();
    if (!bThrowsAllowed || !World || !Saddle || !Saddle->HasSeatedRider() || Horse->GetBond() > 0.35f)
    {
        return false;
    }
    const FCollisionQueryParams Params = MakeParams();
    const FVector Feet = Horse->GetActorLocation() - FVector(0.0, 0.0, Horse->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    for (const ETNWKMountSide Side : { ETNWKMountSide::Left, ETNWKMountSide::Right })
    {
        const FVector Over = Feet + Horse->GetActorRightVector() * (Side == ETNWKMountSide::Left ? -170.0 : 170.0);
        FTNWKThrowLanding Landing;
        FHitResult Ground;
        const bool bGround = World->LineTraceSingleByChannel(Ground, Over + FVector(0.0, 0.0, 150.0), Over - FVector(0.0, 0.0, 400.0), ECC_Pawn, Params);
        Landing.DropMetres = bGround ? static_cast<float>((Feet.Z - Ground.ImpactPoint.Z) / 100.0) : 100.0f;
        const FVector Spot(Over.X, Over.Y, (bGround ? Ground.ImpactPoint.Z : Over.Z) + 92.0);
        Landing.bBlocked = World->OverlapBlockingTestByChannel(Spot, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(34.0f, 88.0f), Params);
        if (const UTNWKHorseSenseSubsystem* Senses = UTNWKHorseSenseSubsystem::Get(this))
        {
            for (const TWeakObjectPtr<UTNWKHorseStimulusSource>& Each : Senses->GetSources())
            {
                const UTNWKHorseStimulusSource* Source = Each.Get();
                Landing.bInFire |= Source && Source->Kind == ETNWKHorseStimulus::Fire
                    && TNWKHorseMind::Metres2D(Source->GetComponentLocation(), Spot) < FTNWKHorseTemper::FireStandoffMetres(Source->Strength, true);
            }
        }
        if (LandingAdvisor)
        {
            LandingAdvisor(Spot, Landing);
        }
        if (FTNWKThrowSafety::IsSafe(Landing))
        {
            return Saddle->ThrowRider(Spot, Side);
        }
    }
    return false; // Nowhere safe to come down: it only rears.
}

// ---------------------------------------------------------------------------------------------------------------
// Thinking

FCollisionQueryParams UTNWKHorseBehaviourComponent::MakeParams() const
{
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TNWKHorseMind), false, GetOwner());
    const ATNWKHorse* Horse = GetHorse();
    if (const AActor* InSaddle = Horse && Horse->GetRiderComponent() ? Horse->GetRiderComponent()->GetRider() : nullptr)
    {
        Params.AddIgnoredActor(InSaddle);
    }
    if (const AActor* Who = Companion.Get())
    {
        Params.AddIgnoredActor(Who);
        if (const ATNWKHorse* Other = Cast<ATNWKHorse>(Who))
        {
            if (const AActor* OnOther = Other->GetRiderComponent() ? Other->GetRiderComponent()->GetRider() : nullptr)
            {
                Params.AddIgnoredActor(OnOther);
            }
        }
    }
    return Params;
}

FTNWKRideMotion UTNWKHorseBehaviourComponent::ReadCompanion(float DeltaSeconds)
{
    FTNWKRideMotion Motion;
    const AActor* Who = Companion.Get();
    if (!Who)
    {
        return Motion;
    }
    Motion.Location = Who->GetActorLocation();
    Motion.Yaw = static_cast<float>(Who->GetActorRotation().Yaw);
    // Wagons and stand-ins are moved by hand and report no velocity, so measure those.
    const float Measured = bCompanionSeen && DeltaSeconds > 0.0f ? TNWKHorseMind::Metres2D(Motion.Location, CompanionWas) / DeltaSeconds : 0.0f;
    CompanionSpeed = Measured > 30.0f ? 0.0f : FMath::FInterpTo(CompanionSpeed, Measured, DeltaSeconds, 6.0f); // A jump that far was a placement.
    CompanionWas = Motion.Location;
    bCompanionSeen = true;
    const float Reported = static_cast<float>(Who->GetVelocity().Size2D() / 100.0);
    Motion.SpeedMetresPerSecond = Reported > 0.05f ? Reported : CompanionSpeed;
    return Motion;
}

void UTNWKHorseBehaviourComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    SCOPE_CYCLE_COUNTER(STAT_TNWKHorseBehaviour);
    ATNWKHorse* Horse = GetHorse();
    if (!Horse || bHeldByScene || DeltaTime <= 0.0f)
    {
        return;
    }
    TaskSeconds += DeltaTime;

    const UTNWKHorseRiderComponent* Saddle = Horse->GetRiderComponent();
    const bool bSomeoneUp = Saddle && Saddle->GetMountState() != ETNWKMountState::Riderless;
    if (bSomeoneUp)
    {
        LastRider = Saddle->GetRider();
        const APawn* Up = Cast<APawn>(Saddle->GetRider());
        if (Task != ETNWKHorseTask::Wait && (Task != ETNWKHorseTask::RideWith || (Up && Up->IsPlayerControlled())))
        {
            Stay(); // In the saddle, the rider decides. A mount in progress needs it standing too.
        }
    }

    // Moods run out; fright fades.
    Fright.Settle(DeltaTime, FTNWKHorseTemper::SettlingPerSecond(Horse->GetBond(), bBeingCalmed));
    if (Mood != ETNWKHorseMood::Settled)
    {
        MoodLeft -= DeltaTime;
        if (MoodLeft <= 0.0f)
        {
            const bool bRan = IsReacting();
            // Down from a rear with nobody holding it, a frightened horse runs.
            const bool bRunsNow = Mood == ETNWKHorseMood::Rearing && !bSomeoneUp && Task != ETNWKHorseTask::Tied && Task != ETNWKHorseTask::Led;
            if (bRan || Fright.IsOnEdge())
            {
                SetMood(ETNWKHorseMood::Alert, TNWKHorseMind::AlertSeconds);
            }
            else
            {
                SetMood(ETNWKHorseMood::Settled, 0.0f);
            }
            if (bRunsNow)
            {
                React(ETNWKHorseMood::Bolting, FrightFrom);
            }
            else if (bRan && Task != ETNWKHorseTask::RideWith && !bSomeoneUp)
            {
                Horse->ClearIntents();
                Journey.Reset();
            }
        }
    }

    if (bSomeoneUp && !IsReacting() && Horse->GetVelocity().SizeSquared2D() > FMath::Square(100.0))
    {
        RiddenSeconds += DeltaTime;
        if (RiddenSeconds >= 60.0f)
        {
            RiddenSeconds -= 60.0f;
            Horse->AddBond(FTNWKHorseTemper::BondGain(ETNWKHorseCare::Ride, Horse->GetBond(), 60.0f));
        }
    }

    if (!IsReacting())
    {
        switch (Task)
        {
        case ETNWKHorseTask::Come:     ThinkComing(*Horse, DeltaTime); break;
        case ETNWKHorseTask::Follow:   ThinkFollowing(*Horse, DeltaTime, 2.8f, 4.5f, Horse->GetGaitTable().Get(ETNWKHorseGait::Canter).SpeedMetresPerSecond); break;
        case ETNWKHorseTask::Led:      ThinkFollowing(*Horse, DeltaTime, 1.9f, 2.4f, Horse->GetGaitTable().Get(ETNWKHorseGait::Trot).SpeedMetresPerSecond); break;
        case ETNWKHorseTask::Graze:    ThinkGrazing(*Horse, DeltaTime); break;
        case ETNWKHorseTask::RideWith: ThinkRidingWith(*Horse, DeltaTime); break;
        default: break;
        }
    }

    FTNWKHorseReflex Reflex;
    if (Mood == ETNWKHorseMood::Shying || Mood == ETNWKHorseMood::Bolting)
    {
        Reflex.bTakesOver = true;
        Reflex.HeadingYaw = ReactionYaw;
        Reflex.Pace01 = ReactionPace;
        if (Mood == ETNWKHorseMood::Bolting)
        {
            // Blind with fright, but it does not run into walls.
            bool bShut = false;
            const FVector Goal = Horse->GetActorLocation() + FRotator(0.0f, ReactionYaw, 0.0f).Vector() * 2000.0;
            Reflex.HeadingYaw = Journey.SteerTowards(*Horse, Goal, DeltaTime, MakeParams(), false, bShut);
        }
    }
    MindSources(*Horse, Reflex);
    MindTheWay(*Horse, Reflex);
    Horse->SetReflex(Reflex);
}

void UTNWKHorseBehaviourComponent::ThinkComing(ATNWKHorse& Horse, float DeltaSeconds)
{
    const AActor* Who = Companion.Get();
    if (!Who || TaskSeconds > TNWKHorseMind::GiveUpComingSeconds)
    {
        Stay();
        return;
    }
    const FVector Goal = Who->GetActorLocation();
    const float Away = TNWKHorseMind::Metres2D(Horse.GetActorLocation(), Goal);
    if (ResponseDelay > 0.0f)
    {
        // It looks round first.
        ResponseDelay -= DeltaSeconds;
        Horse.FaceHeading(TNWKHorseMind::YawTo(Horse.GetActorLocation(), Goal));
        return;
    }
    if (Away <= TNWKHorseMind::ArriveMetres)
    {
        const float ToThem = TNWKHorseMind::YawTo(Horse.GetActorLocation(), Goal);
        Stay();
        Horse.FaceHeading(ToThem + 90.0f); // Near side to them, ready to mount.
        return;
    }
    const FTNWKHorseGaitTable& Table = Horse.GetGaitTable();
    // It comes at the pace it feels like, and collects itself on the way in.
    const float Eager = Horse.GetBond() > 0.6f && Away > 60.0f ? Table.Get(ETNWKHorseGait::Gallop).SpeedMetresPerSecond * 0.75f
        : Away > 25.0f ? Table.Get(ETNWKHorseGait::Canter).SpeedMetresPerSecond
        : Away > 9.0f ? Table.Get(ETNWKHorseGait::Trot).SpeedMetresPerSecond
        : Table.Get(ETNWKHorseGait::Walk).SpeedMetresPerSecond;
    const float Speed = FMath::Min(Eager, 0.6f + FTNWKHorseNavigator::SpeedToStopWithin(Away - TNWKHorseMind::ArriveMetres));
    bool bShut = false;
    const float Heading = Journey.SteerTowards(Horse, Goal, DeltaSeconds, MakeParams(), true, bShut);
    Horse.SetHeadingIntent(Heading, FTNWKRideFormation::PaceForSpeed(Table, Speed));
    Horse.SetSpeedLimit(Speed);
}

void UTNWKHorseBehaviourComponent::ThinkFollowing(ATNWKHorse& Horse, float DeltaSeconds, float NearMetres, float FarMetres, float FastestMetresPerSecond)
{
    const AActor* Who = Companion.Get();
    if (!Who)
    {
        Stay();
        return;
    }
    const FTNWKRideMotion Them = ReadCompanion(DeltaSeconds);
    const float Away = TNWKHorseMind::Metres2D(Horse.GetActorLocation(), Them.Location);
    bOnTheMove = bOnTheMove ? Away > NearMetres : Away > FarMetres;
    if (!bOnTheMove)
    {
        if (Horse.HasPaceIntent())
        {
            Horse.ClearIntents();
        }
        return;
    }
    const float Speed = FMath::Clamp(Them.SpeedMetresPerSecond + (Away - NearMetres) * 0.7f, 0.7f, FastestMetresPerSecond);
    bool bShut = false;
    const float Heading = Journey.SteerTowards(Horse, Them.Location, DeltaSeconds, MakeParams(), Away > 12.0f, bShut);
    Horse.SetHeadingIntent(Heading, FTNWKRideFormation::PaceForSpeed(Horse.GetGaitTable(), Speed));
    Horse.SetSpeedLimit(Speed);
}

void UTNWKHorseBehaviourComponent::ThinkGrazing(ATNWKHorse& Horse, float DeltaSeconds)
{
    if (Mood != ETNWKHorseMood::Settled)
    {
        return;
    }
    NextGrazeStep -= DeltaSeconds;
    if (FVector::DistSquared2D(Horse.GetActorLocation(), GrazeHome) > FMath::Square(static_cast<double>(GrazeRadiusCm) + 1500.0))
    {
        // A scene moved it, or it ran: it grazes where it finds itself.
        GrazeHome = Horse.GetActorLocation();
        GrazeSpot = GrazeHome;
    }
    if (!bOnTheMove)
    {
        bHeadDown = true;
        if (NextGrazeStep <= 0.0f)
        {
            // A step or two to better grass, never far from home.
            const float Angle = TNWKHorseMind::Vary(Spirit, 0.0f, 360.0f);
            const float Out = TNWKHorseMind::Vary(Spirit, 0.3f, 1.0f) * GrazeRadiusCm;
            GrazeSpot = GrazeHome + FRotator(0.0f, Angle, 0.0f).Vector() * Out;
            NextGrazeStep = 12.0f;
            bOnTheMove = true;
            Journey.Reset();
        }
        return;
    }
    bool bShut = false;
    const float Heading = Journey.SteerTowards(Horse, GrazeSpot, DeltaSeconds, MakeParams(), false, bShut);
    if (bShut || NextGrazeStep <= 0.0f || TNWKHorseMind::Metres2D(Horse.GetActorLocation(), GrazeSpot) < 0.7f)
    {
        Horse.ClearIntents();
        bOnTheMove = false;
        NextGrazeStep = TNWKHorseMind::Vary(Spirit, 8.0f, 24.0f);
        return;
    }
    bHeadDown = false;
    Horse.SetHeadingIntent(Heading, FTNWKRideFormation::PaceForSpeed(Horse.GetGaitTable(), 0.9f));
    Horse.SetSpeedLimit(0.9f);
}

void UTNWKHorseBehaviourComponent::ThinkRidingWith(ATNWKHorse& Horse, float DeltaSeconds)
{
    const AActor* Leader = Companion.Get();
    const UWorld* World = GetWorld();
    if (!Leader || !World)
    {
        Stay();
        return;
    }
    const FTNWKRideMotion Them = ReadCompanion(DeltaSeconds);
    FTNWKRideMotion Me;
    Me.Location = Horse.GetActorLocation();
    Me.Yaw = static_cast<float>(Horse.GetActorRotation().Yaw);
    Me.SpeedMetresPerSecond = static_cast<float>(Horse.GetVelocity().Size2D() / 100.0);
    const FCollisionQueryParams Params = MakeParams();

    // Is there room beside the leader? Look from them out to the place and a little on.
    const FVector Wide = FTNWKRideFormation::SlotOffset(RideShape, RidePlace, RideSide);
    if (RideShape != ETNWKRideShape::SingleFile)
    {
        const FVector Eye(Them.Location.X, Them.Location.Y, Me.Location.Z + 15.0);
        const FVector Out = FRotator(0.0f, Them.Yaw, 0.0f).RotateVector(FVector(FMath::Max(200.0, Them.SpeedMetresPerSecond * 80.0), Wide.Y, 0.0));
        FHitResult Hit;
        const bool bShutIn = World->SweepSingleByChannel(Hit, Eye, Eye + Out, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(40.0f), Params)
            && Hit.ImpactNormal.Z < 0.7;
        NarrowFor = bShutIn != bNarrow ? NarrowFor + DeltaSeconds : 0.0f;
        if (NarrowFor > (bNarrow ? 1.5f : 0.3f))
        {
            bNarrow = !bNarrow;
            NarrowFor = 0.0f;
        }
    }
    const FVector Offset = bNarrow ? FTNWKRideFormation::SlotOffset(ETNWKRideShape::SingleFile, RidePlace, 0) : Wide;
    const FTNWKRideOrder Order = FTNWKRideFormation::Solve(Them, Me, Offset, Horse.GetGaitTable());
    if (Order.bStand)
    {
        const bool bTurn = FMath::Abs(FTNWKHorseSteering::HeadingError(Me.Yaw, Order.HeadingYaw)) > 20.0f && Me.SpeedMetresPerSecond < 0.3f;
        if (bTurn)
        {
            Horse.FaceHeading(Order.HeadingYaw);
        }
        else if (Horse.HasPaceIntent())
        {
            Horse.ClearIntents();
        }
    }
    else
    {
        // Round whatever stands in the line, a post or a rock; the place itself is always moving, so no route.
        bool bShut = false;
        const FVector On = Me.Location + FRotator(0.0f, Order.HeadingYaw, 0.0f).Vector() * 1500.0;
        Horse.SetHeadingIntent(Journey.SteerTowards(Horse, On, DeltaSeconds, Params, false, bShut), Order.Pace01);
        Horse.SetSpeedLimit(Order.SpeedMetresPerSecond);
    }

    const float Apart = TNWKHorseMind::Metres2D(Me.Location, Them.Location);
    if (TalkRange.Update(Apart, DeltaSeconds))
    {
        const ATNWKHorse* LeaderHorse = Cast<ATNWKHorse>(Leader);
        const ETNWKHorseGait LeaderGait = LeaderHorse ? LeaderHorse->GetGait()
            : Them.SpeedMetresPerSecond < 0.3f ? ETNWKHorseGait::Stand : Them.SpeedMetresPerSecond < 2.5f ? ETNWKHorseGait::Walk : ETNWKHorseGait::Trot;
        OnTalkRangeChanged.Broadcast(TalkRange.bInRange, Apart, Horse.GetGait(), LeaderGait);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Reflexes

void UTNWKHorseBehaviourComponent::MindSources(ATNWKHorse& Horse, FTNWKHorseReflex& Reflex)
{
    const UTNWKHorseSenseSubsystem* Senses = UTNWKHorseSenseSubsystem::Get(this);
    if (!Senses || Senses->GetSources().IsEmpty())
    {
        return;
    }
    SincePredator += TNWKHorseMind::ThinkSeconds;
    const FVector Here = Horse.GetActorLocation();
    const float Facing = static_cast<float>(Horse.GetActorRotation().Yaw);
    const bool bRidden = Horse.GetRiderComponent() && Horse.GetRiderComponent()->HasSeatedRider();
    const bool bLed = Task == ETNWKHorseTask::Led;
    bool bRefusing = false;

    for (const TWeakObjectPtr<UTNWKHorseStimulusSource>& Each : Senses->GetSources())
    {
        const UTNWKHorseStimulusSource* Source = Each.Get();
        if (!Source || Source->Strength <= 0.0f)
        {
            continue;
        }
        const FVector There = Source->GetComponentLocation();
        const float Away = TNWKHorseMind::Metres2D(Here, There);
        if (Away > Source->RangeMetres)
        {
            continue;
        }
        const float Bearing = TNWKHorseMind::YawTo(Here, There);
        const float Off = FMath::Abs(FTNWKHorseSteering::HeadingError(Facing, Bearing));
        float Standoff = 0.0f;
        switch (Source->Kind)
        {
        case ETNWKHorseStimulus::Fire:
            Standoff = FTNWKHorseTemper::FireStandoffMetres(Source->Strength, bLed);
            break;
        case ETNWKHorseStimulus::Predator:
            Standoff = 18.0f * Source->Strength;
            if (SincePredator > 3.0f)
            {
                SincePredator = 0.0f;
                Startle(Source->Kind, There, Source->Strength, Source->RangeMetres);
            }
            break;
        case ETNWKHorseStimulus::Crowd:
            Standoff = 1.8f; // A horse does not walk over people.
            break;
        default:
            continue;
        }

        // Fire sets no speed on turning or leaving, only on going nearer.
        if (Off < 88.0f)
        {
            const float Share = FMath::Max(0.2f, FMath::Cos(FMath::DegreesToRadians(Off)));
            const float Cap = FTNWKHorseNavigator::SpeedToStopWithin(Away - Standoff - 0.8f) / Share;
            Reflex.MaxSpeedMetresPerSecond = FMath::Min(Reflex.MaxSpeedMetresPerSecond, Cap);
            bRefusing |= Cap < 0.35f && Horse.HasPaceIntent() && Source->Kind != ETNWKHorseStimulus::Crowd;
        }

        // Left standing too near, a loose horse takes itself off a little way.
        const bool bFree = !bRidden && !bLed && Task != ETNWKHorseTask::Tied;
        if (bFree && Source->Kind != ETNWKHorseStimulus::Crowd && Away < Standoff * 0.7f && !Reflex.bTakesOver)
        {
            Reflex.bTakesOver = true;
            Reflex.HeadingYaw = Bearing + 180.0f;
            Reflex.Pace01 = Horse.GetGaitTable().Get(ETNWKHorseGait::Trot).PaceThreshold + 0.01f;
        }
    }

    if (bRefusing && !IsReacting())
    {
        SetMood(ETNWKHorseMood::Balking, 0.6f);
    }
}

void UTNWKHorseBehaviourComponent::MindTheWay(ATNWKHorse& Horse, FTNWKHorseReflex& Reflex)
{
    const float Speed = static_cast<float>(Horse.GetVelocity().Size2D() / 100.0);
    const UCharacterMovementComponent* Move = Horse.GetCharacterMovement();
    const bool bGoing = Horse.HasPaceIntent() || Reflex.bTakesOver || Speed > 0.5f;
    if (!bGoing || !Move || !Move->IsMovingOnGround() || Horse.GetGait() == ETNWKHorseGait::Back)
    {
        return;
    }
    const float Facing = static_cast<float>(Horse.GetActorRotation().Yaw);
    const float See = FMath::Clamp(FMath::Square(Speed) / 7.0f + 1.6f, 2.0f, 26.0f);
    const FCollisionQueryParams Params = MakeParams();

    const float Ground = FTNWKHorseNavigator::GroundAheadMetres(Horse, Facing, See, Params);
    if (Ground < See)
    {
        Reflex.MaxSpeedMetresPerSecond = FMath::Min(Reflex.MaxSpeedMetresPerSecond, FTNWKHorseNavigator::SpeedToStopWithin(Ground - 0.8f));
    }

    const FTNWKHorseAhead Ahead = FTNWKHorseNavigator::LookAhead(Horse, Facing, See, Params);
    if (!Ahead.bBlocked || Ahead.bGlancing)
    {
        return;
    }
    FTNWKHorseFence Fence;
    if (bJumpingAllowed && Speed >= 3.0f && Horse.HasPaceIntent() && FTNWKHorseNavigator::MeasureFence(Horse, Facing, Ahead, Params, Fence))
    {
        const float Up = FTNWKHorseNavigator::JumpSpeedFor(Fence, Speed);
        const float TakeOff = FTNWKHorseNavigator::TakeOffDistanceMetres(Speed, Up);
        if (Up > 0.0f && Fence.DistanceMetres > TakeOff * 0.65f)
        {
            // Steady to it, and off from the right place: the next thought would be too late.
            if (Fence.DistanceMetres <= TakeOff + Speed * TNWKHorseMind::ThinkSeconds * 0.6f)
            {
                Horse.Leap(Up);
            }
            return;
        }
    }
    Reflex.MaxSpeedMetresPerSecond = FMath::Min(Reflex.MaxSpeedMetresPerSecond, FTNWKHorseNavigator::SpeedToStopWithin(Ahead.ClearMetres));
}
