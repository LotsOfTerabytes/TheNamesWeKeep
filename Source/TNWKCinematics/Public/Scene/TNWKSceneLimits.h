// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01).
// Fixed limits of the Scene API. Plain constants, kept out of reflected headers.

#pragma once

#include "CoreMinimal.h"

namespace TNWKScene
{
    /** Largest cast a scene may bind (US-CIN-01 capacity headroom: about 10 planned, 16 supported). */
    inline constexpr int32 MaxCast = 16;

    /** Line gates a scene may carry (US-CIN-01 capacity headroom). */
    inline constexpr int32 MaxLineGates = 1000;

    /** Longest a scene holds cover waiting for layer swaps (WORLD_STREAMING_ARCHITECTURE change policy). */
    inline constexpr double MaxCoverSeconds = 1.5;

    /** Longest a scene waits in play for its prestream before starting anyway (US-CIN-02 AC 6). */
    inline constexpr double MaxPrestreamWaitSeconds = 3.0;

    /** Camera blend bounds for handoffs between play and scene (CIN-02). */
    inline constexpr double MinHandoffBlendSeconds = 0.5;
    inline constexpr double MaxHandoffBlendSeconds = 1.5;

    /** Role name that binds the controlled pawn (Amos or Nell, whoever the player is). */
    inline const FName PlayerRole(TEXT("Player"));

    /** Actor tag prefix that marks a live character's role for the fallback cast source: `Cast.Amos`. */
    inline constexpr const TCHAR* CastTagPrefix = TEXT("Cast.");
}
