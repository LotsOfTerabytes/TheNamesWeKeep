// The Names We Keep: unofficial fan concept. Free roam (US-GPL-08): the valley's roads, and directions a person could give.
// World +X is north and +Y is east (the Atmosphere Director's convention). No engine objects, so it runs in any test.

#pragma once

#include "CoreMinimal.h"

struct TNWKGAME_API FTNWKRoadNode
{
    FName Id;
    /** As it reads in a sentence: "Riggs Station", "the water tower". */
    FText Name;
    FVector2D Location = FVector2D::ZeroVector;
    /** Something to steer by. */
    bool bLandmark = false;
};

struct TNWKGAME_API FTNWKRoadEdge
{
    int32 A = INDEX_NONE;
    int32 B = INDEX_NONE;
    /** Minutes at a steady canter (MAP_DESIGN.html, ride-time targets). */
    float CanterMinutes = 0.0f;
};

struct TNWKGAME_API FTNWKRoute
{
    TArray<int32> Nodes;
    float CanterMinutes = 0.0f;

    bool IsValid() const { return Nodes.Num() > 0; }
};

class TNWKGAME_API FTNWKRoadGraph
{
public:
    /** Returns the node's index. An ID already there is updated. */
    int32 AddNode(FName Id, const FText& Name, const FVector2D& Location, bool bLandmark = false);
    bool AddRoad(FName From, FName To, float CanterMinutes);

    int32 FindNode(FName Id) const;
    int32 NearestNode(const FVector2D& Location) const;
    const TArray<FTNWKRoadNode>& GetNodes() const { return Nodes; }
    int32 NumRoads() const { return Edges.Num(); }

    /** Shortest by riding time. A route from a node to itself is that one node. */
    FTNWKRoute FindRoute(int32 From, int32 To) const;

    /**
     * Two or three sentences: which way to set out, the landmarks passed, how long. Never a bearing in degrees.
     * Names every landmark on the way, up to MaxLandmarks, so a route with two names at least two.
     */
    FText Describe(const FTNWKRoute& Route, int32 MaxLandmarks = 3) const;

    /** "north", "north-east" ... for a direction on the ground. */
    static FText CompassWord(const FVector2D& Direction);
    /** At a junction: "straight on", "left", "right" or "back the way you came". */
    static FText TurnWord(const FVector2D& Arriving, const FVector2D& Leaving);

    /**
     * Mercy Valley as MAP_DESIGN.html draws it: Mercy, the roads to Riggs Station, Lark Siding, Hollow Pass and the
     * Lindqvist claim, and what stands beside them. Ride times are the document's; positions are its schematic,
     * scaled, so only their directions matter.
     */
    static FTNWKRoadGraph MakeMercyValley(const FVector2D& Mercy = FVector2D::ZeroVector);

private:
    TArray<FTNWKRoadNode> Nodes;
    TArray<FTNWKRoadEdge> Edges;
    /** Edge indices by node. */
    TArray<TArray<int32>> Roads;
};

/** A riding companion's directions: the next turn once, as each junction comes near. Never a line on the ground. */
class TNWKGAME_API FTNWKRouteGuide
{
public:
    /** US-GPL-08 criterion 5: within 60 m of each junction, at most once per junction. */
    static constexpr double SpeakWithin = 6000.0;

    void Begin(const FTNWKRoute& InRoute) { Route = InRoute; Next = 1; }
    void Stop() { Route = FTNWKRoute(); Next = 0; }
    bool IsGuiding() const { return Route.Nodes.IsValidIndex(Next); }

    /** True when there is something to say now. */
    bool Update(const FTNWKRoadGraph& Graph, const FVector2D& Player, FText& OutLine);

private:
    FTNWKRoute Route;
    int32 Next = 0;
};
