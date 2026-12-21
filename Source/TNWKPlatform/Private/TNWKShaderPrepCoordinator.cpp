#include "TNWKShaderPrepCoordinator.h"

bool FTNWKShaderPrepBundle::IsUsable() const
{
    return !BuildId.IsEmpty() && !EngineBuild.IsEmpty() && PSOGameVersion > 0 &&
        RHI == FName(TEXT("D3D12")) && ShaderFormat == FName(TEXT("PCD3D_SM5")) &&
        !CacheKey.IsEmpty() && !CacheKey.EndsWith(TEXT("_usr"), ESearchCase::IgnoreCase) &&
        CacheGuid.IsValid() && !CacheHash.IsEmpty() && !ShaderLibrarySetHash.IsEmpty() &&
        !AdapterId.IsEmpty() && !DriverVersion.IsEmpty() && !DriverVersion.Equals(TEXT("Unknown"), ESearchCase::IgnoreCase);
}

void FTNWKShaderPrepCoordinator::Start(const FGuid& Attempt, const FTNWKShaderPrepBundle& TrustedBundle, double NowSeconds)
{
    if (Phase != EPhase::Idle)
    {
        return;
    }
    if (!Attempt.IsValid() || !TrustedBundle.IsUsable() || !FMath::IsFinite(NowSeconds))
    {
        Finish(ETNWKShaderPrepResult::Unavailable);
        return;
    }

    ExpectedTask = {Attempt, TrustedBundle.CacheKey, TrustedBundle.CacheGuid, TrustedBundle.ShaderFormat};
    StartTimeSeconds = NowSeconds;
    Phase = EPhase::WaitingForOpen;
}

bool FTNWKShaderPrepCoordinator::Matches(const FTNWKShaderPrepTask& Task) const
{
    return Task.AttemptId == ExpectedTask.AttemptId && Task.CacheGuid == ExpectedTask.CacheGuid &&
        Task.ShaderFormat == ExpectedTask.ShaderFormat && Task.CacheKey == ExpectedTask.CacheKey;
}

void FTNWKShaderPrepCoordinator::ObserveCacheOpened(const FTNWKShaderPrepTask& Task, uint32 ViableWork)
{
    if (Phase == EPhase::WaitingForOpen && ViableWork > 0 && Matches(Task))
    {
        ExpectedWork = ViableWork;
        Phase = EPhase::WaitingForBegin;
    }
}

void FTNWKShaderPrepCoordinator::ObserveWorkBegan(const FTNWKShaderPrepTask& Task, uint32 QueuedWork)
{
    if (Phase == EPhase::WaitingForBegin && QueuedWork == ExpectedWork && Matches(Task))
    {
        Phase = EPhase::Preparing;
    }
}

void FTNWKShaderPrepCoordinator::ObserveWorkCompleted(const FTNWKShaderPrepTask& Task, uint32 CompletedWork)
{
    if (Phase == EPhase::Preparing && CompletedWork == ExpectedWork && Matches(Task))
    {
        Phase = EPhase::WaitingForDrain;
    }
}

void FTNWKShaderPrepCoordinator::Update(
    double NowSeconds, uint32 RemainingWork, bool bHasPendingBatches, uint32 ActivePrecacheWork)
{
    if (Phase == EPhase::Idle || Phase == EPhase::Terminal || !FMath::IsFinite(NowSeconds) ||
        NowSeconds < StartTimeSeconds)
    {
        return;
    }

    const double ElapsedSeconds = NowSeconds - StartTimeSeconds;
    if (ElapsedSeconds <= PreparationLimitSeconds && Phase == EPhase::WaitingForDrain &&
        RemainingWork == 0 && !bHasPendingBatches && ActivePrecacheWork == 0)
    {
        Finish(ETNWKShaderPrepResult::Ready);
    }
    else if (ElapsedSeconds >= PreparationLimitSeconds)
    {
        Finish(ETNWKShaderPrepResult::TimedOut);
    }
}

void FTNWKShaderPrepCoordinator::MarkUnavailable()
{
    if (Phase != EPhase::Idle && Phase != EPhase::Terminal)
    {
        Finish(ETNWKShaderPrepResult::Unavailable);
    }
}

void FTNWKShaderPrepCoordinator::Finish(ETNWKShaderPrepResult Result)
{
    Phase = EPhase::Terminal;
    PendingResult = Result;
}

TOptional<ETNWKShaderPrepResult> FTNWKShaderPrepCoordinator::TakeResult()
{
    TOptional<ETNWKShaderPrepResult> Result = PendingResult;
    PendingResult.Reset();
    return Result;
}
