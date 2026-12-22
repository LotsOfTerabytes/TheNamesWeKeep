#include "Wagon/TNWKWagonLoad.h"

TArray<FTNWKWagonShare> FTNWKConvoyPlan::Make(int32 ReadinessSeats, int32 CargoSlots, int32 Wagons)
{
    TArray<FTNWKWagonShare> Shares;
    Shares.SetNum(FMath::Clamp(Wagons, 1, MaxWagons));
    int32 Left = FMath::Max(0, ReadinessSeats);
    for (FTNWKWagonShare& Share : Shares)
    {
        Share.Seats = FMath::Min(Left, SeatsPerWagon);
        Left -= Share.Seats;
    }
    for (int32 Index = 0; Left > 0; Index = (Index + 1) % Shares.Num())
    {
        const int32 Module = FMath::Min(Left, SeatsPerModule);
        Shares[Index].Seats += Module;
        Left -= Module;
    }
    for (int32 Slot = 0; Slot < CargoSlots; ++Slot)
    {
        ++Shares[Slot % Shares.Num()].CargoSlots;
    }
    return Shares;
}

void FTNWKConvoyLoad::Begin(TConstArrayView<FTNWKWagonShare> InShares, TConstArrayView<FName> InRoster)
{
    Wagons.Reset();
    for (const FTNWKWagonShare& Share : InShares)
    {
        FWagon& Wagon = Wagons.AddDefaulted_GetRef();
        Wagon.Seats.Init(NAME_None, FMath::Max(0, Share.Seats));
        Wagon.CargoSlots = FMath::Max(0, Share.CargoSlots);
    }
    Roster = TArray<FName>(InRoster.GetData(), InRoster.Num());
}

int32 FTNWKConvoyLoad::Board(FName Person, int32 Wagon)
{
    int32 AlreadyOn = 0;
    int32 AlreadyIn = 0;
    if (Person.IsNone() || !Wagons.IsValidIndex(Wagon) || FindSeat(Person, AlreadyOn, AlreadyIn))
    {
        return INDEX_NONE;
    }
    const int32 Seat = Wagons[Wagon].Seats.IndexOfByKey(FName(NAME_None));
    if (Seat != INDEX_NONE)
    {
        Wagons[Wagon].Seats[Seat] = Person;
    }
    return Seat;
}

bool FTNWKConvoyLoad::GetDown(FName Person)
{
    int32 Wagon = 0;
    int32 Seat = 0;
    if (Person.IsNone() || !FindSeat(Person, Wagon, Seat))
    {
        return false;
    }
    Wagons[Wagon].Seats[Seat] = NAME_None;
    return true;
}

bool FTNWKConvoyLoad::FindSeat(FName Person, int32& OutWagon, int32& OutSeat) const
{
    for (int32 Wagon = 0; Wagon < Wagons.Num(); ++Wagon)
    {
        const int32 Seat = Wagons[Wagon].Seats.IndexOfByKey(Person);
        if (Seat != INDEX_NONE)
        {
            OutWagon = Wagon;
            OutSeat = Seat;
            return true;
        }
    }
    return false;
}

bool FTNWKConvoyLoad::IsEveryoneSeated() const
{
    int32 Wagon = 0;
    int32 Seat = 0;
    for (const FName& Person : Roster)
    {
        if (!FindSeat(Person, Wagon, Seat))
        {
            return false;
        }
    }
    return true;
}

bool FTNWKConvoyLoad::LoadCargo(FName Kind, int32 Wagon)
{
    if (Kind.IsNone() || !IsEveryoneSeated() || OpenCargoSlots(Wagon) <= 0)
    {
        return false;
    }
    Wagons[Wagon].Cargo.Add(Kind);
    return true;
}

float FTNWKConvoyLoad::LoadKg(int32 Wagon) const
{
    if (!Wagons.IsValidIndex(Wagon))
    {
        return 0.0f;
    }
    int32 People = 0;
    for (const FName& Person : Wagons[Wagon].Seats)
    {
        People += Person.IsNone() ? 0 : 1;
    }
    return People * PersonKg + Wagons[Wagon].Cargo.Num() * CargoSlotKg;
}

int32 FTNWKConvoyLoad::TotalSeats() const
{
    int32 Total = 0;
    for (const FWagon& Wagon : Wagons)
    {
        Total += Wagon.Seats.Num();
    }
    return Total;
}

int32 FTNWKConvoyLoad::OpenCargoSlots(int32 Wagon) const
{
    return Wagons.IsValidIndex(Wagon) ? FMath::Max(0, Wagons[Wagon].CargoSlots - Wagons[Wagon].Cargo.Num()) : 0;
}
