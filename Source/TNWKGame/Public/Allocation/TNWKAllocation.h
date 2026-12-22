// The Names We Keep: unofficial fan concept. Physical allocation (US-GPL-03): the story's money and cargo choices, made by hand.
//
// A surface has things on it (a bundle of named envelopes, piles of goods) and places to put them (a satchel, a
// saddlebag, a wagon bed). Everything can be taken back until it is committed; the commit is one write, once.
//
// Fairness is built in, not checked for later: a surface has one look, one sound and one hold for all its places,
// so no option can be dressed as the good one. Nothing here counts or shows what a choice is worth.
// People are never things: a person cannot be put on a surface, and nothing can be loaded until everyone has a seat.
//
// FTNWKAllocation is the model. FTNWKAllocationHand moves things over it. Neither needs a world.

#pragma once

#include "CoreMinimal.h"
#include "Script/TNWKMissionTypes.h"
#include "WorldState/StoryContent.h"

class UGameInstance;

struct TNWKGAME_API FTNWKAllocationItem
{
    FName Id;
    /** "M. Dorsey". */
    FText Label;
    /** "Fourteen days. Eleven dollars twenty." Read by taking it up. */
    FText Detail;
    /** Things that move only together: the record holds one value for all of them. */
    FName Bundle;
    /** Lies there and stays there: the company cash. */
    bool bFixed = false;
    /** Where it starts, on the surface's plane (cm). */
    FVector2D Home = FVector2D::ZeroVector;
};

struct TNWKGAME_API FTNWKAllocationPlace
{
    FName Id;
    /** "Put in the satchel". */
    FText Verb;
    /** What putting everything here means in missions.json: "returned". Unused by lists and fund entries. */
    FString Option;
    FVector2D Centre = FVector2D::ZeroVector;
    float Radius = 18.0f;
};

enum class ETNWKAllocationWrite : uint8
{
    /** One place takes everything, and its Option is the choice. */
    WholeLot,
    /** Whatever is loaded, up to Capacity, is the choice: a list of item IDs. */
    Load,
    /** An amount moved by hand in free roam: one fund entry. */
    Fund
};

struct TNWKGAME_API FTNWKAllocationSpec
{
    static constexpr int32 MaxItems = 64;
    static constexpr int32 MaxPlaces = 8;

    FName Id;
    ETNWKAllocationWrite Write = ETNWKAllocationWrite::WholeLot;
    /** The choice's flag: c1_01.wage_packets. */
    FName Flag;
    /** Load: how many fit (c5_02.cargo_slots). */
    int32 Capacity = 1;
    FStoryFundSpec Fund;
    TArray<FTNWKAllocationItem> Items;
    TArray<FTNWKAllocationPlace> Places;

    // One of each for the whole surface, whatever is chosen.
    FText CommitVerb;
    FName TakeSound = TEXT("paper");
    FName PutSound = TEXT("paper");
    FName CommitSound = TEXT("tie");

    /** What is wrong with it, in words: unknown words, a person among the things, a verb that judges or counts. */
    TArray<FString> FindProblems() const;
    /** False for verbs that praise, blame, count or price an option. */
    static bool IsNeutralVerb(const FString& Verb);
};

struct TNWKGAME_API FTNWKAllocationResult
{
    ETNWKAllocationWrite Write = ETNWKAllocationWrite::WholeLot;
    FName Flag;
    FTNWKChoiceValue Value;
    FStoryFundSpec Fund;
};

/** Returns whether it was written. */
using FTNWKAllocationWriter = TFunction<bool(const FTNWKAllocationResult&)>;

class TNWKGAME_API FTNWKAllocation
{
public:
    /** Refuses a spec with problems. */
    bool Configure(const FTNWKAllocationSpec& InSpec, TArray<FString>* OutProblems = nullptr);
    const FTNWKAllocationSpec& GetSpec() const { return Spec; }

    /** C5_02: people first. Seats short of people are added, never the other way about. */
    void SetPeople(int32 People, int32 SeatsFound);
    void SeatOne();
    bool IsEveryoneSeated() const { return Seated >= PeopleToSeat; }
    int32 GetSeats() const { return Seats; }

    /** Takes one up to read. It has to go back before anything else moves. */
    bool Read(FName Item);
    void PutBack() { Reading = NAME_None; }
    FName GetReading() const { return Reading; }

    bool CanTake(FName Item) const;
    /** Puts an item, with its bundle, in a place. */
    bool Put(FName Item, FName Place);
    /** Takes back the last thing put down. */
    bool Undo();
    bool CanUndo() const { return !bCommitted && Done.Num() > 0; }

    /** The place an item is in, or None on the surface. */
    FName PlaceOf(FName Item) const;
    int32 NumIn(FName Place) const;
    bool IsFull() const;

    bool CanCommit() const;
    /** What a commit would write. */
    FTNWKAllocationResult MakeResult() const;
    /** Writes once. A refused write leaves everything as it was, to try again; a second commit does nothing. */
    bool Commit(const FTNWKAllocationWriter& Writer);
    bool IsCommitted() const { return bCommitted; }
    /** A checkpoint restart: everything back where it started. */
    void Restart();

    /** Choices through UTNWKMissionDirector::CommitChoice, fund entries through the story journal. */
    static FTNWKAllocationWriter MakeGameWriter(UGameInstance* Game);

private:
    struct FStepDone
    {
        TArray<int32> Moved;
        TArray<FName> From;
    };

    int32 FindItem(FName Item) const;
    void Group(int32 Index, TArray<int32>& Out) const;

    FTNWKAllocationSpec Spec;
    /** Beside Spec.Items. */
    TArray<FName> Where;
    TArray<FStepDone> Done;
    FName Reading;
    int32 PeopleToSeat = 0;
    int32 Seats = 0;
    int32 Seated = 0;
    bool bCommitted = false;
};

struct TNWKGAME_API FTNWKAllocationHandInput
{
    float DeltaSeconds = 0.0f;
    /** Where the hand is over the surface (cm), or unset when looking elsewhere. */
    TOptional<FVector2D> Hand;
    bool bPrimaryPressed = false;
    bool bPrimaryDown = false;
    bool bReadPressed = false;
    bool bBackPressed = false;
};

/** One hand over a surface: take, carry, put down, tie. Holds follow the player's length or toggle (INT-12). */
class TNWKGAME_API FTNWKAllocationHand
{
public:
    static constexpr double ReachCm = 9.0;

    float HoldSeconds = 0.8f;
    bool bToggleHolds = false;

    enum class EHappened : uint8
    {
        Nothing,
        Took,
        PutDown,
        /** Let go over nothing: it goes back where it was. */
        Dropped,
        Read,
        Undone,
        Committed
    };

    EHappened Step(FTNWKAllocation& Surface, const FTNWKAllocationHandInput& Input, const FTNWKAllocationWriter& Writer);
    void LetGo() { Holding = NAME_None; CommitSeconds = 0.0f; bTying = false; }

    FName GetHolding() const { return Holding; }
    FName GetOverItem() const { return OverItem; }
    FName GetOverPlace() const { return OverPlace; }
    float GetCommitProgress() const { return FMath::Clamp(CommitSeconds / FMath::Max(HoldSeconds, 0.1f), 0.0f, 1.0f); }

    /** Where the hand is on a plane, from a look ray. Unset when it points away, or misses by more than Reach. */
    static TOptional<FVector2D> OnPlane(const FVector& RayOrigin, const FVector& RayDirection, const FTransform& Surface, double Reach);

private:
    FName Holding;
    FName OverItem;
    FName OverPlace;
    float CommitSeconds = 0.0f;
    bool bTying = false;
};

namespace TNWKAllocationKit
{
    /** C1_01, stage allocate: the named wage packets, the satchel and the saddlebag, and the company cash lying by. */
    TNWKGAME_API FTNWKAllocationSpec WagePackets();
    /** C5_02, stage cargo: three piles and the wagon, once everyone is seated. Slots is c5_02.cargo_slots. */
    TNWKGAME_API FTNWKAllocationSpec Cargo(int32 Slots);
    /** Free roam: money put into the jar or taken for supplies. Kind is one of tracks.json's. */
    TNWKGAME_API FTNWKAllocationSpec FundEntry(FName Kind, int32 Dollars, bool bLegitimate, const FText& Label, const FText& Verb);
}
