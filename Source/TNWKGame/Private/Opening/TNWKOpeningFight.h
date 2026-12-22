// The Names We Keep: unofficial fan concept. The restraint-first combat kit (US-GPL-02) in the early playable: Amos's
// revolver, tins on the corral fence, the road men in P02 and the coach guard in C1_01.
// The rules are FTNWKCombatMachine's (what Amos does) and FTNWKCombatFoes' (what is done to him); this stages them.
// The weapons, tins and hand poses are TEMP shapes and must never ship. New on-screen text is listed in docs/HANDOFF.md for the writers.

#pragma once

#include "Combat/TNWKCombatFoes.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TNWKOpeningFight.generated.h"

class AHUD;
class ATNWKGreyboxPerson;
class ATNWKGreyboxSet;
class ATNWKOpeningDirector;
class USceneComponent;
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

private:
    enum class EMode : uint8 { None, Road, Guard };

    /** How a figure is held: eased, so no limb jumps. */
    struct FHeld
    {
        FVector Hand[2] = { FVector::ZeroVector, FVector::ZeroVector };
        bool bHand[2] = { false, false };
        float Lying = 0.0f;
        float Reel = 0.0f;
        bool bTouched = false;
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
        bool bRests = false;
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
    void Lose(FName Mission);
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
    TObjectPtr<UStaticMeshComponent> MuzzleGlow;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> Dust;
    UPROPERTY(Transient)
    TObjectPtr<UTNWKFocusTargetComponent> RailFocus;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> BottleParts;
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
    float LandedFor = 0.0f;
    float Kick = 0.0f;
    float FlashFor = 0.0f;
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
