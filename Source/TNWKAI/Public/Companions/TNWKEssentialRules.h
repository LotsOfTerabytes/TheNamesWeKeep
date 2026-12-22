// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-03: people the story needs survive by authored means (D-CH-14). Plain code with no actor.
//
// Harm is never shrugged off: a hit that would kill an essential person puts them down instead, and they get away
// out of the fight and out of sight, or the sequence restarts. The player's own attack on a protected person always
// restarts, and records nothing (world-state/data/conduct.json, "restart"). A bump with a table is not an attack.

#pragma once

#include "CoreMinimal.h"
#include "Companions/TNWKCombatSpaces.h"

enum class ETNWKHarmOutcome : uint8
{
    /** Nobody the story depends on: the ordinary rules apply. */
    Ordinary,
    /** A shove in a doorway, a table corner. */
    Nothing,
    /** Hurt, not down: play it and carry on. */
    Hurt,
    /** Put down, then away along Route; out of this encounter for good. */
    Escape,
    RestartCheckpoint,
    RestartLastSafe
};

struct TNWKAI_API FTNWKHarm
{
    FName PersonId;
    FName EncounterId;
    FVector Location = FVector::ZeroVector;
    bool bLethal = false;
    bool bByPlayer = false;
    /** Furniture, a doorway, being nudged aside. */
    bool bBump = false;
    /** The mission is an escort this person must survive in sight (a required witness). */
    bool bEscort = false;
    bool bMissionRunning = false;
};

/** A way out placed by gameplay, or worked out. */
struct TNWKAI_API FTNWKEscapeRoute
{
    TArray<FVector, TInlineAllocator<4>> Points;
    /** Riding out rather than being helped away. */
    bool bByHorse = false;

    double Length(const FVector& From) const;
};

class TNWKAI_API FTNWKEssentialRules
{
public:
    static constexpr float EscapeSeconds = 8.0f;
    static constexpr float HelpedSpeed = 260.0f;
    static constexpr float HorseSpeed = 900.0f;

    /** Starts with every principal and resident of world.json. */
    FTNWKEssentialRules();

    /** Protection is world.json's: player, principal, resident or none. */
    void SetProtection(FName PersonId, FName Protection);
    /** A mission's required witness, for that mission. */
    void SetRequired(FName PersonId, bool bRequired);
    /** After an authored death (bea.died): no longer kept alive. */
    void SetGone(FName PersonId);
    bool IsProtected(FName PersonId) const;
    bool IsEssential(FName PersonId) const;

    void AddRoute(const FTNWKEscapeRoute& Route) { Routes.Add(Route); }
    void ClearRoutes() { Routes.Reset(); }
    void BeginEncounter(FName EncounterId);

    /** Has this person already got away from this encounter? Then they do not come back to it. */
    bool HasLeft(FName PersonId) const { return Left.Contains(PersonId); }

    /** What happens. IsHidden answers whether a point is out of the player's sight; Route is filled for Escape. */
    ETNWKHarmOutcome Decide(const FTNWKHarm& Harm, const FTNWKCombatSpaces& Spaces, TFunctionRef<bool(const FVector&)> IsHidden, FTNWKEscapeRoute& OutRoute);

private:
    bool ChooseRoute(const FVector& From, const FTNWKCombatSpaces& Spaces, TFunctionRef<bool(const FVector&)> IsHidden, FTNWKEscapeRoute& OutRoute) const;

    TMap<FName, FName> Protected;
    TSet<FName> Required;
    TSet<FName> Gone;
    TSet<FName> Left;
    TArray<FTNWKEscapeRoute> Routes;
    FName Encounter;
};
