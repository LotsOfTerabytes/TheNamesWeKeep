#pragma once

#include "CoreMinimal.h"
#include "TNWKGameInstanceSubsystem.h"
#include "Templates/SubclassOf.h"
#include "Horse/TNWKHorse.h"
#include "Horse/TNWKHorseTypes.h"
#include "TNWKHorseRegistrySubsystem.generated.h"

class ITNWKHorseEntityStore;
class UTNWKHorseIdentity;

/** Why a horse spawn failed. */
UENUM(BlueprintType)
enum class ETNWKHorseSpawnResult : uint8
{
    Spawned,
    AlreadyLive,
    UnknownHorse,
    NoWorld,
    SpawnFailed
};

/**
 * Holds every named horse's record (HRS-01) and spawns the actors that view them.
 *
 * Saving goes through ITNWKHorseEntityStore: narrative-systems calls SaveTo when it writes
 * `physical.entities` and LoadFrom when it reads one. Records are never read by story
 * conditions. Sized for 32 named horses, over twice the 14 planned.
 *
 * Blueprint sees identity and look only (FTNWKHorseAppearance). Bond, health and stamina are
 * reachable from C++ alone (D-CH-10); TNWK.Horses.NoConditionMeter checks this.
 */
UCLASS()
class TNWKHORSES_API UTNWKHorseRegistrySubsystem : public UTNWKGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    static constexpr int32 Capacity = 32;

    virtual void Deinitialize() override;

    // --- Identity ---

    /** Registers a horse's identity and, if it has no record yet, creates its starting record. */
    UFUNCTION(BlueprintCallable, Category = "Horses")
    bool RegisterIdentity(UTNWKHorseIdentity* Identity);

    UFUNCTION(BlueprintPure, Category = "Horses")
    bool HasHorse(FName HorseId) const;

    UFUNCTION(BlueprintPure, Category = "Horses")
    bool GetAppearance(FName HorseId, FTNWKHorseAppearance& OutAppearance) const;

    /** Every horse owned by a person, sorted by id. */
    UFUNCTION(BlueprintPure, Category = "Horses")
    TArray<FName> GetHorsesOwnedBy(FName OwnerId) const;

    UFUNCTION(BlueprintPure, Category = "Horses")
    TArray<FName> GetAllHorseIds() const;

    // --- Tack (HRS-09) ---

    UFUNCTION(BlueprintCallable, Category = "Horses|Tack")
    bool SetTackPiece(FName HorseId, const FTNWKTackPiece& Piece);

    UFUNCTION(BlueprintCallable, Category = "Horses|Tack")
    bool RemoveTackSlot(FName HorseId, ETNWKTackSlot Slot);

    // --- Actors (views) ---

    /** Spawns the horse's actor at Transform and reads its record into it. */
    UFUNCTION(BlueprintCallable, Category = "Horses", meta = (WorldContext = "WorldContextObject"))
    ETNWKHorseSpawnResult SpawnHorse(UObject* WorldContextObject, FName HorseId, TSubclassOf<ATNWKHorse> HorseClass,
        const FTransform& Transform, ATNWKHorse*& OutHorse);

    UFUNCTION(BlueprintPure, Category = "Horses")
    ATNWKHorse* FindLiveHorse(FName HorseId) const;

    /**
     * Writes a live horse's changing state back into its record. Call on stabling, hitching
     * and before saving. ZoneId and PlaceId of None keep the previous values.
     */
    UFUNCTION(BlueprintCallable, Category = "Horses")
    bool WriteBack(ATNWKHorse* Horse, bool bStabled, FName ZoneId, FName PlaceId);

    /** Writes back, then removes the actor. */
    UFUNCTION(BlueprintCallable, Category = "Horses")
    bool StableAndDespawn(ATNWKHorse* Horse, FName ZoneId, FName PlaceId);

    // --- C++ only: records, condition and saving ---

    const FTNWKHorseRecord* FindRecord(FName HorseId) const;

    /** Adds or replaces a record. Fails on an invalid id or when the registry is full. */
    bool SetRecord(const FTNWKHorseRecord& Record);

    /** Behaviour state for behaviour code (US-HOR-02). Never route this to UI, audio, rumble or the light bar. */
    bool GetCondition(FName HorseId, FTNWKHorseCondition& OutCondition) const;
    bool SetCondition(FName HorseId, const FTNWKHorseCondition& Condition);

    /** Captures every live horse, then writes one entity per record. Returns the number written. */
    int32 SaveTo(ITNWKHorseEntityStore& Store);

    /**
     * Replaces every record with the horse entities in Store and refreshes live actors.
     * Non-horse entities are ignored. A record that fails to read is logged and skipped,
     * keeping the registered identity's starting record. Returns the number loaded.
     */
    int32 LoadFrom(const ITNWKHorseEntityStore& Store, TArray<FString>* OutErrors = nullptr);

    /** Drops every record and returns each registered identity to its starting record. */
    void ResetToStartingRecords();

    int32 Num() const { return Records.Num(); }

private:
    void NotifyLiveAppearance(FName HorseId);
    float GetBondFloor(FName HorseId) const;

    UPROPERTY(Transient)
    TMap<FName, FTNWKHorseRecord> Records;

    UPROPERTY(Transient)
    TMap<FName, TObjectPtr<UTNWKHorseIdentity>> Identities;

    TMap<FName, TWeakObjectPtr<ATNWKHorse>> LiveHorses;
};
