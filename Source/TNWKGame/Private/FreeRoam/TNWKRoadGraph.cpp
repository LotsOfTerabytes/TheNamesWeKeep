#include "FreeRoam/TNWKRoadGraph.h"

#define LOCTEXT_NAMESPACE "TNWKFreeRoam"

int32 FTNWKRoadGraph::FindNode(FName Id) const
{
    return Nodes.IndexOfByPredicate([Id](const FTNWKRoadNode& Node) { return Node.Id == Id; });
}

int32 FTNWKRoadGraph::AddNode(FName Id, const FText& Name, const FVector2D& Location, bool bLandmark)
{
    int32 Index = FindNode(Id);
    if (Index == INDEX_NONE)
    {
        Index = Nodes.AddDefaulted();
        Roads.AddDefaulted();
    }
    FTNWKRoadNode& Node = Nodes[Index];
    Node.Id = Id;
    Node.Name = Name;
    Node.Location = Location;
    Node.bLandmark = bLandmark;
    return Index;
}

bool FTNWKRoadGraph::AddRoad(FName From, FName To, float CanterMinutes)
{
    const int32 A = FindNode(From);
    const int32 B = FindNode(To);
    if (A == INDEX_NONE || B == INDEX_NONE || A == B || CanterMinutes <= 0.0f)
    {
        return false;
    }
    FTNWKRoadEdge Edge;
    Edge.A = A;
    Edge.B = B;
    Edge.CanterMinutes = CanterMinutes;
    const int32 Index = Edges.Add(Edge);
    Roads[A].Add(Index);
    Roads[B].Add(Index);
    return true;
}

int32 FTNWKRoadGraph::NearestNode(const FVector2D& Location) const
{
    int32 Best = INDEX_NONE;
    double BestSquared = TNumericLimits<double>::Max();
    for (int32 Index = 0; Index < Nodes.Num(); ++Index)
    {
        const double Squared = FVector2D::DistSquared(Nodes[Index].Location, Location);
        if (Squared < BestSquared)
        {
            BestSquared = Squared;
            Best = Index;
        }
    }
    return Best;
}

FTNWKRoute FTNWKRoadGraph::FindRoute(int32 From, int32 To) const
{
    FTNWKRoute Route;
    if (!Nodes.IsValidIndex(From) || !Nodes.IsValidIndex(To))
    {
        return Route;
    }
    // Riding times, not distances, so there is no honest heuristic: plain Dijkstra with a binary heap. It runs only
    // when a map opens or a way is asked, on at most a few thousand nodes.
    TArray<float> Cost;
    TArray<int32> Came;
    Cost.Init(TNumericLimits<float>::Max(), Nodes.Num());
    Came.Init(INDEX_NONE, Nodes.Num());
    using FOpen = TPair<float, int32>;
    const auto Cheaper = [](const FOpen& Left, const FOpen& Right) { return Left.Key < Right.Key; };
    TArray<FOpen> Open;
    Cost[From] = 0.0f;
    Open.HeapPush(FOpen(0.0f, From), Cheaper);
    while (Open.Num() > 0)
    {
        FOpen Here;
        Open.HeapPop(Here, Cheaper);
        if (Here.Value == To)
        {
            break;
        }
        if (Here.Key > Cost[Here.Value])
        {
            continue; // A shorter way was found after this was queued.
        }
        for (const int32 EdgeIndex : Roads[Here.Value])
        {
            const FTNWKRoadEdge& Edge = Edges[EdgeIndex];
            const int32 Other = Edge.A == Here.Value ? Edge.B : Edge.A;
            const float Through = Here.Key + Edge.CanterMinutes;
            if (Through < Cost[Other])
            {
                Cost[Other] = Through;
                Came[Other] = Here.Value;
                Open.HeapPush(FOpen(Through, Other), Cheaper);
            }
        }
    }
    if (From != To && Came[To] == INDEX_NONE)
    {
        return Route;
    }
    for (int32 Step = To; Step != INDEX_NONE; Step = Came[Step])
    {
        Route.Nodes.Insert(Step, 0);
    }
    Route.CanterMinutes = Cost[To];
    return Route;
}

FText FTNWKRoadGraph::CompassWord(const FVector2D& Direction)
{
    if (Direction.IsNearlyZero())
    {
        return LOCTEXT("Here", "here");
    }
    const double Degrees = FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X)); // Clockwise from north (+X) towards east (+Y).
    const int32 Eighth = ((FMath::RoundToInt32(Degrees / 45.0) % 8) + 8) % 8;
    switch (Eighth)
    {
    case 0: return LOCTEXT("North", "north");
    case 1: return LOCTEXT("NorthEast", "north-east");
    case 2: return LOCTEXT("East", "east");
    case 3: return LOCTEXT("SouthEast", "south-east");
    case 4: return LOCTEXT("South", "south");
    case 5: return LOCTEXT("SouthWest", "south-west");
    case 6: return LOCTEXT("West", "west");
    default: return LOCTEXT("NorthWest", "north-west");
    }
}

FText FTNWKRoadGraph::TurnWord(const FVector2D& Arriving, const FVector2D& Leaving)
{
    const double In = FMath::RadiansToDegrees(FMath::Atan2(Arriving.Y, Arriving.X));
    const double Out = FMath::RadiansToDegrees(FMath::Atan2(Leaving.Y, Leaving.X));
    const double Turn = FMath::FindDeltaAngleDegrees(In, Out); // Positive is clockwise: right.
    if (FMath::Abs(Turn) > 150.0) { return LOCTEXT("TurnBackWay", "back the way you came"); }
    if (FMath::Abs(Turn) < 30.0) { return LOCTEXT("StraightOn", "straight on"); }
    return Turn > 0.0 ? LOCTEXT("TurnRight", "right") : LOCTEXT("TurnLeft", "left");
}

FText FTNWKRoadGraph::Describe(const FTNWKRoute& Route, int32 MaxLandmarks) const
{
    if (!Route.IsValid())
    {
        return FText::GetEmpty();
    }
    const FTNWKRoadNode& Goal = Nodes[Route.Nodes.Last()];
    if (Route.Nodes.Num() == 1)
    {
        return FText::Format(LOCTEXT("AlreadyHere", "This is {0}."), Goal.Name);
    }
    const FTNWKRoadNode& Start = Nodes[Route.Nodes[0]];
    FText Past;
    int32 Named = 0;
    for (int32 Index = 1; Index < Route.Nodes.Num() - 1 && Named < MaxLandmarks; ++Index)
    {
        const FTNWKRoadNode& Node = Nodes[Route.Nodes[Index]];
        if (!Node.bLandmark)
        {
            continue;
        }
        Past = Named == 0 ? Node.Name : FText::Format(LOCTEXT("PastThen", "{0}, then {1}"), Past, Node.Name);
        ++Named;
    }
    const FText Way = CompassWord(Nodes[Route.Nodes[1]].Location - Start.Location);
    const FText SetOut = Named > 0
        ? FText::Format(LOCTEXT("SetOutPast", "Take the {0} road, past {1}, to {2}."), Way, Past, Goal.Name)
        : FText::Format(LOCTEXT("SetOutPlain", "Take the {0} road to {1}."), Way, Goal.Name);
    const int32 Minutes = FMath::Max(1, FMath::RoundToInt32(Route.CanterMinutes));
    return FText::Format(LOCTEXT("HowLong", "{0} {1} {1}|plural(one=minute,other=minutes) at a canter."), SetOut, Minutes);
}

FTNWKRoadGraph FTNWKRoadGraph::MakeMercyValley(const FVector2D& Mercy)
{
    FTNWKRoadGraph Graph;
    // The document's drawing: x to the east, y to the south, Mercy at (215, 275). About 4.5 m to a unit.
    const auto At = [&Mercy](double X, double Y) { return Mercy + FVector2D(275.0 - Y, X - 215.0) * 450.0; };
    Graph.AddNode(TEXT("mercy"), LOCTEXT("Mercy", "Mercy"), At(215, 275), true);
    Graph.AddNode(TEXT("water_tower"), LOCTEXT("WaterTower", "the water tower"), At(232, 277), true);
    Graph.AddNode(TEXT("dry_pass"), LOCTEXT("DryPass", "the dry pass"), At(300, 288), true);
    Graph.AddNode(TEXT("black_creek_archive"), LOCTEXT("ArchiveChimney", "the archive chimney at Black Creek"), At(390, 330), true);
    Graph.AddNode(TEXT("sixmile_cut"), LOCTEXT("SixmileCut", "Sixmile Cut"), At(530, 320), true);
    Graph.AddNode(TEXT("riggs_junction"), LOCTEXT("RiggsJunction", "Riggs Junction"), At(840, 262), true);
    Graph.AddNode(TEXT("riggs_station"), LOCTEXT("RiggsStation", "Riggs Station"), At(900, 250), true);
    Graph.AddNode(TEXT("strawberry"), LOCTEXT("Strawberry", "Strawberry"), At(760, 150), true);
    Graph.AddNode(TEXT("sunday_pool"), LOCTEXT("SundayPool", "Sunday Pool"), At(198, 170), true);
    Graph.AddNode(TEXT("hollow_pass"), LOCTEXT("HollowPass", "Hollow Pass"), At(152, 100), true);
    Graph.AddNode(TEXT("lindqvist_claim"), LOCTEXT("Lindqvist", "the Lindqvist claim"), At(300, 200), true);
    Graph.AddNode(TEXT("logging_line"), LOCTEXT("LoggingLine", "the Lark logging line"), At(170, 500), true);
    Graph.AddNode(TEXT("old_spur"), LOCTEXT("OldSpur", "the old spur"), At(200, 300), true);
    Graph.AddNode(TEXT("lark_siding"), LOCTEXT("LarkSiding", "Lark Siding"), At(92, 600), true);

    // Parts add up to the ride times: Riggs Station 8, Sixmile Cut 5, Black Creek 3, Lark Siding 5, Hollow Pass 4, Strawberry 10.
    Graph.AddRoad(TEXT("mercy"), TEXT("water_tower"), 0.2f);
    Graph.AddRoad(TEXT("water_tower"), TEXT("dry_pass"), 1.3f);
    Graph.AddRoad(TEXT("dry_pass"), TEXT("black_creek_archive"), 1.5f);
    Graph.AddRoad(TEXT("black_creek_archive"), TEXT("sixmile_cut"), 2.0f);
    Graph.AddRoad(TEXT("sixmile_cut"), TEXT("riggs_junction"), 2.4f);
    Graph.AddRoad(TEXT("riggs_junction"), TEXT("riggs_station"), 0.6f);
    Graph.AddRoad(TEXT("riggs_station"), TEXT("strawberry"), 2.0f);
    Graph.AddRoad(TEXT("mercy"), TEXT("sunday_pool"), 2.0f);
    Graph.AddRoad(TEXT("sunday_pool"), TEXT("hollow_pass"), 2.0f);
    Graph.AddRoad(TEXT("water_tower"), TEXT("lindqvist_claim"), 1.8f);
    Graph.AddRoad(TEXT("mercy"), TEXT("old_spur"), 0.2f);
    Graph.AddRoad(TEXT("old_spur"), TEXT("logging_line"), 3.0f);
    Graph.AddRoad(TEXT("logging_line"), TEXT("lark_siding"), 1.8f);
    return Graph;
}

bool FTNWKRouteGuide::Update(const FTNWKRoadGraph& Graph, const FVector2D& Player, FText& OutLine)
{
    if (!IsGuiding())
    {
        return false;
    }
    const TArray<FTNWKRoadNode>& All = Graph.GetNodes();
    const FTNWKRoadNode& Coming = All[Route.Nodes[Next]];
    if (FVector2D::DistSquared(Coming.Location, Player) > FMath::Square(SpeakWithin))
    {
        return false;
    }
    if (Next == Route.Nodes.Num() - 1)
    {
        OutLine = FText::Format(LOCTEXT("GuideThere", "That's {0}."), Coming.Name);
    }
    else
    {
        const FVector2D Arriving = Coming.Location - All[Route.Nodes[Next - 1]].Location;
        const FVector2D Leaving = All[Route.Nodes[Next + 1]].Location - Coming.Location;
        OutLine = FText::Format(LOCTEXT("GuideTurn", "At {0}, {1}."), Coming.Name, FTNWKRoadGraph::TurnWord(Arriving, Leaving));
    }
    ++Next;
    return true;
}

#undef LOCTEXT_NAMESPACE
