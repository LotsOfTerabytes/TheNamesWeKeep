#pragma once

// Who rides and what goes (HRS-07, C5_02): people before furniture. Pure logic, tested by TNWK.Wagons.Loadout.
//
// The numbers come from the story state and are never worked out here: seats are world-state's `readiness.seats`, cargo
// slots its `c5_02.cargo_slots`. Mercy's slate shows the same numbers in chalk; nothing on a wagon ever does (D-CH-10).

#include "CoreMinimal.h"

/** One wagon's share of the convoy. */
struct TNWKHORSES_API FTNWKWagonShare
{
    int32 Seats = 0;
    int32 CargoSlots = 0;
};

struct TNWKHORSES_API FTNWKConvoyPlan
{
    /** Six on the bench and the bed of a freight wagon; a bench module seats four more. */
    static constexpr int32 SeatsPerWagon = 6;
    static constexpr int32 SeatsPerModule = 4;
    static constexpr int32 MaxWagons = 6;

    /**
     * Shares seats and cargo out. The first wagons take six seats each, then a module of four goes on each wagon in
     * turn. The shares always add up to exactly what was asked, however many wagons there are.
     */
    static TArray<FTNWKWagonShare> Make(int32 ReadinessSeats, int32 CargoSlots, int32 Wagons);
};

/** What is aboard one convoy. Owned by the mission (US-GPL-01); each wagon reads its own weight from it. */
struct TNWKHORSES_API FTNWKConvoyLoad
{
    static constexpr float PersonKg = 70.0f;
    static constexpr float CargoSlotKg = 220.0f;

    /** Roster: everyone who has to go, by person id. */
    void Begin(TConstArrayView<FTNWKWagonShare> InShares, TConstArrayView<FName> InRoster);

    /** Seats someone on a wagon. Returns the seat, or INDEX_NONE if it is full or they are aboard already. */
    int32 Board(FName Person, int32 Wagon);
    bool GetDown(FName Person);
    bool FindSeat(FName Person, int32& OutWagon, int32& OutSeat) const;

    /** True once nobody on the roster is left standing. */
    bool IsEveryoneSeated() const;

    /** Cargo goes on only when everyone is seated. Returns false before that, or when the wagon's slots are full. */
    bool LoadCargo(FName Kind, int32 Wagon);

    float LoadKg(int32 Wagon) const;
    int32 TotalSeats() const;
    int32 OpenCargoSlots(int32 Wagon) const;

private:
    struct FWagon
    {
        TArray<FName> Seats;
        TArray<FName> Cargo;
        int32 CargoSlots = 0;
    };

    TArray<FWagon> Wagons;
    TArray<FName> Roster;
};
