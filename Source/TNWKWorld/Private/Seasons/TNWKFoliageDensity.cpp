#include "Seasons/TNWKFoliageDensity.h"

#include "Hash/xxhash.h"
#include "TNWKPlatformTypes.h"

uint64 TNWKFoliageDensity::HashInstance(const FVector& Location, FName Species)
{
    // The name's own hash differs between sessions, so hash its text, in one case: packaged builds lose capitals.
    const FTCHARToUTF8 Name(*Species.ToString().ToLower());
    const int64 Key[4] = {
        FMath::RoundToInt64(Location.X),
        FMath::RoundToInt64(Location.Y),
        FMath::RoundToInt64(Location.Z),
        static_cast<int64>(FXxHash64::HashBuffer(Name.Get(), static_cast<uint64>(Name.Length())).Hash) };
    return FXxHash64::HashBuffer(Key, sizeof(Key)).Hash;
}

float TNWKFoliageDensity::GetDensity(ETNWKPreset Preset)
{
    switch (Preset)
    {
    case ETNWKPreset::Lowest: return 0.4f;
    case ETNWKPreset::Laptop: return 0.6f;
    default: return 1.0f;
    }
}

void TNWKFoliageDensity::SortByHash(TArray<FTransform>& Instances, FName Species)
{
    TArray<TPair<uint64, FTransform>> Keyed;
    Keyed.Reserve(Instances.Num());
    for (const FTransform& Instance : Instances)
    {
        Keyed.Emplace(HashInstance(Instance.GetLocation(), Species), Instance);
    }
    Keyed.Sort([](const TPair<uint64, FTransform>& A, const TPair<uint64, FTransform>& B)
    {
        if (A.Key != B.Key)
        {
            return A.Key < B.Key;
        }
        const FVector PointA = A.Value.GetLocation();
        const FVector PointB = B.Value.GetLocation();
        return PointA.X != PointB.X ? PointA.X < PointB.X : PointA.Y != PointB.Y ? PointA.Y < PointB.Y : PointA.Z < PointB.Z;
    });
    for (int32 Index = 0; Index < Keyed.Num(); ++Index)
    {
        Instances[Index] = Keyed[Index].Value;
    }
}

int32 TNWKFoliageDensity::GetKeptCount(int32 Total, ETNWKPreset Preset)
{
    return FMath::Clamp(FMath::RoundToInt32(static_cast<double>(Total) * GetDensity(Preset)), 0, FMath::Max(Total, 0));
}
