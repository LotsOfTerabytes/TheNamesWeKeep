// The Names We Keep: unofficial fan concept. Line lookup, conditions and participant location seams (US-AUD-03).
#pragma once

#include "CoreMinimal.h"
#include "Conversation/TNWKConversationTypes.h"

class AActor;

/**
 * Line lookup. US-AUD-02's `UTNWKLineDatabase` implements this over compiled chunks for the current language and
 * resolves writer-marked variants (Duarte after C2_05). `FTNWKLineTable` is the in-memory version for prototypes
 * and tests. Returned pointers are valid until the source changes; the director never keeps them across frames.
 */
class ITNWKLineSource
{
public:
    virtual ~ITNWKLineSource() = default;
    virtual const FTNWKLineRecord* FindLine(FName LineId) const = 0;
};

/**
 * Read-only condition evaluation over `IStoryState` (US-AUD-02 compiles the condition language). The interface is
 * const and takes no story writer, so a line condition can never alter a story fact (D-WS-02, DLG-10).
 */
class ITNWKLineConditionEvaluator
{
public:
    virtual ~ITNWKLineConditionEvaluator() = default;
    virtual bool IsConditionMet(FName ConditionId) const = 0;
};

/** Where participants are, for the range source, gaze and 3D voice placement. */
class ITNWKParticipantLocator
{
public:
    virtual ~ITNWKParticipantLocator() = default;
    virtual bool GetParticipantLocation(FName Participant, FVector& OutLocation) const = 0;
    virtual AActor* GetParticipantEmitter(FName Participant) const { return nullptr; }
};

/** In-memory line table keyed by line ID. */
class TNWKAUDIO_API FTNWKLineTable final : public ITNWKLineSource
{
public:
    void Reserve(int32 Count);
    void Add(const FTNWKLineRecord& Line);
    void Remove(FName LineId);
    void Reset();
    int32 Num() const { return Lines.Num(); }

    virtual const FTNWKLineRecord* FindLine(FName LineId) const override;

private:
    TMap<FName, FTNWKLineRecord> Lines;
};
