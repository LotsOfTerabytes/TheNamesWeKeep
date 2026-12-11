#pragma once

#include "CoreMinimal.h"
#include "WorldState/TNWKBeatPosition.h"
#include "TNWKLayerPredicate.generated.h"

/**
 * The minimal read-only story view the span-layer resolver needs (US-WLD-02). The narrative core's `IStoryState`
 * (US-NAR-01) implements this, directly or through an adapter in this module; the world never writes story state.
 *
 * Values are compared as names. A non-string outcome value (a number or a boolean) is reported in its JSON text form
 * (`3`, `true`). A multi-choice flag never appears in a layer predicate (tools/layer-golden.js rejects it).
 */
class TNWKWORLD_API ITNWKLayerPredicateContext
{
public:
    virtual ~ITNWKLayerPredicateContext() = default;

    /** The current required-mission beat position (`M` or `M+`). */
    virtual FTNWKBeatPosition GetBeatPosition() const = 0;

    /** Looks up a bounded outcome flag such as `c6_02.mercy_status`. Returns false when the flag is unset. */
    virtual bool TryGetFlag(FName Flag, FName& OutValue) const = 0;

    /** Looks up an established story fact. Returns false when the fact is not established. */
    virtual bool TryGetFact(FName Fact, FName& OutValue) const = 0;
};

/** A context held in plain maps: for tests, headless sweeps (US-QA-02) and the exhaustive exclusivity check. */
class TNWKWORLD_API FTNWKStaticLayerPredicateContext final : public ITNWKLayerPredicateContext
{
public:
    FTNWKBeatPosition Position;
    TMap<FName, FName> Flags;
    TMap<FName, FName> Facts;

    virtual FTNWKBeatPosition GetBeatPosition() const override { return Position; }
    virtual bool TryGetFlag(FName Flag, FName& OutValue) const override;
    virtual bool TryGetFact(FName Fact, FName& OutValue) const override;
};

/**
 * One term of a layer predicate. The meanings match the reference evaluator (world-state/src/rules.js evalCond):
 * an unset flag never equals a value, so `FlagNotEquals` is true when the flag is unset, exactly like
 * `{ not: { flag, eq } }`.
 */
UENUM(BlueprintType)
enum class ETNWKLayerPredicateOp : uint8
{
    /** `{ flag, eq }`: the flag is set and equals Value. */
    FlagEquals,
    /** `{ not: { flag, eq } }`: the flag is unset or holds another value. */
    FlagNotEquals,
    /** `{ fact }` or `{ fact, eq }`: the fact is established (and equals Value when Value is set). */
    FactIs,
    /** `{ not: { fact } }` or `{ not: { fact, eq } }`. */
    FactIsNot
};

USTRUCT(BlueprintType)
struct TNWKWORLD_API FTNWKLayerPredicateTerm
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|World")
    ETNWKLayerPredicateOp Op = ETNWKLayerPredicateOp::FlagEquals;

    /** The flag (`c6_02.mercy_status`) or fact key. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|World")
    FName Key;

    /** The value compared against. Required for flags; for facts, None means "established, any value". */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|World")
    FName Value;

    bool IsFactTerm() const { return Op == ETNWKLayerPredicateOp::FactIs || Op == ETNWKLayerPredicateOp::FactIsNot; }
    bool Evaluate(const ITNWKLayerPredicateContext& Story) const;
    FString Describe() const;
};

/**
 * A span layer's outcome predicate: every term must hold (an empty predicate is always true).
 *
 * This is the small M1 form the architecture catalogue needs (flag equals, flag not equals, fact). When US-TLS-01
 * imports the flat `FTNWKConditionNode` array and US-NAR-02 exposes the narrative core's evaluator behind
 * `IStoryState`, this type is replaced by that condition so layers and variants are evaluated one way.
 */
USTRUCT(BlueprintType)
struct TNWKWORLD_API FTNWKLayerPredicate
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|World")
    TArray<FTNWKLayerPredicateTerm> AllOf;

    bool IsAlwaysTrue() const { return AllOf.IsEmpty(); }
    bool Evaluate(const ITNWKLayerPredicateContext& Story) const;
    FString Describe() const;
};
