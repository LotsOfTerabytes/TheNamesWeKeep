#include "Player/TNWKPlayableCharacterDefinition.h"

float UTNWKPlayableCharacterDefinition::GetSpeedForGait(ETNWKMoveGait Gait) const
{
    switch (Gait)
    {
    case ETNWKMoveGait::Walk:
        return WalkSpeed;
    case ETNWKMoveGait::Jog:
        return JogSpeed;
    case ETNWKMoveGait::Run:
        return RunSpeed;
    default:
        return 0.0f;
    }
}
