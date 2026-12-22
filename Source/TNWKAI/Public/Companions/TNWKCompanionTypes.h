// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-03 Companions: what the follow planner reads and orders, and the "comment when" rules.
// Distances are centimetres. No bond or trust value exists here or anywhere (D-CH-10).

#pragma once

#include "CoreMinimal.h"
#include "TNWKCompanionTypes.generated.h"

UENUM(BlueprintType)
enum class ETNWKCompanionMode : uint8
{
    /** Beside or behind the player, at the player's pace. */
    Follow,
    /** Stands at a place until called on. */
    Wait,
    /** Withdrawing from a fight, or leading a child out of one. */
    Withdraw,
    /** A scene, a conversation or a two-person interaction has them: the planner leaves them alone. */
    Yielded
};

UENUM(BlueprintType)
enum class ETNWKCompanionGait : uint8
{
    Stand,
    Walk,
    Jog,
    Run
};

/** What makes a companion speak up. */
UENUM(BlueprintType)
enum class ETNWKRemarkWhen : uint8
{
    /** The player comes within Radius of Place. */
    NearPlace,
    /** The player has stood about for Seconds. */
    PlayerIdle,
    /** The player has run for Seconds. */
    PlayerHurrying,
    /** Riding together for Seconds. */
    Riding,
    /** A fight ended Seconds ago. */
    AfterFight,
    /** This companion was left behind and has caught up. */
    CaughtUp,
    /** Something else said so: Signal. */
    Signal
};

/** One "comment when" rule. RemarkId is a line or conversation ID; the words live in the line database. */
USTRUCT(BlueprintType)
struct TNWKAI_API FTNWKRemarkRule
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Companion")
    FName RemarkId;

    /** Who says it; must be following. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Companion")
    FName CompanionId;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Companion")
    ETNWKRemarkWhen When = ETNWKRemarkWhen::NearPlace;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Companion")
    FVector Place = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Companion", meta = (ClampMin = "0"))
    float Radius = 1500.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Companion", meta = (ClampMin = "0"))
    float Seconds = 20.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Companion")
    FName Signal;

    /** Seconds before it may be said again; 0 says it once. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Companion", meta = (ClampMin = "0"))
    float RepeatAfter = 0.0f;
};

/** A doorway or a footbridge's end: passed one at a time, never stood in. */
struct TNWKAI_API FTNWKCompanionDoorway
{
    FVector Centre = FVector::ZeroVector;
    /** Horizontal unit vector through the opening. */
    FVector Through = FVector::ForwardVector;
    double HalfWidth = 45.0;
    /** Nobody waits closer than this, on either side. */
    double Clear = 170.0;
    /** How far along the wall each way this is the way through. */
    double Reach = 700.0;
};

/** Somewhere to keep out of: an interactable's approach point, a hearth. */
struct TNWKAI_API FTNWKKeepClear
{
    FVector Centre = FVector::ZeroVector;
    double Radius = 90.0;
};

/** The player this frame. */
struct TNWKAI_API FTNWKCompanionLeader
{
    FVector Location = FVector::ZeroVector;
    FVector Velocity = FVector::ZeroVector;
    float Yaw = 0.0f;
    bool bMounted = false;
    bool bFighting = false;
    /** Moved by a cut or a load: companions are put beside the player at once, under the same cover. */
    bool bCut = false;

    FVector ViewLocation = FVector::ZeroVector;
    FVector ViewForward = FVector::ForwardVector;
    double ViewConeCos = 0.5;

    bool CanSee(const FVector& Point, double Radius = 60.0) const;
};

/** One companion: where they are (given each frame) and what they should do (planned). */
struct TNWKAI_API FTNWKCompanion
{
    FName Id;
    ETNWKCompanionMode Mode = ETNWKCompanionMode::Follow;
    bool bMounted = false;

    // Given.
    FVector Location = FVector::ZeroVector;
    float Yaw = 0.0f;
    /** The mover could not get on for this long (a wall, a corner). */
    float StuckFor = 0.0f;

    // Planned.
    int32 Slot = INDEX_NONE;
    FVector Target = FVector::ZeroVector;
    float Speed = 0.0f;
    float FaceYaw = 0.0f;
    ETNWKCompanionGait Gait = ETNWKCompanionGait::Stand;
    /** Waiting their turn at a doorway. */
    bool bQueued = false;
    /** Put them at PlaceAt now; nobody can see either place. */
    bool bPlace = false;
    FVector PlaceAt = FVector::ZeroVector;

    // Wait and Withdraw.
    FVector WaitAt = FVector::ZeroVector;
    float WaitYaw = 0.0f;
    float WithdrawSpeed = 380.0f;
    /** What they go back to when a scene lets them go. */
    ETNWKCompanionMode BeforeYield = ETNWKCompanionMode::Follow;

    // Kept by the planner.
    float BehindFor = 0.0f;
    bool bWasBehind = false;
    bool bCaughtUp = false;
    bool bMoving = false;
};
