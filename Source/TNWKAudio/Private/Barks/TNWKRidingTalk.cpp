// The Names We Keep: unofficial fan concept.
#include "Barks/TNWKRidingTalk.h"

FTNWKRidingTalk::EAsk FTNWKRidingTalk::Tick(float DeltaSeconds, const FTNWKRideState& Ride, bool bTalking)
{
    const float Fastest = FMath::Max(Ride.SpeedA, Ride.SpeedB);
    if (bTalking)
    {
        SinceTalk = 0.f;
        Together = 0.f;
        const bool bWantHold = Ride.bNeedsAttention || Fastest > (bHeld ? SlowEnough : TooFast);
        Wanting = bWantHold != bHeld ? Wanting + DeltaSeconds : 0.f;
        // Something ahead stops the talk at once; speed has to last.
        if (Wanting >= SettleSeconds || (bWantHold && !bHeld && Ride.bNeedsAttention))
        {
            bHeld = bWantHold;
            Wanting = 0.f;
            return bHeld ? EAsk::Hold : EAsk::GoOn;
        }
        return EAsk::Nothing;
    }

    bHeld = false;
    Wanting = 0.f;
    SinceTalk += DeltaSeconds;
    const bool bSideBySide = Ride.DistanceCm <= TalkWithinCm && Ride.SpeedA > 0.6f && Fastest < SlowEnough && !Ride.bNeedsAttention;
    Together = bSideBySide ? Together + DeltaSeconds : 0.f;
    return Together >= SideBySideSeconds && SinceTalk >= BetweenTalks ? EAsk::Begin : EAsk::Nothing;
}

void FTNWKRidingTalk::Reset()
{
    Together = 0.f;
    SinceTalk = BetweenTalks;
    Wanting = 0.f;
    bHeld = false;
}

TArray<FTNWKRideTalk> FTNWKRidingTalk::BuiltInTalks()
{
    TArray<FTNWKRideTalk> Out;
    {
        FTNWKRideTalk& Talk = Out.AddDefaulted_GetRef();
        Talk.TalkId = FName(TEXT("ride_p02_freight"));
        Talk.RiderA = FName(TEXT("amos"));
        Talk.RiderB = FName(TEXT("rosa"));
        Talk.Mission = FName(TEXT("P02"));
        Talk.Lines = { FName(TEXT("p02_rosa_0010")), FName(TEXT("p02_amos_0010")), FName(TEXT("p02_rosa_0020")), FName(TEXT("p02_amos_0020")), FName(TEXT("p02_rosa_0030")) };
    }
    {
        FTNWKRideTalk& Talk = Out.AddDefaulted_GetRef();
        Talk.TalkId = FName(TEXT("ride_c3_01_did_you_know"));
        Talk.RiderA = FName(TEXT("nell"));
        Talk.RiderB = FName(TEXT("rosa"));
        Talk.Mission = FName(TEXT("C3_01"));
        Talk.Lines = { FName(TEXT("c3_01_rosa_0010")), FName(TEXT("c3_01_nell_0010")), FName(TEXT("c3_01_rosa_0020")), FName(TEXT("c3_01_nell_0020")),
            FName(TEXT("c3_01_rosa_0030")), FName(TEXT("c3_01_nell_0030")), FName(TEXT("c3_01_rosa_0040")), FName(TEXT("c3_01_nell_0040")) };
    }
    return Out;
}

const FTNWKRideTalk* FTNWKRidingTalk::Choose(const TArray<FTNWKRideTalk>& Talks, const FTNWKRideState& Ride, FName Mission,
    const TArray<FName>& Heard, TFunctionRef<bool(FName)> IsMissionComplete, TFunctionRef<bool(FName)> HasLine)
{
    for (const FTNWKRideTalk& Talk : Talks)
    {
        const bool bThesePeople = (Talk.RiderA == Ride.RiderA && Talk.RiderB == Ride.RiderB) || (Talk.RiderA == Ride.RiderB && Talk.RiderB == Ride.RiderA);
        if (!bThesePeople || Talk.Lines.Num() == 0 || Heard.Contains(Talk.TalkId)) { continue; }
        if (!Talk.Mission.IsNone() && Talk.Mission != Mission) { continue; }
        if (!Talk.After.IsNone() && !IsMissionComplete(Talk.After)) { continue; }
        if (!Talk.Until.IsNone() && IsMissionComplete(Talk.Until)) { continue; }
        if (!HasLine(Talk.Lines[0])) { continue; }
        return &Talk;
    }
    return nullptr;
}

TSharedRef<FTNWKConversationDefinition> FTNWKRidingTalk::MakeDefinition(const FTNWKRideTalk& Talk, TFunctionRef<bool(FName)> HasLine)
{
    const TSharedRef<FTNWKConversationDefinition> Out = MakeShared<FTNWKConversationDefinition>();
    Out->ConversationId = Talk.TalkId;
    Out->MissionId = Talk.Mission;
    Out->ConversationType = FName(TEXT("Riding"));
    Out->Priority = ETNWKPriorityClass::Companion;
    Out->Participants = { Talk.RiderA, Talk.RiderB };
    Out->RangeCm = TalkWithinCm;
    Out->RangeHysteresisCm = HysteresisCm;
    Out->LineGapSeconds = 0.45f; // Riders leave room for the horses.
    for (const FName Line : Talk.Lines) { Out->Beats.AddDefaulted_GetRef().Lines.Add(Line); }
    for (const FName Rider : Out->Participants)
    {
        FTNWKBridgePool Pool;
        Pool.Speaker = Rider;
        for (int32 Index = 1; Index <= 8; ++Index)
        {
            const FName Bridge(*FString::Printf(TEXT("%s_%s_bridge_%02d"), *Talk.TalkId.ToString().ToLower(), *Rider.ToString().ToLower(), Index));
            if (HasLine(Bridge)) { Pool.Lines.Add(Bridge); }
        }
        if (Pool.Lines.Num() > 0) { Out->BridgePools.Add(MoveTemp(Pool)); }
    }
    return Out;
}
