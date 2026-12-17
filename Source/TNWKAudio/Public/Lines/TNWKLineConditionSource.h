// The Names We Keep: unofficial fan concept. Line condition seam over world-state conditions (US-AUD-02, DLG-10).
#pragma once

#include "CoreMinimal.h"

/**
 * Compiles and evaluates line conditions in world-state's condition language
 * (`world-state/schema/common.schema.json#/$defs/condition`, for example {"flag":"c6_02.mercy_status","eq":"lease"}).
 * TNWKAudio never links TNWKStory; the game wiring implements this over `IStoryState::CompileCondition` and
 * `IStoryState::EvaluateCondition`, passing `FStoryConditionHandle::Index` through as the handle.
 *
 * Both members are const and nothing here writes story state, so a line condition can never alter a fact (D-WS-02).
 * Game thread only. Handles stay valid for the life of the source; `UTNWKLineDatabase::SetConditionSource`
 * recompiles every loaded line when the source changes (new game, loaded save).
 */
class ITNWKLineConditionSource
{
public:
    /** Returned by `Compile` on failure. `Evaluate` of an invalid handle is false. */
    static constexpr int32 InvalidHandle = INDEX_NONE;

    virtual ~ITNWKLineConditionSource() = default;

    /** Compiles condition JSON. Returns a handle >= 0, or `InvalidHandle` with the reasons in `OutError`. */
    virtual int32 Compile(const FString& ConditionJson, FString& OutError) const = 0;

    /** Evaluates a compiled condition against the current story state. */
    virtual bool Evaluate(int32 Handle) const = 0;
};
