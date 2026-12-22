#include "WorldState/TNWKBeatPosition.h"

#include "Misc/StringBuilder.h"

namespace
{
    // Authored positions are held to the exact capitals, so a typo is caught in the editor. Packaged builds don't keep
    // an FName's capitals (P01 can read back as p01), so there they can't be compared.
#if WITH_CASE_PRESERVING_NAME
    constexpr ESearchCase::Type NameCase = ESearchCase::CaseSensitive;
#else
    constexpr ESearchCase::Type NameCase = ESearchCase::IgnoreCase;
#endif
}

bool FTNWKBeatPosition::TryParse(FStringView Text, TConstArrayView<FName> RequiredMissions, FTNWKBeatPosition& OutPosition)
{
    OutPosition = FTNWKBeatPosition();

    const FStringView Trimmed = Text.TrimStartAndEnd();
    if (Trimmed.IsEmpty() || RequiredMissions.IsEmpty())
    {
        return false;
    }

    if (Trimmed.Equals(TEXT("END"), NameCase))
    {
        OutPosition = End(RequiredMissions.Num());
        return true;
    }

    const bool bComplete = Trimmed.EndsWith(TEXT('+'));
    const FStringView MissionId = bComplete ? Trimmed.LeftChop(1) : Trimmed;
    if (MissionId.IsEmpty())
    {
        return false;
    }

    TStringBuilder<64> Candidate;
    for (int32 Index = 0; Index < RequiredMissions.Num(); ++Index)
    {
        Candidate.Reset();
        RequiredMissions[Index].AppendString(Candidate);
        if (MissionId.Equals(Candidate.ToView(), NameCase))
        {
            OutPosition = bComplete ? Complete(Index) : Running(Index);
            return true;
        }
    }
    return false;
}

FString FTNWKBeatPosition::ToString(TConstArrayView<FName> RequiredMissions) const
{
    if (!IsValid())
    {
        return TEXT("<unset>");
    }
    if (!RequiredMissions.IsEmpty() && Ordinal == 2 * RequiredMissions.Num())
    {
        return TEXT("END");
    }
    const int32 Index = GetMissionIndex();
    if (!RequiredMissions.IsValidIndex(Index))
    {
        return FString::Printf(TEXT("#%d"), Ordinal);
    }
    FString Label = RequiredMissions[Index].ToString();
    if (IsMissionComplete())
    {
        Label.AppendChar(TEXT('+'));
    }
    return Label;
}
