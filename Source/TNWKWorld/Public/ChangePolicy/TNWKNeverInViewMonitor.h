#pragma once

#include "CoreMinimal.h"
#include "ChangePolicy/TNWKWorldView.h"
#include "Subsystems/WorldSubsystem.h"
#include "TNWKNeverInViewMonitor.generated.h"

class ULevel;

/** One change the player could have seen (D-WS-04). */
struct FTNWKNeverInViewViolation
{
    double Time = 0.0;
    FName Mission;
    /** The Data Layer, object or mission set. */
    FName Subject;
    FString Actor;
    double DistanceMeters = 0.0;
    FName Policy;
    FVector Camera = FVector::ZeroVector;
};

/**
 * Watches the never-in-view rule independently of the change policy (US-WLD-03): every actor that enters or leaves
 * through a Data Layer, and every change reported to it, is checked against the live cameras. Nothing here runs per
 * frame. Compiled into Development and Test; not created in Shipping.
 *
 * `tnwk.World.NeverInView 1` draws each violation in red. The log goes to Saved/World/NeverInView.csv.
 */
UCLASS()
class TNWKWORLD_API UTNWKNeverInViewMonitor final : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    static UTNWKNeverInViewMonitor* Get(const UWorld* World);

    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    /** Reports a change about to happen. Returns false, and records a violation, if a player could see it. */
    bool ReportChange(FName Subject, const FBox& Bounds, FName Policy);

    TConstArrayView<FTNWKNeverInViewViolation> GetViolations() const { return Violations; }
    void ClearViolations() { Violations.Reset(); }

    /** Time, beat, subject, actor, distance, policy, camera. */
    bool WriteCsv(const FString& Path) const;
    static FString GetDefaultCsvPath();

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    void HandleLevelAdded(ULevel* Level, UWorld* World);
    void HandleLevelRemoving(ULevel* Level, UWorld* World);
    void CheckLevel(const ULevel* Level, FName Policy);
    bool IsWatching() const;
    void Record(FName Subject, const FString& ActorName, const FBox& Bounds, FName Policy, TConstArrayView<FTNWKWorldView> Views);

    TArray<FTNWKNeverInViewViolation> Violations;
    FDelegateHandle AddedHandle;
    FDelegateHandle RemovingHandle;
};
