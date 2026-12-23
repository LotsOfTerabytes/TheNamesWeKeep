// The Names We Keep: unofficial fan concept. Restraint-first combat (US-GPL-02): the engine side of FTNWKCombatMachine.
//
// Put a UTNWKCombatComponent on the player and a UTNWKCombatTargetComponent on everyone else in the space:
//
//   UTNWKCombatComponent* Combat = NewObject<UTNWKCombatComponent>(PlayerCharacter);
//   Combat->RegisterComponent();
//   UTNWKCombatTargetComponent* Guard = NewObject<UTNWKCombatTargetComponent>(GuardActor);
//   Guard->VictimClass = TEXT("security");
//   Guard->RegisterComponent();
//
// It does nothing at all until somebody who can be fought is near, so it costs the quiet parts of the game nothing.
//
// Controls, all in US-ENG-05's registry and on the player's own keys. Pad: L2 raise, R2 fire, R1 shove (press), grapple
// (hold) or tackle (running), D-pad left warn, Square disarm or load, Cross tie, Circle holster while lowered. Keys: right
// mouse raise, left mouse fire while raised and hands while not, G hands, T warn, R disarm or load, E tie, X draw or holster.
// Letting the weapon go (C5_04) has no key yet: bMayDrop puts it on Circle while raised.

#pragma once

#include "CoreMinimal.h"
#include "Combat/TNWKCombatMachine.h"
#include "Components/ActorComponent.h"
#include "Components/SceneComponent.h"
#include "Subsystems/WorldSubsystem.h"
#include "TNWKCombatComponent.generated.h"

class ATNWKPlayerController;
struct FHitResult;
class UTNWKCombatTargetComponent;
struct FTNWKConductReport;

TNWKGAME_API DECLARE_LOG_CATEGORY_EXTERN(LogTNWKCombat, Log, All);

/** From the player, to whatever moves and sounds the body. */
DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnCombatEvent, const FTNWKCombatEvent&);
DECLARE_MULTICAST_DELEGATE_TwoParams(FTNWKOnTargetPosture, ETNWKPosture /*Posture*/, const FVector& /*From the player, on the ground*/);

/** Off, or how much the reticle slows near a body. It never pulls, and never prefers a head. */
UENUM(BlueprintType)
enum class ETNWKAimAssist : uint8
{
    Off,
    Low,
    Standard
};

/** Makes an actor someone who can be stopped, or someone who can never be hurt. */
UCLASS(ClassGroup = (TNWK), meta = (BlueprintSpawnableComponent))
class TNWKGAME_API UTNWKCombatTargetComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UTNWKCombatTargetComponent();

    /** conduct.json: hostile, security, lawman, civilian, worker; or player, principal, resident, who are protected. */
    UPROPERTY(EditAnywhere, Category = "Combat")
    FName VictimClass = TEXT("hostile");

    /** Who this is, for the story's record. None for an unnamed man. */
    UPROPERTY(EditAnywhere, Category = "Combat")
    FName PersonId;

    UPROPERTY(EditAnywhere, Category = "Combat")
    bool bArmed = true;

    /** Archie. No fight can start within 30 m. */
    UPROPERTY(EditAnywhere, Category = "Combat")
    bool bChild = false;

    /** How much talking down he takes: 0.5 little, 1 ordinary, 2 a lot. */
    UPROPERTY(EditAnywhere, Category = "Combat", meta = (ClampMin = "0.2", ClampMax = "4"))
    float Resolve = 1.0f;

    /** Slide the actor when shoved, and keep a held man at arm's length. Off when an animated body does it. */
    UPROPERTY(EditAnywhere, Category = "Combat")
    bool bMoveOwner = true;

    /** The actor's own origin is at his feet; otherwise they are found from its collision. */
    UPROPERTY(EditAnywhere, Category = "Combat")
    bool bOriginAtFeet = false;

    /** Crouched now. Whoever moves the body says so. */
    bool bLow = false;

    /** A part to lay over when he is down, until there are animations. */
    TWeakObjectPtr<USceneComponent> GreyBoxBody;

    FTNWKOnTargetPosture OnPosture;

    /** Feet, in the world. */
    FVector GetFeet() const;
    int32 GetCombatId() const { return CombatId; }

    virtual void OnRegister() override;
    virtual void OnUnregister() override;

private:
    friend class UTNWKCombatComponent;

    int32 CombatId = INDEX_NONE;
    FVector Push = FVector::ZeroVector;
};

/** Everyone with a UTNWKCombatTargetComponent, so nothing iterates actors. */
UCLASS()
class TNWKGAME_API UTNWKCombatRegistry : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    TArray<TWeakObjectPtr<UTNWKCombatTargetComponent>> People;
};

UCLASS(ClassGroup = (TNWK), meta = (BlueprintSpawnableComponent))
class TNWKGAME_API UTNWKCombatComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UTNWKCombatComponent();

    /** Nobody nearer than this: the component sleeps. */
    static constexpr double WakeRange = 5000.0;

    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    FTNWKCombatMachine& GetMachine() { return Machine; }
    const FTNWKCombatMachine& GetMachine() const { return Machine; }

    /** Someone armed is up and willing, nearby. Free roam's bCalm is the opposite. */
    bool IsInFight() const { return bAwake && Machine.NumFighting() > 0; }
    /** Multiply look input by this (US-ENG-05). 1 unless the reticle is near a body and assist is on. */
    float GetLookScale() const { return LookScale; }

    /** A checkpoint restart: everyone stands again, unhurt and armed as placed. */
    void Restart(bool bHasWeapon = true, int32 LoadedRounds = 5, int32 SpareRounds = 6);

    UPROPERTY(EditAnywhere, Category = "Combat")
    ETNWKAimAssist AimAssist = ETNWKAimAssist::Low;

    UPROPERTY(EditAnywhere, Category = "Combat")
    bool bEnabled = true;

    /** The weapon may be out with nobody to use it on (target practice). Otherwise it is only drawn in a fight. */
    UPROPERTY(EditAnywhere, Category = "Combat")
    bool bWithoutFight = false;

    /** Off: hands and voice only, and the raise button is left to whoever wants it (a raised guard). */
    UPROPERTY(EditAnywhere, Category = "Combat")
    bool bMayDraw = true;

    UPROPERTY(EditAnywhere, Category = "Combat")
    bool bMayTie = true;

    UPROPERTY(EditAnywhere, Category = "Combat")
    bool bMayDrop = false;

    /** On: with the reticle on someone protected the trigger does nothing at all. Off: the shot is refused and the mission restarts. */
    UPROPERTY(EditAnywhere, Category = "Combat")
    bool bHoldFireAtProtected = false;

    /** The weapon works from the saddle: raise and fire, nothing with the hands. */
    UPROPERTY(EditAnywhere, Category = "Combat")
    bool bFromSaddle = false;

    /** This frame's trigger, from someone in the saddle, where US-ENG-05's map has no Fire yet. Read once. */
    bool bSaddleFire = false;

    /** Off: no loading now. */
    bool bMayLoad = true;

    /** What a shot from one place to another meets first, people and horses aside: what stops a body stops a bullet. */
    static bool FindSolid(const UWorld& World, const FVector& From, const FVector& To, FHitResult& OutHit, const AActor* Ignored = nullptr);

    /** Whom the reticle is on, or null; and whether it is someone who can never be hurt. */
    const FTNWKCombatTarget* GetAimedAt() const { return Machine.FindTarget(AimedAt); }
    bool IsOnProtected() const { return GetAimedAt() && GetAimedAt()->IsProtected(); }

    FTNWKOnCombatEvent OnCombatEvent;
    /** Otherwise UTNWKMissionDirector::ReportConduct. */
    TFunction<void(const FTNWKConductReport&)> ReportConduct;
    /** Who saw it (US-AI-02's witnesses). Otherwise nobody is named. */
    TFunction<void(const FVector& /*Where*/, TArray<FName>& /*OutWitnesses*/)> FindWitnesses;
    /** The zone for the record; None asks nothing. */
    FName Zone;

private:
    void SyncPeople(const FVector& Player, const FVector& Eye, const FVector& Look);
    void ReadButtons(const ATNWKPlayerController& PlayerController, FTNWKCombatInput& Input) const;
    void Shoot(const FVector& Eye, const FVector& Look);
    void Deliver();
    void Record(const FTNWKCombatEvent& Event);
    void MoveBodies(float DeltaSeconds, const FVector& Player, const FVector& Look);
    void ShowPrompt(const FVector& Player, const FVector& Look);
    void CheckTime();
    UTNWKCombatTargetComponent* FindPerson(int32 Id) const;

    FTNWKCombatMachine Machine;
    TArray<FTNWKCombatEvent> Delivering;
    int32 AimedAt = INDEX_NONE;
    float LookScale = 1.0f;
    bool bAwake = false;
    bool bTimeWarned = false;
    FText MyVerb;
    bool bMyPrompt = false;
};
