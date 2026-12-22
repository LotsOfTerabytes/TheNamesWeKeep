// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-04 Valley wildlife: the whole simulation, without an actor or a world.
//
// Give it species, areas and exclusions, call Step once a frame with what the animals can notice, then draw
// GetAgents() and read GetEvents(). The same seed, inputs and time steps always give the same animals.
// Step does not allocate once the arrays are at capacity.
//
// Rules it keeps whatever the data says:
//   - nothing appears or disappears where the camera could see it (D-WS-04);
//   - nothing enters an exclusion;
//   - predators never go for a person or a horse: near one they turn and leave.

#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Wildlife/TNWKWildlifeTypes.h"

/** Where the ground is. The world subsystem traces; tests use a plane. */
class TNWKAI_API ITNWKWildlifeGround
{
public:
    virtual ~ITNWKWildlifeGround() = default;

    /** Standable ground near At, searched from Up above it to Down below. False for none, a wall or a steep face. */
    virtual bool FindGround(const FVector& At, double Up, double Down, FVector& OutGround) const = 0;
};

class TNWKAI_API FTNWKWildlifeSimulation
{
public:
    static constexpr int32 MaxSpecies = 24;
    static constexpr int32 GroupCapacity = 64;
    static constexpr int32 AgentCapacity = 400;
    static constexpr double GunshotRadius = 15000.0;
    static constexpr double HorseFearRadius = 3000.0;
    static constexpr double CombatQuietRadius = 15000.0;
    /** Two real minutes: one game hour. */
    static constexpr float KillMemorySeconds = 120.0f;

    FTNWKWildlifeSimulation();

    // ---- setup ----
    void SetSpecies(TConstArrayView<FTNWKWildlifeSpecies> InSpecies);
    void SetSettings(const FTNWKWildlifeSettings& InSettings);
    void SetGround(const ITNWKWildlifeGround* InGround) { Ground = InGround; }
    int32 AddArea(const FTNWKWildlifeArea& Area);
    /** Also removes ducks and fish, whose water has gone. */
    void ClearAreas();

    /** Replaces the exclusion with the same ID. Animals inside are gone at once: call it under cover or out of view. */
    void SetExclusion(const FTNWKWildlifeExclusion& Exclusion);
    bool RemoveExclusion(FName Id);
    bool IsExcluded(const FVector& Point, double HeightAboveGround = 0.0, double Margin = 0.0) const;

    // ---- running ----
    void Step(float DeltaSeconds, const FTNWKWildlifeContext& Context);
    /** Under cover (a load, a cut, a teleport): clears everything and fills the country round the player again. */
    void Refill(const FTNWKWildlifeContext& Context);
    void Clear();
    /** Heard by the animals at the next Step. */
    void ReportNoise(ETNWKWildlifeNoise Kind, const FVector& Location);

    /** Puts a group at a place regardless of the table (a scene that asks for deer). INDEX_NONE if full or excluded. */
    int32 AddGroup(int32 SpeciesIndex, const FVector& Location, int32 Count, ETNWKSeason Season = ETNWKSeason::Spring);

    // ---- hunting (US-GPL-17) ----
    /** The first living animal a line from Start to End passes through; INDEX_NONE if none. */
    int32 FindOnLine(const FVector& Start, const FVector& End) const;
    /** One clean fall, no struggle (D-CH-13). False if it is not alive. */
    bool Down(int32 AgentId);
    const TArray<FTNWKWildlifeKill>& GetKills() const { return Kills; }
    void RestoreKills(TConstArrayView<FTNWKWildlifeKill> InKills);

    // ---- reading ----
    const TArray<FTNWKWildlifeAgent>& GetAgents() const { return Agents; }
    const TArray<FTNWKWildlifeGroup>& GetGroups() const { return Groups; }
    const TArray<FTNWKWildlifeSpecies>& GetSpecies() const { return Species; }
    const FTNWKWildlifeSettings& GetSettings() const { return Settings; }
    /** What happened in the last Step. */
    const TArray<FTNWKWildlifeEvent>& GetEvents() const { return Events; }
    int32 GetGroupCount() const;
    int32 FindSpecies(FName SpeciesId) const;
    /** The same for the same history; for the determinism test. */
    uint32 Hash() const;
    SIZE_T GetAllocatedBytes() const;

private:
    struct FNoise
    {
        ETNWKWildlifeNoise Kind = ETNWKWildlifeNoise::Gunshot;
        FVector Location = FVector::ZeroVector;
    };

    void MeasureGroups(const FTNWKWildlifeContext& Context);
    void AssignTiers(const FTNWKWildlifeContext& Context);
    void HearNoises();
    void Think(int32 GroupIndex, float Elapsed, const FTNWKWildlifeContext& Context);
    void ThinkOnFoot(int32 GroupIndex, float Elapsed, double AlertAt, double FleeAt, double PlayerSpeed, const FTNWKWildlifeContext& Context);
    void ThinkInFlight(int32 GroupIndex, double FleeAt, const FTNWKWildlifeContext& Context);
    bool NoticePredators(int32 GroupIndex);
    void ChooseNext(int32 GroupIndex, const FTNWKWildlifeContext& Context);
    void MoveFlock(FTNWKWildlifeGroup& Group, float DeltaSeconds);

    void UpdateAgent(FTNWKWildlifeAgent& Agent, float DeltaSeconds);
    void MoveOnGround(FTNWKWildlifeAgent& Agent, const FTNWKWildlifeGroup& Group, const FTNWKWildlifeSpecies& Row, float DeltaSeconds);
    void MoveInAir(FTNWKWildlifeAgent& Agent, const FTNWKWildlifeGroup& Group, const FTNWKWildlifeSpecies& Row, float DeltaSeconds);
    void MoveInWater(FTNWKWildlifeAgent& Agent, const FTNWKWildlifeGroup& Group, const FTNWKWildlifeSpecies& Row, float DeltaSeconds);
    void ProbeGround(FTNWKWildlifeAgent& Agent, float DeltaSeconds);
    FVector Separate(const FTNWKWildlifeAgent& Agent, double Distance) const;
    FVector Constrain(const FVector& From, const FVector& To, double HeightAboveGround, bool bKeepsDry) const;

    void SetGroupState(int32 GroupIndex, ETNWKWildlifeState State, float For, float MaxDelay);
    void Frighten(int32 GroupIndex, const FVector& Threat);
    void TakeOff(int32 GroupIndex, const FVector& Threat);
    float ChooseFleeYaw(const FVector& From, const FVector& Threat, double Distance);
    bool ChoosePatch(const FVector& From, double MinDistance, double MaxDistance, const FVector& AwayFrom, FVector& OutPatch);
    bool ChooseLanding(FTNWKWildlifeGroup& Group, const FTNWKWildlifeSpecies& Row, double FleeAt, const FTNWKWildlifeContext& Context);

    void RemoveFarGroups(const FTNWKWildlifeContext& Context);
    void RemoveGroup(int32 GroupIndex);
    void TrySpawn(const FTNWKWildlifeContext& Context, bool bUnderCover);
    int32 ChooseSpecies(const FTNWKWildlifeContext& Context);
    bool ChooseSpawnPoint(int32 SpeciesIndex, const FTNWKWildlifeContext& Context, bool bUnderCover, FVector& OutPoint, int32& OutArea);
    bool IsUnseen(const FTNWKWildlifeContext& Context, const FTNWKWildlifeSpecies& Row, const FVector& Point, double Spread) const;
    bool LivesAt(const FTNWKWildlifeSpecies& Row, const FVector& Point) const;
    void AddEvent(ETNWKWildlifeEventKind Kind, const FTNWKWildlifeGroup& Group, const FVector& Location);
    float Rand(float Min, float Max) { return Random.FRandRange(Min, Max); }

    const ITNWKWildlifeGround* Ground = nullptr;
    FTNWKWildlifeSettings Settings;
    TArray<FTNWKWildlifeSpecies> Species;
    TArray<FTNWKWildlifeArea> Areas;
    TArray<FTNWKWildlifeExclusion> Exclusions;
    TArray<FTNWKWildlifeAgent> Agents;
    TArray<FTNWKWildlifeGroup> Groups;
    TArray<FTNWKWildlifeEvent> Events;
    TArray<FTNWKWildlifeKill> Kills;
    TArray<FNoise> Noises;
    FRandomStream Random;
    float SpawnIn = 0.0f;
    float TierIn = 0.0f;
    int32 ProbesLeft = 0;
    int32 NextId = 1;
    int32 NextSerial = 1;
};
