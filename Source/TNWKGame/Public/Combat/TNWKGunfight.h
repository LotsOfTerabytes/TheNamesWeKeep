// The Names We Keep: unofficial fan concept. Restraint-first combat (US-GPL-02): several armed people at once, with no world
// behind it. FTNWKCombatMachine keeps how each of them stands and what he can bear; this decides when he moves, rises,
// levels and shoots, and what that does to Amos. The caller moves bodies and answers whether a line of fire is open.
//
// Fair by rule: every shot is seen coming, nobody's first shot lands, no more than two level at once, one hit is always
// followed by a breath, and anything solid between them stops everything. How hurt Amos is stays inside: no meter, no count.
// Nobody has to die. Warned, held at gunpoint, wounded, disarmed or left behind, each of them is out of it, and stays out.

#pragma once

#include "Combat/TNWKCombatMachine.h"
#include "CoreMinimal.h"
#include "Math/RandomStream.h"

enum class ETNWKGunAct : uint8
{
    /** Not here yet. */
    Waiting,
    /** On his way to a place. */
    Moving,
    /** Behind it; or, with nowhere to hide, his gun lowered. */
    Hiding,
    /** Coming up, or out to the side. */
    Rising,
    /** The gun is on Amos. What the player reads. */
    Levelled,
    /** Just fired. */
    After,
    Loading,
    /** Shoved, seized or on the ground, and not done yet. */
    Upset,
    /** He has had enough and is going. */
    Running,
    /** Given up, wounded, tied or dead. */
    Out,
    Gone
};

enum class ETNWKGunEventKind : uint8
{
    CameIn,
    Levelled,
    /** bHit says whether it finds Amos. The caller draws where it went. */
    Shot,
    PlayerHit,
    PlayerDown,
    /** He has his breath back after being hit. */
    Breath,
    Ran,
    GaveUp,
    /** Wounded, or worse. */
    Fell,
    /** Who is the friend's place in the list; TargetId, whom he shot at. */
    FriendShot
};

struct TNWKGAME_API FTNWKGunEvent
{
    ETNWKGunEventKind Kind = ETNWKGunEventKind::CameIn;
    int32 TargetId = INDEX_NONE;
    int32 Friend = INDEX_NONE;
    bool bHit = false;
};

struct TNWKGAME_API FTNWKGunHand
{
    int32 TargetId = INDEX_NONE;
    float Nerve = 0.5f;
    float After = 0.0f;
    bool bShotgun = false;
    /** Places to keep behind. */
    int32 Places = 0;

    // Read by the caller.
    ETNWKGunAct Act = ETNWKGunAct::Waiting;
    /** Which place he keeps, or is on his way to. */
    int32 Place = 0;
    float Seconds = 0.0f;

    // Told by the caller each step.
    /** Nothing solid between his gun and Amos as they are now. */
    bool bOpen = false;
    /** He has got to where he was going, or out to where he can see. */
    bool bThere = false;
    double Away = 1000.0;

    float Rest = 0.0f;
    float Blocked = 0.0f;
    int32 Fired = 0;
    int32 InGun = 6;
    bool bAsked = false;

    bool IsOut() const { return Act == ETNWKGunAct::Out || Act == ETNWKGunAct::Gone; }
    bool IsUp() const { return Act == ETNWKGunAct::Rising || Act == ETNWKGunAct::Levelled || Act == ETNWKGunAct::After; }
    static int32 Holds(bool bShotgun) { return bShotgun ? 2 : 6; }
};

struct TNWKGAME_API FTNWKGunInput
{
    float DeltaSeconds = 0.0f;
    double PlayerSpeed = 0.0;
    /** Down behind something. */
    bool bPlayerLow = false;
    /** Automated play is not here to be shot. */
    bool bSpared = false;
    /** People on Amos's side who are shooting. */
    int32 Friends = 0;
};

class TNWKGAME_API FTNWKGunfight
{
public:
    static constexpr float RiseSeconds = 0.4f;
    static constexpr float LevelSeconds = 1.15f;
    /** The first time each of them does it, it takes longer. */
    static constexpr float FirstLevelSeconds = 1.7f;
    static constexpr float AfterSeconds = 0.35f;
    static constexpr float LoadSeconds = 2.8f;
    /** After a hit nothing lands for this long. */
    static constexpr float MercySeconds = 1.8f;
    static constexpr int32 AtOnce = 2;
    static constexpr float HitsToFall = 4.0f;
    /** Left alone this long, he starts to get his breath. */
    static constexpr float BreathAfter = 2.8f;

    void Reset(int32 Seed = 1903);
    void Add(int32 TargetId, float Nerve, float After, bool bShotgun, int32 Places);
    void Step(FTNWKCombatMachine& Machine, const FTNWKGunInput& Input);
    /** Everyone still in it goes, one way or the other. */
    void BreakOff();
    TArray<FTNWKGunEvent> Events;

    /** How much talking to he takes: 0.14 gives way at a word, 5 doesn't give way to words. */
    static float ResolveOf(float Nerve) { return Nerve >= 0.95f ? 5.0f : FMath::Lerp(0.14f, 1.7f, FMath::Clamp(Nerve, 0.0f, 1.0f)); }
    /** The chance that a shot lands, given that it can. */
    static float ChanceOf(const FTNWKGunHand& Hand, const FTNWKGunInput& Input);

    TArray<FTNWKGunHand>& GetHands() { return Hands; }
    const TArray<FTNWKGunHand>& GetHands() const { return Hands; }
    const FTNWKGunHand* Find(int32 TargetId) const { return Hands.FindByPredicate([TargetId](const FTNWKGunHand& Each) { return Each.TargetId == TargetId; }); }
    int32 NumOut() const;
    bool IsPlayerDown() const { return bDown; }
    /** 0 unhurt to 1 nearly down. For how the picture feels, never for a number on it. */
    float GetHurt() const { return FMath::Clamp(Hurt / HitsToFall, 0.0f, 1.0f); }

private:
    void Begin(FTNWKGunHand& Hand, ETNWKGunAct Act);
    void Say(ETNWKGunEventKind Kind, int32 TargetId, bool bHit = false, int32 Friend = INDEX_NONE);
    void StepHand(FTNWKCombatMachine& Machine, FTNWKGunHand& Hand, const FTNWKGunInput& Input);
    void StepFriends(FTNWKCombatMachine& Machine, const FTNWKGunInput& Input);
    void Settle(FTNWKGunHand& Hand, float Least);

    TArray<FTNWKGunHand> Hands;
    TArray<float> FriendRest;
    FRandomStream Chance;
    float Hurt = 0.0f;
    float SinceHit = 100.0f;
    bool bWinded = false;
    bool bDown = false;
};
