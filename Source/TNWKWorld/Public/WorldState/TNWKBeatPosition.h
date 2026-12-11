#pragma once

#include "CoreMinimal.h"
#include "TNWKBeatPosition.generated.h"

/**
 * One position on the required-mission story line (US-WLD-02, WORLD_STREAMING_ARCHITECTURE.md §2, "Beat positions").
 *
 * For required mission index i in the bible's order: `M` (running) is 2i, `M+` (complete, before the next required
 * mission starts) is 2i + 1, and `END` is 2N. A span [From, To) contains P when From <= P < To. Companion-arc missions
 * never move the position.
 */
USTRUCT(BlueprintType)
struct TNWKWORLD_API FTNWKBeatPosition
{
    GENERATED_BODY()

    /** 2i while required mission i runs, 2i + 1 once it is complete, 2N at END; INDEX_NONE when unset. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|World")
    int32 Ordinal = INDEX_NONE;

    FTNWKBeatPosition() = default;
    explicit FTNWKBeatPosition(int32 InOrdinal)
        : Ordinal(InOrdinal)
    {
    }

    static FTNWKBeatPosition Running(int32 MissionIndex) { return FTNWKBeatPosition(2 * MissionIndex); }
    static FTNWKBeatPosition Complete(int32 MissionIndex) { return FTNWKBeatPosition(2 * MissionIndex + 1); }
    static FTNWKBeatPosition End(int32 RequiredMissionCount) { return FTNWKBeatPosition(2 * RequiredMissionCount); }

    bool IsValid() const { return Ordinal >= 0; }
    int32 GetMissionIndex() const { return Ordinal >> 1; }
    bool IsMissionComplete() const { return (Ordinal & 1) != 0; }

    /**
     * Parses `C1_04`, `C1_04+` or `END` against the ordered required-mission list. Mission IDs are matched
     * case-sensitively, exactly as the bible writes them. Returns false (and an invalid position) for anything else.
     */
    static bool TryParse(FStringView Text, TConstArrayView<FName> RequiredMissions, FTNWKBeatPosition& OutPosition);

    /** `C1_04`, `C1_04+`, `END`, or `#<ordinal>` when the list does not cover the position. */
    FString ToString(TConstArrayView<FName> RequiredMissions) const;

    friend bool operator==(FTNWKBeatPosition A, FTNWKBeatPosition B) { return A.Ordinal == B.Ordinal; }
    friend bool operator!=(FTNWKBeatPosition A, FTNWKBeatPosition B) { return A.Ordinal != B.Ordinal; }
    friend bool operator<(FTNWKBeatPosition A, FTNWKBeatPosition B) { return A.Ordinal < B.Ordinal; }
    friend bool operator<=(FTNWKBeatPosition A, FTNWKBeatPosition B) { return A.Ordinal <= B.Ordinal; }
    friend bool operator>(FTNWKBeatPosition A, FTNWKBeatPosition B) { return A.Ordinal > B.Ordinal; }
    friend bool operator>=(FTNWKBeatPosition A, FTNWKBeatPosition B) { return A.Ordinal >= B.Ordinal; }
    friend uint32 GetTypeHash(FTNWKBeatPosition Position) { return ::GetTypeHash(Position.Ordinal); }
};

/** The backlog's name for the beat position (US-WLD-02, technical approach). */
using FBeatPosition = FTNWKBeatPosition;
