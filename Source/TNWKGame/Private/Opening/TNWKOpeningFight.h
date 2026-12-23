// The Names We Keep: unofficial fan concept. The restraint-first combat kit (US-GPL-02) in the early playable: Amos's
// revolver, tins on the corral fence, the road men in P02 and the coach guard in C1_01.
// The rules are FTNWKCombatMachine's (what Amos does) and FTNWKCombatFoes' (what is done to him); this stages them.
// The weapons, tins and hand poses are TEMP shapes and must never ship. New on-screen text is listed in docs/HANDOFF.md for the writers.

#pragma once

#include "Combat/TNWKCombatFoes.h"
#include "Combat/TNWKGunfight.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TNWKOpeningFight.generated.h"

class AHUD;
class ATNWKGreyboxPerson;
class ATNWKGreyboxSet;
class ATNWKOpeningDirector;
class USceneComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTexture2D;
class UStaticMeshComponent;
class UTNWKCombatComponent;
class UTNWKCombatTargetComponent;
class UTNWKFocusTargetComponent;
class UTNWKGreyboxFigure;
struct FTNWKOpeningStep;
enum class ETNWKInputAction : uint8;

/** One armed person against Amos. */
struct FTNWKGunman
{
    FName Who;
    FVector At = FVector::ZeroVector;
    /** Places he keeps behind, nearest first; none, and he stands where he is. */
    TArray<FVector> Cover;
    /** Seconds before he comes in. */
    float After = 0.0f;
    bool bShotgun = false;
    /** 0 gives up at the first warning; 1 has to be hurt or left alone. */
    float Nerve = 0.5f;
    /** What he is to the record (conduct.json): hostile, security for the railway's hired men, or lawman. */
    FName Class = TEXT("hostile");
};

struct FTNWKGunfightRules
{
    /** How many must be down, given up or gone before the rest go too. 0 is all of them. */
    int32 Enough = 0;
    /** People on Amos's side who shoot as well, and miss a good deal. They can't be killed. */
    TArray<FName> Friends;
    /** Raised if Amos goes down: a condition the mission's record names. */
    FName Failure = TEXT("amos_incapacitated");
    /** Also over when this says so: everyone safe, a door open, a train gone. */
    TFunction<bool()> Over;
};

UCLASS(NotBlueprintable)
class ATNWKOpeningFight : public AActor
{
    GENERATED_BODY()

public:
    ATNWKOpeningFight();

    /** Once the player, the people and the sound are there. */
    void Setup(ATNWKOpeningDirector& InDirector);
    /** Each frame, after the director's own work. */
    void Follow(float DeltaSeconds);
    void DrawSights(AHUD& Screen, float Wide, float ScreenHeight) const;

    /** P02's roadside, "Fight without drawing": hands, guard and voice, until both have had enough and run. */
    FTNWKOpeningStep RoadFight(const FText& Objective);
    /** C1_01, with the coach stopped: the guard gets down and goes for his shotgun. */
    FTNWKOpeningStep FaceGuard(const FText& Objective);
    /**
     * Several armed people at once, for the few missions that have it. Warning, wounding, taking a gun away and leaving them be
     * all end it; nobody has to die. Lets Amos draw by itself. An automated run wins it.
     */
    FTNWKOpeningStep Gunfight(const FText& Objective, TArray<FTNWKGunman> Foes, FTNWKGunfightRules Rules = FTNWKGunfightRules());
    /** What the restart's cover says: this fight's own line if the fight was lost. */
    FText RestartLine(const FText& Otherwise);

    UTNWKCombatComponent* GetCombat() const { return Combat; }
    /** For tests: how someone stands, and how the bottles are doing. */
    ETNWKPosture GetPosture(FName Who) const;
    bool IsStillFighting(FName Who) const;
    int32 NumStandingBottles() const;
    int32 NumDownBottles() const { return Down; }
    FVector GetBottle(int32 Index) const;
    static FVector BottlePlace();
    const FTNWKCombatFoes& GetFoes() const { return Foes; }
    bool IsOn() const { return Mode != EMode::None; }
    ATNWKGreyboxPerson* DebugPerson(FName Who) const { return PersonOf(Who); }
    /** Blows met and blows taken since the last fight began: for tests, never shown. */
    FIntPoint GetBlows() const { return Blows; }
    const FTNWKGunfight& GetGunfight() const { return Gunplay; }
    bool IsAmosLow() const { return bAmosLow; }
    bool HasLost() const { return bLost; }
#if !UE_BUILD_SHIPPING
    /** For tests: a gunfight here and now, in whatever stage is running, with nothing after it. */
    void DebugGunfight(TArray<FTNWKGunman> With, FTNWKGunfightRules By);
#endif

    /** After everyone has moved and the director has said how Amos sits or stands: this may say otherwise. */
    virtual void Tick(float DeltaSeconds) override;

private:
    enum class EMode : uint8 { None, Road, Guard, Guns };

    /** How a figure is held: eased, so no limb jumps. */
    struct FHeld
    {
        FVector Hand[2] = { FVector::ZeroVector, FVector::ZeroVector };
        bool bHand[2] = { false, false };
        float Lying = 0.0f;
        float Reel = 0.0f;
        /** Down on his haunches, and out to one side. */
        float Low = 0.0f;
        float Lean = 0.0f;
        /** Behind a blow: back below nought, in above it. */
        float Swing = 0.0f;
        bool bTouched = false;
    };
    /** One of the armed people in a gunfight, and what he carries. */
    struct FGang
    {
        FTNWKGunman Plan;
        int32 Gun = INDEX_NONE;
        FVector Keeps = FVector::ZeroVector;
        FVector Peek = FVector::ZeroVector;
        FVector RunsTo = FVector::ZeroVector;
        ETNWKGunAct Last = ETNWKGunAct::Waiting;
        int32 LastPlace = INDEX_NONE;
        bool bGunDown = false;
        /** Where he was last frame: a jump means a scene has put him somewhere else, whole again. */
        FVector Stood = FVector::ZeroVector;
    };
    struct FFriend
    {
        FName Who;
        int32 Gun = INDEX_NONE;
        FVector AimsAt = FVector::ZeroVector;
        float Aims = 0.0f;
    };
    struct FPuff
    {
        TWeakObjectPtr<UStaticMeshComponent> Card;
        TWeakObjectPtr<UMaterialInstanceDynamic> Look;
        FVector Drift = FVector::ZeroVector;
        float Age = 10.0f;
        float Life = 1.7f;
        float Size = 50.0f;
    };
    struct FEcho
    {
        FVector At = FVector::ZeroVector;
        float In = 0.0f;
        float Gain = 0.0f;
    };
    struct FBottle
    {
        FVector Foot = FVector::ZeroVector;
        bool bTin = false;
        bool bStands = false;
    };
    struct FPiece
    {
        TWeakObjectPtr<UStaticMeshComponent> Part;
        FVector Velocity = FVector::ZeroVector;
        FRotator Spin = FRotator::ZeroRotator;
        float Age = 0.0f;
        double Floor = 4.0;
        bool bRests = false;
        /** Cleared away by itself after a while. */
        bool bLitter = false;
    };

    void Enlist(FName Who, FName VictimClass, bool bArmed, float Resolve);
    const FTNWKCombatTarget* TargetOf(FName Who) const;
    int32 IdOf(FName Who) const;
    ATNWKGreyboxPerson* PersonOf(FName Who) const;
    /** Behind a cover: everyone upright and unhurt, nobody to fight, the weapon in its holster with fresh rounds. */
    void StandDown();
    void Permit();
    void StepFoes(float DeltaSeconds);
    void MoveRoadMen(float DeltaSeconds);
    void Lose(FName Mission, FName Condition = TEXT("amos_incapacitated"));

    // ---- gunfights, and what a shot does (TNWKOpeningFightGuns.cpp) ----
    void BeginGang(const TArray<FTNWKGunman>& With, const FTNWKGunfightRules& By);
    bool StepGangStep(float DeltaSeconds);
    void EndGang();
    void ClearGang();
    void StepGang(float DeltaSeconds);
    void MoveGang(FGang& One, FTNWKGunHand& Hand);
    void PoseGang(float DeltaSeconds);
    /** After a fight, a scene may want one of them again. */
    void LetGo(FName Who);
    void GangShoots(const FTNWKGunEvent& Event);
    FGang* GangOf(int32 TargetId);
    bool InGang(FName Who) const;
    /** Where from, beside or over what he keeps behind, he can see Amos. */
    FVector FindPeek(const FVector& Keeps) const;
    FVector AmosFeet() const;
    void WatchCover(float DeltaSeconds);
    void SetGoalInGunfight();
    int32 MakeGun(AActor& Body, USceneComponent* Parent, bool bLong);
    void DropGun(int32 Gun, const FVector& Beside, double Yaw);
    void Smoke(const FVector& At, const FVector& Along, float Size);
    /** Where a shot ends: a mark, and dust or splinters. */
    void Strike(const FVector& From, const FVector& To);
    void Startle(const FVector& Muzzle);
    void Mutter(const FText& Text, float Seconds, bool bInsist = false);
    void TickShots(float DeltaSeconds);
    void DrawGunfight(AHUD& Screen, float Wide, float ScreenHeight) const;
    void HandleCombat(const FTNWKCombatEvent& Event);
    void Shot();

    void PosePeople(float DeltaSeconds);
    void PoseAmos(float DeltaSeconds);
    void PoseGuardsGun(float DeltaSeconds);
    void Hold(UTNWKGreyboxFigure& Figure, FHeld& How, const TOptional<FVector>& Left, const TOptional<FVector>& Right, float DeltaSeconds) const;
    void Lay(UTNWKGreyboxFigure& Figure, FHeld& How, bool bLying, const FVector& Stands, float DeltaSeconds) const;
    void BuildRevolver();
    void BuildLongGun();
    void Flash(const FVector& Muzzle, const FVector& Along);
    void Rumble(float Strength, float Seconds) const;

    void SetupPractice();
    void TickPractice(float DeltaSeconds);
    void SetOutBottles();
    void ClearBottles();
    void KnockOff(int32 Index, const FVector& Along);
    void Say(const FText& Text, float Seconds);
    FText KeyName(ETNWKInputAction Action) const;

    UPROPERTY(Transient)
    TObjectPtr<ATNWKOpeningDirector> Director;
    UPROPERTY(Transient)
    TObjectPtr<UTNWKCombatComponent> Combat;
    UPROPERTY(Transient)
    TMap<FName, TObjectPtr<UTNWKCombatTargetComponent>> Parts;
    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> Revolver;
    UPROPERTY(Transient)
    TObjectPtr<ATNWKGreyboxSet> LongGun;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> MuzzleGlow;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> Dust;
    UPROPERTY(Transient)
    TObjectPtr<UTNWKFocusTargetComponent> RailFocus;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> BottleParts;
    UPROPERTY(Transient)
    TArray<TObjectPtr<USceneComponent>> Guns;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Marks;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UObject>> Kept;
    TArray<FGang> Gang;
    /** From an earlier fight in the same scene: as they were left, until a scene or a cover moves them. */
    TArray<FGang> Past;
    TArray<FFriend> Friends;
    FTNWKGunfight Gunplay;
    FTNWKGunfightRules Rules;
    /** Pale, soft and see-through: gunsmoke by day. The engine's own card for pictures on glass, with a round of our own making on it. */
    UPROPERTY()
    TObjectPtr<UMaterialInterface> SmokeCard;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> SmokeRound;
    TArray<FPuff> Puffs;
    TArray<FEcho> Echoes;
    /** People keeping their heads down after a shot too near them. */
    TMap<FName, float> Ducks;
    int32 NextMark = 0;
    int32 NextPuff = 0;
    int32 NextGlow = 0;
    float GangFor = 0.0f;
    float AloneFor = 0.0f;
    float LowFor = 0.0f;
    float Dim = 0.0f;
    float Sting = 0.0f;
    float Climb = 0.0f;
    float Fall = 0.0f;
    float QuietFor = 0.0f;
    float ComplainIn = 0.0f;
    bool bAmosLow = false;
    bool bDriverMinds = false;
    bool bBrokeOff = false;
    bool bLostToGuns = false;
    bool bSaddleAim = false;
    TArray<FBottle> Bottles;
    TArray<FPiece> Pieces;
    int32 Down = 0;
    bool bMyPrompt = false;

    EMode Mode = EMode::None;
    FTNWKCombatFoes Foes;
    TMap<FName, FHeld> Held;
    FHeld Mine;
    bool bRan[2] = { false, false };
    float UpFor[2] = { 0.0f, 0.0f };
    float SettledFor = 0.0f;
    float RoadFor = 0.0f;
    float LandedFor = 0.0f;
    float Kick = 0.0f;
    TArray<float> FlashFor;
    float DustFor = 0.0f;
    bool bRevolverInHand = false;
    bool bGunFits = false;
    bool bWasCovered = false;
    bool bLost = false;
    bool bGunLies = false;
    FTransform GunLeans;
    FTransform GunNow;
    FName LostIn;
    FIntPoint Blows = FIntPoint::ZeroValue;
    FText Line;
    float LineFor = 0.0f;
};
