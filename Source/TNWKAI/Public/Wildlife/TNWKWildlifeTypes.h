// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-04 Valley wildlife: species rows, agents, groups and events.
//
// A species is a data row (UTNWKWildlifeTable); an agent is a plain struct moved by FTNWKWildlifeSimulation.
// No actor, component or story state per animal. Distances are centimetres, speeds centimetres a second.
// New detail for the writers to approve: the species list, and whether a mountain lion belongs in the valley.

#pragma once

#include "CoreMinimal.h"
#include "DailyLife/TNWKDailyLifeTypes.h"
#include "TNWKWildlifeTypes.generated.h"

/** How a species moves and which simple figure stands in for it. */
UENUM(BlueprintType)
enum class ETNWKWildlifeBody : uint8
{
    Deer,
    Pronghorn,
    Rabbit,
    Coyote,
    Lion,
    /** Feeds on the ground and lifts off as a flock. */
    Songbird,
    /** Always in the air, circling. */
    Raptor,
    /** Sits on the water and lifts off as a flock. */
    Waterfowl,
    /** A shadow under the surface. */
    Fish,
    Count UMETA(Hidden)
};

/** Kinds of ground. A species lists the kinds it lives in; places are marked with habitat areas. */
UENUM(BlueprintType, meta = (Bitflags, UseEnumValuesAsMaskValuesInEditor = "true"))
enum class ETNWKWildlifeHabitat : uint8
{
    None = 0 UMETA(Hidden),
    OpenGrass = 1,
    Scrub = 2,
    TreeLine = 4,
    Creek = 8,
    Pool = 16,
    HighCountry = 32
};
ENUM_CLASS_FLAGS(ETNWKWildlifeHabitat)

UENUM(BlueprintType)
enum class ETNWKWildlifeDayPart : uint8
{
    Dawn,
    Day,
    Dusk,
    Night,
    Count UMETA(Hidden)
};

/** What a group is doing. Its members follow it, each in its own time. */
UENUM(BlueprintType)
enum class ETNWKWildlifeState : uint8
{
    /** Grazing, pecking or drifting on the water. */
    Feeding,
    /** Walking to a new patch. */
    Travelling,
    /** At the water's edge, heads down. */
    Drinking,
    /** Heads up, watching. A rabbit freezes. */
    Alert,
    /** Walking away from someone who will not leave. */
    Withdrawing,
    /** Running. */
    Fleeing,
    /** In the air. */
    Flying,
    /** Coming down on the chosen spot. */
    Landing,
    /** A predator following prey. */
    Stalking,
    /** Shot: the authored fall, then still (D-CH-13). */
    Dying,
    Dead
};

/** Update tier. Every drawn animal moves every frame; the tier sets how often it thinks. */
UENUM(BlueprintType)
enum class ETNWKWildlifeTier : uint8
{
    /** Within 120 m, at most twelve: full behaviour. */
    Near,
    /** To 400 m: four decisions a second, no spacing between neighbours. */
    Mid,
    /** Beyond, or anything within 150 m of a fight: one decision a second. */
    Far
};

/** One season of a species: how common it is and how many keep company. Weight 0 means it is not in the valley. */
USTRUCT(BlueprintType)
struct TNWKAI_API FTNWKWildlifeSeasonRow
{
    GENERATED_BODY()

    FTNWKWildlifeSeasonRow() = default;
    FTNWKWildlifeSeasonRow(float InWeight, int32 InMin, int32 InMax) : Weight(InWeight), MinGroup(InMin), MaxGroup(InMax) {}

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife", meta = (ClampMin = "0"))
    float Weight = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife", meta = (ClampMin = "1", ClampMax = "24"))
    int32 MinGroup = 1;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife", meta = (ClampMin = "1", ClampMax = "24"))
    int32 MaxGroup = 1;
};

/** One species. */
USTRUCT(BlueprintType)
struct TNWKAI_API FTNWKWildlifeSpecies
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife")
    FName SpeciesId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife")
    ETNWKWildlifeBody Body = ETNWKWildlifeBody::Deer;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife", meta = (Bitmask, BitmaskEnum = "/Script/TNWKAI.ETNWKWildlifeHabitat"))
    int32 Habitats = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|When")
    FTNWKWildlifeSeasonRow Winter;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|When")
    FTNWKWildlifeSeasonRow Spring;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|When")
    FTNWKWildlifeSeasonRow Summer;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|When")
    FTNWKWildlifeSeasonRow Autumn;

    /** How active it is at each part of the day, 0 to 1. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|When")
    float Dawn = 1.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|When")
    float Day = 1.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|When")
    float Dusk = 1.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|When")
    float Night = 0.0f;

    /** Gone once snow lies, whatever the season row says. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|When")
    bool bLeavesWithSnow = false;

    /** Heads come up when someone on foot walks this close. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Nerves", meta = (ClampMin = "0"))
    float AlertRadius = 7000.0f;

    /** Runs or lifts off when someone on foot walks this close. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Nerves", meta = (ClampMin = "0"))
    float FleeRadius = 4000.0f;

    /** How far a fright carries it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Nerves", meta = (ClampMin = "0"))
    float FleeDistance = 16000.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Movement", meta = (ClampMin = "1"))
    float WalkSpeed = 110.0f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Movement", meta = (ClampMin = "1"))
    float RunSpeed = 1200.0f;

    /** How far apart a feeding group spreads. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Movement", meta = (ClampMin = "0"))
    float Spread = 1000.0f;

    /** Flight height for birds. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Movement", meta = (ClampMin = "0"))
    float CruiseHeight = 1200.0f;

    /** Not drawn beyond this, so it may appear there in plain sight without being seen to. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Drawing", meta = (ClampMin = "1000"))
    float DrawDistance = 26000.0f;

    /** Height at the shoulder for animals, body length for birds and fish; scales the figure. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Drawing", meta = (ClampMin = "1"))
    float Size = 100.0f;

    /** Share of the group that is this year's young, in summer. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife|Drawing", meta = (ClampMin = "0", ClampMax = "1"))
    float SummerYoung = 0.0f;

    /** Frightens horses and follows prey. Never attacks a person or a horse (US-AI-04). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife")
    bool bPredator = false;

    /** May be hunted after the epilogue (US-GPL-17). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife")
    bool bHuntable = false;

    const FTNWKWildlifeSeasonRow& Row(ETNWKSeason Season) const;
    float Activity(ETNWKWildlifeDayPart Part) const;
    bool IsBird() const { return Body == ETNWKWildlifeBody::Songbird || Body == ETNWKWildlifeBody::Raptor || Body == ETNWKWildlifeBody::Waterfowl; }
    bool IsWater() const { return Body == ETNWKWildlifeBody::Waterfowl || Body == ETNWKWildlifeBody::Fish; }
    bool IsGround() const { return !IsBird() && Body != ETNWKWildlifeBody::Fish; }
};

/** A round patch of one habitat. For a creek or pool, Centre.Z is the water's surface. */
struct TNWKAI_API FTNWKWildlifeArea
{
    ETNWKWildlifeHabitat Kind = ETNWKWildlifeHabitat::OpenGrass;
    FVector Centre = FVector::ZeroVector;
    double Radius = 0.0;

    bool Contains2D(const FVector& Point, double Margin = 0.0) const { return FVector::DistSquared2D(Centre, Point) < FMath::Square(Radius + Margin); }
    bool IsWater() const { return Kind == ETNWKWildlifeHabitat::Creek || Kind == ETNWKWildlifeHabitat::Pool; }
};

/** Somewhere no animal goes: Mercy, Lark Siding, a mission set, a running scene. */
struct TNWKAI_API FTNWKWildlifeExclusion
{
    FName Id;
    FVector Centre = FVector::ZeroVector;
    double Radius = 0.0;
    /** Birds may pass above this. */
    double Height = 3500.0;
};

enum class ETNWKWildlifeNoise : uint8
{
    Gunshot,
    Wagon,
    Train,
    Fire,
    /** A shout, a slammed gate. */
    Bump
};

/** What the animals can notice this frame. */
struct TNWKAI_API FTNWKWildlifeContext
{
    /** Camera, for the rule that nothing appears in view. */
    FVector ViewLocation = FVector::ZeroVector;
    FVector ViewForward = FVector::ForwardVector;
    /** Cosine of the view cone's half angle, with a margin. */
    double ViewConeCos = 0.5;

    FVector PlayerLocation = FVector::ZeroVector;
    FVector PlayerVelocity = FVector::ZeroVector;
    bool bPlayerMounted = false;
    /** The player's horse, ridden or standing; predators keep off it and frighten it. */
    bool bHorse = false;
    FVector HorseLocation = FVector::ZeroVector;
    /** Keeping low: animals let you closer. */
    bool bPlayerCrouched = false;

    ETNWKSeason Season = ETNWKSeason::Spring;
    float MinuteOfDay = 720.0f;
    /** 0 to 1. Species that leave with snow go above 0.15. */
    float SnowCover = 0.0f;
    /** 1 in fair weather; rain, storm and heavy snow keep animals lying up. */
    float WeatherActivity = 1.0f;

    /** A fight: animals within 150 m of it drop to the far tier and keep running. */
    bool bCombat = false;
    FVector CombatLocation = FVector::ZeroVector;
};

/** One animal. */
struct TNWKAI_API FTNWKWildlifeAgent
{
    int32 Id = 0;
    int32 Species = INDEX_NONE;
    int32 Group = INDEX_NONE;
    ETNWKWildlifeState State = ETNWKWildlifeState::Feeding;
    ETNWKWildlifeTier Tier = ETNWKWildlifeTier::Far;

    FVector Position = FVector::ZeroVector;
    FVector Goal = FVector::ZeroVector;
    /** Place in the herd or flock, relative to its centre. */
    FVector Offset = FVector::ZeroVector;
    double GroundZ = 0.0;

    float Yaw = 0.0f;
    float Speed = 0.0f;
    float WantSpeed = 0.0f;
    float VerticalSpeed = 0.0f;
    /** 0.9 to 1.1, or about 0.6 for this year's young. */
    float Scale = 1.0f;
    /** Seconds in State. */
    float StateTime = 0.0f;
    /** Seconds until it reacts to the group's new state. */
    float Delay = 0.0f;
    /** Seconds until it next does something of its own: a step, a look round. */
    float ActIn = 0.0f;
    float ProbeIn = 0.0f;
    /** Gait or wing-beat cycle, in turns. */
    float Phase = 0.0f;
    /** 0 head up, 1 head down to feed or drink. */
    float HeadDown = 0.0f;
    float Bank = 0.0f;
    /** Feeding, but with the head up for a moment. */
    bool bLooking = false;
    bool bAirborne = false;
    /** Turned away by a wall, a drop or an edge until this runs out. */
    float BlockedFor = 0.0f;
    float BlockedTurn = 0.0f;
    float DistanceToPlayer = 0.0f;
};

/** A herd, flock, party or lone animal. */
struct TNWKAI_API FTNWKWildlifeGroup
{
    bool bActive = false;
    int32 Serial = 0;
    int32 Species = INDEX_NONE;
    int32 Count = 0;
    ETNWKWildlifeState State = ETNWKWildlifeState::Feeding;
    float StateTime = 0.0f;
    float StateFor = 0.0f;
    float ThinkIn = 0.0f;

    /** Where it feeds; the centre members keep to. */
    FVector Home = FVector::ZeroVector;
    FVector Centroid = FVector::ZeroVector;
    double NearestToPlayer = UE_DOUBLE_BIG_NUMBER;

    /** What it is running from, and which way. */
    FVector Threat = FVector::ZeroVector;
    float FleeYaw = 0.0f;
    double FleeLeft = 0.0;

    /** Used to someone sitting still: 1 is wary, lower lets them closer. */
    float Nerve = 1.0f;
    float QuietFor = 0.0f;

    /** Birds: the moving centre of the flock. */
    FVector FlightCentre = FVector::ZeroVector;
    float FlightYaw = 0.0f;
    float FlightCurl = 0.0f;
    float FlightSpeed = 0.0f;
    double FlightHeight = 0.0;
    double FlightTarget = 0.0;
    double FlightGround = 0.0;
    /** Water area it belongs to, for ducks and fish. */
    int32 Area = INDEX_NONE;
    /** Predators: the group followed, by serial so a reused slot is never mistaken for it. */
    int32 Prey = INDEX_NONE;
    int32 PreySerial = 0;
    float RetargetIn = 0.0f;
    /** Predators: seconds until it may frighten a horse again. */
    float FearIn = 0.0f;
    /** On its way out of the valley; removed once out of sight. */
    bool bLeaving = false;
};

enum class ETNWKWildlifeEventKind : uint8
{
    /** A flock went up: play wings. */
    TookOff,
    /** A herd broke: play hooves. */
    Ran,
    /** Ducks came down on water. */
    SplashDown,
    /** A predator is within 30 m of the player's horse: US-HOR-02's fear rule (HRS-05). */
    PredatorNearHorse,
    /** An animal was hit and is falling. */
    Downed
};

struct TNWKAI_API FTNWKWildlifeEvent
{
    ETNWKWildlifeEventKind Kind = ETNWKWildlifeEventKind::Ran;
    FName SpeciesId;
    FVector Location = FVector::ZeroVector;
    int32 Count = 0;
};

/** Where an animal was killed; nothing new appears near it for a game hour. The only wildlife a save may hold. */
struct TNWKAI_API FTNWKWildlifeKill
{
    FName SpeciesId;
    FVector Location = FVector::ZeroVector;
    float SecondsAgo = 0.0f;
};

/** Counts and rates. The defaults are the Laptop preset; a preset may change counts, never the look. */
USTRUCT(BlueprintType)
struct TNWKAI_API FTNWKWildlifeSettings
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife", meta = (ClampMin = "0", ClampMax = "64"))
    int32 MaxGroups = 14;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife", meta = (ClampMin = "0", ClampMax = "400"))
    int32 MaxAgents = 84;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife", meta = (ClampMin = "0"))
    int32 MaxNearAgents = 12;

    /** Seconds between attempts to bring in another group. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife", meta = (ClampMin = "0.05"))
    float SpawnInterval = 0.35f;

    /** Ground looked up per frame, in line traces. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife", meta = (ClampMin = "1"))
    int32 MaxGroundProbesPerStep = 8;

    /** Habitat of ground no area covers. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife", meta = (Bitmask, BitmaskEnum = "/Script/TNWKAI.ETNWKWildlifeHabitat"))
    int32 DefaultHabitats = 3;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife")
    int32 Seed = 1903;
};
