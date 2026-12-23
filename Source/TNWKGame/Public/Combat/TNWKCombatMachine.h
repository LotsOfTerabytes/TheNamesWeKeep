// The Names We Keep: unofficial fan concept. Restraint-first combat (US-GPL-02): the whole of the logic, with no world behind it.
//
// Six moves with the hands and the voice, and a revolver with few rounds. Every move is one press or one hold, never
// repeated presses (D-CH-08). Hands resolve sooner than drawing and aiming, so restraint is never the slow way.
// A man who puts his hands up stays surrendered: nothing here can make him fight again (PHY-04).
// What steadies or frightens a man is kept inside and never shown: there is no meter to read.
//
// Protected people (players, principals, residents) are never hit, shoved, threatened or shown hurt (D-CH-15).
// Firing on one raises ProtectedHarm and nothing else. Near a child, nobody draws and nobody fights at all.

#pragma once

#include "CoreMinimal.h"

enum class ETNWKWeaponStance : uint8
{
    Holstered,
    Drawing,
    /** In the hand, muzzle down. */
    Lowered,
    Aimed
};

enum class ETNWKCombatMove : uint8
{
    None,
    Shove,
    Grapple,
    Disarm,
    Tackle,
    Restrain,
    /** Voice and posture; a weapon in the hand makes it count for more. */
    Intimidate,
    Count
};

enum class ETNWKMovePhase : uint8
{
    /** The wind-up: what makes a move readable from 10 m. */
    Anticipation,
    /** A grapple that has its man. */
    Holding,
    Recovery
};

enum class ETNWKPosture : uint8
{
    Standing,
    Staggered,
    /** In the player's grip. */
    Held,
    /** Off his feet: tackled, or wounded and staying there. */
    Down,
    HandsUp,
    Restrained,
    Dead
};

enum class ETNWKHitZone : uint8
{
    None,
    Limb,
    Body,
    Head
};

enum class ETNWKCombatEventKind : uint8
{
    Drawn,
    Holstered,
    MoveBegan,
    MoveLanded,
    /** Out of reach by the time it arrived. */
    MoveMissed,
    PostureChanged,
    /** A round is fired: trace it, then call ResolveShot. */
    ShotFired,
    DryFire,
    RoundLoaded,
    /** The player's own weapon, let go. */
    WeaponDropped,
    /** His weapon, taken from him. It falls beside him. */
    TargetDisarmed,
    /** One act for conduct.json: Act and VictimClass. */
    Conduct,
    /** A shot at someone the story protects. No injury plays; the mission restarts nearby. */
    ProtectedHarm
};

struct TNWKGAME_API FTNWKCombatEvent
{
    ETNWKCombatEventKind Kind = ETNWKCombatEventKind::MoveBegan;
    ETNWKCombatMove Move = ETNWKCombatMove::None;
    ETNWKPosture Posture = ETNWKPosture::Standing;
    int32 Target = INDEX_NONE;
    FName Act;
    FName VictimClass;
    /** WeaponDropped: rounds still in it. */
    int32 Rounds = 0;
    /** On the ground plane, from the player towards the target. */
    FVector Direction = FVector::ZeroVector;
};

struct TNWKGAME_API FTNWKMoveSpec
{
    float Anticipation = 0.25f;
    float Recovery = 0.3f;
    float Range = 150.0f;
    float HalfAngle = 50.0f;
    /** How much it steadies a fight: taken from the target's nerve when it lands. */
    float Calms = 0.0f;
};

/** Another person in the space. The component or a test keeps Location up to date; the machine owns the rest. */
struct TNWKGAME_API FTNWKCombatTarget
{
    int32 Id = INDEX_NONE;
    /** The person, for conduct records. May be None for an unnamed guard. */
    FName PersonId;
    /** conduct.json: hostile, security, lawman, civilian, worker, surrendered; or player, principal, resident. */
    FName Class = TEXT("hostile");
    bool bArmed = true;
    /** Archie, and any child: no fight can start near one. */
    bool bChild = false;
    /** 0.5 gives way early, 1 is ordinary, 2 takes a lot of talking down. */
    float Resolve = 1.0f;
    FVector Location = FVector::ZeroVector;
    /** Crouched behind something: less of him to see, and to hit. */
    bool bLow = false;

    ETNWKPosture Posture = ETNWKPosture::Standing;
    bool bWounded = false;
    float PostureSeconds = 0.0f;
    /** 1 is ready to fight, 0 gives up. Never shown to the player. */
    float Nerve = 1.0f;
    float SinceUnnerved = 1.0e6f;
    float SinceThreatened = 1.0e6f;
    float SinceAssaulted = 1.0e6f;

    bool IsProtected() const;
    /** Still able and willing to fight. */
    bool IsFighting() const { return Posture == ETNWKPosture::Standing || Posture == ETNWKPosture::Staggered || Posture == ETNWKPosture::Held || (Posture == ETNWKPosture::Down && !bWounded); }
    bool HasGivenUp() const { return Posture == ETNWKPosture::HandsUp || Posture == ETNWKPosture::Restrained; }
};

struct TNWKGAME_API FTNWKCombatSettings
{
    /** The player's hold length, 0.3 to 2.0 s. */
    float HoldSeconds = 0.4f;
    /** Holds start on one press and stop on the next. */
    bool bToggleHolds = false;
};

struct TNWKGAME_API FTNWKCombatInput
{
    float DeltaSeconds = 0.0f;
    FVector Player = FVector::ZeroVector;
    /** Where the player looks. */
    FVector Forward = FVector::ForwardVector;
    /** Whom the reticle is on, or INDEX_NONE. */
    int32 AimedAt = INDEX_NONE;
    bool bRunning = false;
    /** Already resolved from hold or toggle by the input layer. */
    bool bAim = false;
    bool bFirePressed = false;
    bool bHandsPressed = false;
    bool bHandsDown = false;
    bool bDisarmPressed = false;
    bool bRestrainPressed = false;
    bool bRestrainDown = false;
    bool bWarnPressed = false;
    bool bDrawPressed = false;
    bool bReloadPressed = false;
    bool bDropPressed = false;
    /** At a gallop, say: whatever loading was going on stops. */
    bool bNoLoading = false;
};

class TNWKGAME_API FTNWKCombatMachine
{
public:
    static constexpr int32 Chambers = 6;
    /** Rounds carried beside the six. Few, on purpose. */
    static constexpr int32 MaxSpare = 12;
    static constexpr float DrawSeconds = 0.55f;
    static constexpr float ShotGapSeconds = 0.7f;
    static constexpr float LoadSeconds = 0.8f;
    static constexpr float WarnRange = 1500.0f;
    static constexpr float WarnGapSeconds = 2.5f;
    /** One threat or one assault is recorded per engagement, not one per frame. */
    static constexpr float EngagementSeconds = 30.0f;
    static constexpr float PeaceRange = 3000.0f;

    static const FTNWKMoveSpec& SpecOf(ETNWKCombatMove Which);

    FTNWKCombatSettings Settings;

    // ---- who is here ----

    int32 AddTarget(const FTNWKCombatTarget& Target);
    void RemoveTarget(int32 Id);
    FTNWKCombatTarget* FindTarget(int32 Id);
    const FTNWKCombatTarget* FindTarget(int32 Id) const;
    const TArray<FTNWKCombatTarget>& GetTargets() const { return Targets; }
    /** For the AI (US-AI-02): he surrenders, gets up, or is out of it for the AI's own reasons. Never un-surrenders. */
    bool SetPosture(int32 Id, ETNWKPosture Posture);
    /** Something other than one of the six moves took the heart out of him: a blow that met a raised guard. */
    void Shake(int32 Id, float Amount);
    /** Somebody else's shot put him on the ground. Not Amos's act, so nothing is recorded; it is never fatal. */
    void WoundByOther(int32 Id);
    /** A checkpoint restart: nobody here, weapon holstered, ammunition as given. */
    void Reset(bool bHasWeapon, int32 LoadedRounds, int32 SpareRounds);

    // ---- each frame ----

    void Step(const FTNWKCombatInput& Input);
    /** What happened. The caller reads and empties it after Step and ResolveShot. */
    TArray<FTNWKCombatEvent> Events;

    /** Where a ShotFired landed. Head and second body wounds are fatal, limbs never. */
    void ResolveShot(int32 Id, ETNWKHitZone Zone);

    // ---- reading ----

    ETNWKWeaponStance GetStance() const { return Stance; }
    /** Whom the reticle was on in the last step, or INDEX_NONE. */
    int32 GetAimedAt() const { return LastAimedAt; }
    bool HasWeapon() const { return bWeapon; }
    int32 GetLoaded() const { return Loaded; }
    int32 GetSpare() const { return Spare; }
    bool IsLoading() const { return bLoading; }
    int32 AddRounds(int32 Count);
    void GiveWeapon(int32 LoadedRounds);
    ETNWKCombatMove GetMove() const { return Move; }
    ETNWKMovePhase GetPhase() const { return Phase; }
    int32 GetMoveTarget() const { return MoveTarget; }
    /** 0 to 1 through the current wind-up, for the prompt's ring. */
    float GetProgress() const;
    /** Whom this move would take now, or INDEX_NONE. */
    int32 FindFor(ETNWKCombatMove Wanted, const FVector& Player, const FVector& Forward) const;
    bool IsPeaceKept(const FVector& Player) const;
    int32 NumFighting() const;

    /** The class an act is recorded against: a man who has given up is "surrendered", whatever he was. */
    static FName VictimClassOf(const FTNWKCombatTarget& Target);
    /** Whether hands laid on this class are an assault. In a fight they are not; on anyone else they are. */
    static bool IsHandsAssault(FName VictimClass);
    /** Ray against a standing figure, feet at Feet. OutDistance is along the ray. */
    static ETNWKHitZone RayHit(const FVector& Origin, const FVector& Direction, const FVector& Feet, bool bStanding, double& OutDistance, bool bLow = false);

private:
    void StepTargets(float DeltaSeconds);
    void StepWeapon(const FTNWKCombatInput& Input);
    void StepMove(const FTNWKCombatInput& Input);
    void StepButtons(const FTNWKCombatInput& Input);
    bool TryBegin(ETNWKCombatMove Wanted, const FTNWKCombatInput& Input);
    void Land(const FTNWKCombatInput& Input);
    void FinishMove(float RecoverySeconds);
    void Warn(const FTNWKCombatInput& Input);
    void ChangePosture(FTNWKCombatTarget& Target, ETNWKPosture Posture, const FVector& Direction);
    void Unnerve(FTNWKCombatTarget& Target, float Amount);
    void ReportAct(FTNWKCombatTarget& Target, FName Act);
    void Emit(ETNWKCombatEventKind Kind, int32 Id = INDEX_NONE, const FVector& Direction = FVector::ZeroVector);
    static bool Accepts(ETNWKCombatMove Wanted, const FTNWKCombatTarget& Target);

    TArray<FTNWKCombatTarget> Targets;
    int32 NextId = 1;
    int32 LastAimedAt = INDEX_NONE;

    ETNWKWeaponStance Stance = ETNWKWeaponStance::Holstered;
    bool bWeapon = true;
    int32 Loaded = 5; // The chamber under the hammer is carried empty.
    int32 Spare = 6;
    float StanceSeconds = 0.0f;
    float SinceShot = 1.0e6f;
    bool bLoading = false;
    float LoadingSeconds = 0.0f;

    ETNWKCombatMove Move = ETNWKCombatMove::None;
    ETNWKMovePhase Phase = ETNWKMovePhase::Anticipation;
    int32 MoveTarget = INDEX_NONE;
    float MoveSeconds = 0.0f;
    float MoveLength = 0.0f;

    /** The hands button: a shove on release, a grapple once held. */
    bool bHandsWaiting = false;
    float HandsSeconds = 0.0f;
    float SinceWarned = 1.0e6f;
};

/** No slow motion, ever (DESIGN.md §7, D-CH-13). */
struct TNWKGAME_API FTNWKTimeGuard
{
    static bool IsRealTime(float GlobalDilation, float ActorDilation) { return FMath::IsNearlyEqual(GlobalDilation, 1.0f, 0.001f) && FMath::IsNearlyEqual(ActorDilation, 1.0f, 0.001f); }
};
