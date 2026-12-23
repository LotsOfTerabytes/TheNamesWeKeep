// The Names We Keep: unofficial fan concept. Restraint-first combat (US-GPL-02): what the other side does, with no world
// behind it. FTNWKCombatMachine is what Amos does to them; this is what they do to him, until US-AI-02 has its own.
//
// Every blow is seen coming, one man swings at a time, and a raised guard or a shove answers it. A man with a long gun
// reaches, lifts, levels and shoots wide before he shoots true, and holds still the whole time he is at gunpoint.
// How hurt Amos is stays inside: there is no meter to read. Enough blows close together put him down, and the mission
// starts again nearby (amos_incapacitated).

#pragma once

#include "Combat/TNWKCombatMachine.h"
#include "CoreMinimal.h"

enum class ETNWKFoeKind : uint8
{
    Fists,
    LongGun
};

enum class ETNWKFoeAct : uint8
{
    /** Out of it, or getting his balance. */
    Idle,
    /** Fists: coming on, or standing off while the other one has his turn. */
    Closing,
    /** Fists: the arm goes back. What the player reads. */
    WindUp,
    /** Fists: it lands, or doesn't. */
    Strike,
    /** Long gun: a moment before he makes up his mind. */
    Thinking,
    Reaching,
    Lifting,
    Levelled
};

enum class ETNWKFoeEventKind : uint8
{
    BlowBegan,
    BlowLanded,
    BlowBlocked,
    BlowMissed,
    /** Shoved, seized or talked down before it came. */
    BlowBroken,
    ReachBegan,
    ShotWide,
    ShotStruck,
    /** Amos is off his feet. Said once. */
    PlayerDown
};

struct TNWKGAME_API FTNWKFoeEvent
{
    ETNWKFoeEventKind Kind = ETNWKFoeEventKind::BlowBegan;
    int32 TargetId = INDEX_NONE;
};

struct TNWKGAME_API FTNWKFoe
{
    int32 TargetId = INDEX_NONE;
    ETNWKFoeKind Kind = ETNWKFoeKind::Fists;
    ETNWKFoeAct Act = ETNWKFoeAct::Idle;
    /** In this act. */
    float Seconds = 0.0f;
    /** Before he tries again. */
    float Rest = 0.0f;
    int32 Shots = 0;
};

struct TNWKGAME_API FTNWKFoeInput
{
    float DeltaSeconds = 0.0f;
    FVector Player = FVector::ZeroVector;
    /** The way Amos's body faces: a guard only covers his front. */
    FVector Facing = FVector::ForwardVector;
    bool bGuardUp = false;
    /** Something solid stands between Amos and a long gun: nobody shoots through a coach. */
    bool bSheltered = false;
};

class TNWKGAME_API FTNWKCombatFoes
{
public:
    static constexpr float WindUpSeconds = 0.75f;
    static constexpr float StrikeSeconds = 0.25f;
    /** Between one man's blow and anyone's next. */
    static constexpr float BreathSeconds = 1.5f;
    static constexpr float BlowRange = 130.0f;
    /** A step back in time is an answer too. */
    static constexpr float BlowReach = 165.0f;
    static constexpr int32 BlowsToFall = 5;
    /** Without another, one blow is forgotten in this. */
    static constexpr float BlowFadesIn = 5.0f;
    static constexpr float BlockedCosts = 0.18f;

    static constexpr float ThinkSeconds = 1.2f;
    static constexpr float ReachSeconds = 1.8f;
    static constexpr float LiftSeconds = 1.2f;
    static constexpr float LevelSeconds = 1.4f;
    /** From the shot that goes wide to the one that doesn't. */
    static constexpr float SecondShotSeconds = 2.4f;

    void Reset();
    void Add(int32 TargetId, ETNWKFoeKind Kind, float FirstRest = 0.8f);
    void Step(FTNWKCombatMachine& Machine, const FTNWKFoeInput& Input);
    /** What happened. The caller reads and empties it. */
    TArray<FTNWKFoeEvent> Events;

    const FTNWKFoe* Find(int32 TargetId) const;
    bool IsPlayerDown() const { return bDown; }
    /** 0 unhurt to 1 nearly down. For how the picture feels, never for a number on it. */
    float GetHurt() const { return FMath::Clamp(Hurt / static_cast<float>(BlowsToFall), 0.0f, 1.0f); }
    /** The man whose turn it is, or INDEX_NONE. */
    int32 GetTurn() const { return Turn; }

private:
    void StepFists(FTNWKCombatMachine& Machine, const FTNWKCombatTarget& Target, FTNWKFoe& Foe, const FTNWKFoeInput& Input);
    void StepLongGun(const FTNWKCombatMachine& Machine, const FTNWKCombatTarget& Target, FTNWKFoe& Foe, const FTNWKFoeInput& Input);
    void Begin(FTNWKFoe& Foe, ETNWKFoeAct Act);
    void Say(ETNWKFoeEventKind Kind, int32 TargetId);
    void PutDown(int32 TargetId);
    void PassTurn();

    TArray<FTNWKFoe> Foes;
    int32 Turn = INDEX_NONE;
    float Hurt = 0.0f;
    bool bDown = false;
};
