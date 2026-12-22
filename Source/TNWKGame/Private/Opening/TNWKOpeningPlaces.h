// The Names We Keep: unofficial fan concept. Where the early playable's grey-box sets stand, in centimetres.

#pragma once

#include "CoreMinimal.h"

/** Mercy is the proof map's yard at the origin. The open valley lies round it (TNWKOpeningValley); the other sets stand 3 km off, so none shows from another. */
struct FTNWKOpeningPlaces
{
    // Mercy (TNWKProofMapLayout): the reading room is 8 m x 6 m at (0, 1200), its 86 cm doorway at (0, 900).
    static inline const FVector Doorway = FVector(0, 900, 0);
    static inline const FVector TableStart = FVector(-300, -500, 0);
    static inline const FVector TableAtDoor = FVector(0, 690, 0);
    static inline const FVector TableHome = FVector(-210, 1190, 0);
    static inline const FVector Calendar = FVector(180, 1480, 150);
    static inline const FVector MercyWagon = FVector(-1250, -700, 0);
    static inline const FVector Bedroll = FVector(290, 1330, 0);
    static inline const FVector AmosSeat = FVector(-125, 1190, 0);
    static inline const FVector Fire = FVector(380, 250, 0);
    static inline const FVector FireSeat = FVector(310, 85, 0);
    static inline const FVector StoveAt = FVector(300, 1010, 0);

    // The road to Riggs Station runs along +Y from here.
    static inline const FVector Road = FVector(300000, 0, 0);
    static constexpr double LogY = 17000.0;
    static constexpr double StationY = 31000.0;
    /** The flour at Riggs, from the station: clear of the post counter, on the wagon's side. */
    inline static const FVector FlourAt{540.0, 700.0, 20.0};

    // Black Creek, 1891: a bunkhouse end wall and its east door.
    static inline const FVector Bunkhouse = FVector(-300000, 0, 0);

    // The dry pass: camp at the near end, the coach comes down from the far end.
    static inline const FVector Pass = FVector(300000, 60000, 0);
    static constexpr double AmbushY = 15000.0;
    static constexpr double TreeY = 15600.0;
    static constexpr double CoachStartY = 27000.0;
    static constexpr double CoachGoneY = 11800.0;

    // Chapter One: a cottage by the road at Riggs, one street of Blackwater, and two rooms in it that are places of their own.
    static inline const FVector Cottage = FVector(298650, 29700, 0);
    static inline const FVector CountySeat = FVector(300000, -110000, 0);
    static inline const FVector PikeRoom = FVector(300000, -52000, 0);
    static inline const FVector DaneRoom = FVector(300000, -46000, 0); // On the road's own line, where no grass grows.
    /** Where Nell chalked it out; the type case stands by the north wall. */
    static inline const FVector Press = FVector(0, 1300, 0);
    static inline const FVector TypeCase = FVector(-30, 1448, 0);
    /** A dead wagon by the rusted spur, good for parts. */
    static inline const FVector OldWagon = FVector(-2560, 820, 0);
    /** Bea's table, carried out for company. */
    static inline const FVector YardTable = FVector(-60, 330, 0);
    /** A word apart, by the corner of the reading room. The draft has it at the water tower: too long a walk for a short talk. */
    static inline const FVector Apart = FVector(650, 640, 0);
};
