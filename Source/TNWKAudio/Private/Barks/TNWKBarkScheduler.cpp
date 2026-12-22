// The Names We Keep: unofficial fan concept.
#include "Barks/TNWKBarkScheduler.h"

FTNWKBarkScheduler::FTNWKBarkScheduler(int32 Seed)
    : Random(Seed)
{
    Pending.Reserve(16);
    Nearby.Reserve(32);
}

TArray<FTNWKBarkLine> FTNWKBarkScheduler::BuiltInLines()
{
    TArray<FTNWKBarkLine> Out;
    const auto Line = [&Out](const TCHAR* Speaker, FName Event, const TCHAR* LineId, const TCHAR* After, const TCHAR* Until, bool bOnce)
    {
        FTNWKBarkLine& Each = Out.AddDefaulted_GetRef();
        Each.Speaker = FName(Speaker);
        Each.Event = Event;
        Each.LineId = FName(LineId);
        Each.After = After != nullptr ? FName(After) : NAME_None;
        Each.Until = Until != nullptr ? FName(Until) : NAME_None;
        Each.bOnce = bOnce;
    };
    // Lines from the draft that still make sense outside their scene. There are few: the rest is for the writers.
    Line(TEXT("tom"), TNWKBarkEvents::Greet(), TEXT("p01_tom_0010"), TEXT("P01"), TEXT("C4_03"), false);
    Line(TEXT("tom"), TNWKBarkEvents::Greet(), TEXT("p01_tom_0020"), TEXT("P01"), TEXT("C4_03"), false);
    Line(TEXT("tom"), TNWKBarkEvents::Remark(), TEXT("c2_03_tom_0010"), TEXT("C2_03"), TEXT("C4_03"), false);
    Line(TEXT("rosa"), TNWKBarkEvents::ByTheFire(), TEXT("p01_rosa_0020"), TEXT("P01"), TEXT("C2_05"), false);
    Line(TEXT("nathan"), TNWKBarkEvents::Remark(), TEXT("p02_nathan_0010"), TEXT("P02"), TEXT("C1_02"), true);
    Line(TEXT("nell"), TNWKBarkEvents::AtThePress(), TEXT("c1_04_nell_0060"), TEXT("C1_04"), TEXT("C2_05"), false);
    Line(TEXT("amos"), TNWKBarkEvents::WontFit(), TEXT("p01_amos_0110"), TEXT("P01"), TEXT("C2_05"), false);
    Line(TEXT("amos"), TNWKBarkEvents::DoorComesOff(), TEXT("p01_amos_0050"), TEXT("P01"), nullptr, false);
    return Out;
}

void FTNWKBarkScheduler::SetLines(const TArray<FTNWKBarkLine>& InLines)
{
    Lines = InLines;
    BySpeakerAndEvent.Reset();
    for (int32 Index = 0; Index < Lines.Num(); ++Index)
    {
        BySpeakerAndEvent.FindOrAdd(TPair<FName, FName>(Lines[Index].Speaker, Lines[Index].Event)).Add(Index);
    }
}

void FTNWKBarkScheduler::Request(FName Speaker, FName Event)
{
    if (!BySpeakerAndEvent.Contains(TPair<FName, FName>(Speaker, Event))) { return; }
    for (FPending& Each : Pending)
    {
        if (Each.Speaker == Speaker && Each.Event == Event)
        {
            Each.At = Now;
            return;
        }
    }
    if (Pending.Num() < 16) { Pending.Add({ Speaker, Event, Now }); }
}

void FTNWKBarkScheduler::SetDistance(FName Resident, float DistanceCm, float DeltaSeconds)
{
    FNearby* Found = Nearby.FindByPredicate([Resident](const FNearby& Each) { return Each.Who == Resident; });
    if (Found == nullptr)
    {
        Found = &Nearby.AddDefaulted_GetRef();
        Found->Who = Resident;
        // Whoever starts beside the player has not just been walked up to.
        Found->bNear = DistanceCm < Tuning.GreetWithinCm;
    }
    if (DistanceCm > Tuning.LeftBeyondCm)
    {
        Found->bNear = false;
        Found->QuietFor = 0.f;
        return;
    }
    if (!Found->bNear && DistanceCm < Tuning.GreetWithinCm)
    {
        Found->bNear = true;
        Found->QuietFor = 0.f;
        if (Now - Found->GreetedAt >= Tuning.GreetAgain)
        {
            Found->GreetedAt = Now;
            Request(Resident, TNWKBarkEvents::Greet());
        }
        return;
    }
    if (Found->bNear)
    {
        Found->QuietFor += DeltaSeconds;
        if (Found->QuietFor >= Tuning.RemarkAfter)
        {
            Found->QuietFor = -static_cast<float>(Random.FRandRange(0.f, Tuning.RemarkAfter));
            Request(Resident, TNWKBarkEvents::Remark());
        }
    }
}

void FTNWKBarkScheduler::Forget(FName Resident)
{
    Nearby.RemoveAll([Resident](const FNearby& Each) { return Each.Who == Resident; });
}

int32 FTNWKBarkScheduler::Choose(FName Speaker, FName Event, FAllowed Allowed)
{
    const TArray<int32>* Choices = BySpeakerAndEvent.Find(TPair<FName, FName>(Speaker, Event));
    if (Choices == nullptr) { return INDEX_NONE; }
    int32 Best = INDEX_NONE;
    int32 BestTimes = MAX_int32;
    int32 Ties = 0;
    for (const int32 Index : *Choices)
    {
        const FTNWKBarkLine& Line = Lines[Index];
        const FSaid* Before = Said.Find(Line.LineId);
        if (Before != nullptr && (Line.bOnce || Now - Before->At < Tuning.LineCooldown)) { continue; }
        const int32 Times = Before != nullptr ? Before->Times : 0;
        if (Times > BestTimes || !Allowed(Line)) { continue; }
        // The line heard least; among equals, any.
        Ties = Times < BestTimes ? 1 : Ties + 1;
        BestTimes = Times;
        if (Random.RandRange(1, Ties) == 1) { Best = Index; }
    }
    return Best;
}

void FTNWKBarkScheduler::Tick(float DeltaSeconds, FAllowed Allowed, FPlay Play)
{
    Now += FMath::Max(DeltaSeconds, 0.f);
    for (int32 Index = 0; Index < Pending.Num();)
    {
        const FPending Each = Pending[Index];
        bool bDone = Now - Each.At > Tuning.StaleAfter;
        const double* Spoke = SpokeAt.Find(Each.Speaker);
        if (!bDone && Now - AnyoneAt >= Tuning.AnyoneGap && (Spoke == nullptr || Now - *Spoke >= Tuning.SpeakerGap))
        {
            const int32 Line = Choose(Each.Speaker, Each.Event, Allowed);
            bDone = Line == INDEX_NONE;
            if (!bDone && Play(Lines[Line]))
            {
                bDone = true;
                FSaid& Memory = Said.FindOrAdd(Lines[Line].LineId);
                Memory.At = Now;
                ++Memory.Times;
                SpokeAt.Add(Each.Speaker, Now);
                AnyoneAt = Now;
            }
        }
        if (bDone) { Pending.RemoveAt(Index, 1, EAllowShrinking::No); }
        else { ++Index; }
    }
}

void FTNWKBarkScheduler::WriteMemory(FTNWKTalkMemory& Out) const
{
    Out.Said.Reset(Said.Num());
    for (const TPair<FName, FSaid>& Each : Said)
    {
        FTNWKSaidLine& Line = Out.Said.AddDefaulted_GetRef();
        Line.LineId = Each.Key;
        Line.SecondsAgo = static_cast<float>(Now - Each.Value.At);
        Line.Times = Each.Value.Times;
    }
}

void FTNWKBarkScheduler::ReadMemory(const FTNWKTalkMemory& In)
{
    Said.Reset();
    SpokeAt.Reset();
    Pending.Reset();
    Nearby.Reset();
    AnyoneAt = -1.0e9;
    for (const FTNWKSaidLine& Line : In.Said)
    {
        FSaid& Memory = Said.Add(Line.LineId);
        Memory.At = Now - FMath::Max(Line.SecondsAgo, 0.f);
        Memory.Times = Line.Times;
    }
}
