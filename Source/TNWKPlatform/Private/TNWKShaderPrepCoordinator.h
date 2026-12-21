#pragma once

#include "CoreMinimal.h"

/** Supplied only after checking the packaged cache and shader libraries against the build manifest. */
struct FTNWKShaderPrepBundle
{
    FString BuildId;
    FString EngineBuild;
    uint32 PSOGameVersion = 0;
    FName RHI;
    FName ShaderFormat;
    FString CacheKey;
    FGuid CacheGuid;
    FString CacheHash;
    FString ShaderLibrarySetHash;
    FString AdapterId;
    FString DriverVersion;

    bool IsUsable() const;
};

struct FTNWKShaderPrepTask
{
    FGuid AttemptId;
    FString CacheKey;
    FGuid CacheGuid;
    FName ShaderFormat;
};

enum class ETNWKShaderPrepResult : uint8
{
    Ready,
    Unavailable,
    TimedOut
};

/** Game-thread lifecycle. The adapter must correlate callbacks to the verified bundle and attempt. */
class FTNWKShaderPrepCoordinator final
{
public:
    static constexpr double PreparationLimitSeconds = 153.0;

    void Start(const FGuid& Attempt, const FTNWKShaderPrepBundle& TrustedBundle, double NowSeconds);
    void ObserveCacheOpened(const FTNWKShaderPrepTask& Task, uint32 ViableWork);
    void ObserveWorkBegan(const FTNWKShaderPrepTask& Task, uint32 QueuedWork);
    void ObserveWorkCompleted(const FTNWKShaderPrepTask& Task, uint32 CompletedWork);
    void Update(double NowSeconds, uint32 RemainingWork, bool bHasPendingBatches, uint32 ActivePrecacheWork);
    void MarkUnavailable();

    /** Consumers release attempt resources for every result and start the benchmark only for Ready. */
    TOptional<ETNWKShaderPrepResult> TakeResult();

private:
    enum class EPhase : uint8
    {
        Idle,
        WaitingForOpen,
        WaitingForBegin,
        Preparing,
        WaitingForDrain,
        Terminal
    };

    bool Matches(const FTNWKShaderPrepTask& Task) const;
    void Finish(ETNWKShaderPrepResult Result);

    EPhase Phase = EPhase::Idle;
    FTNWKShaderPrepTask ExpectedTask;
    TOptional<ETNWKShaderPrepResult> PendingResult;
    double StartTimeSeconds = 0.0;
    uint32 ExpectedWork = 0;
};
