#include "Wiring/TNWKMissionCoverAdapter.h"

#include "Cover/TNWKCoverSubsystem.h"

FTNWKMissionCoverAdapter::FTNWKMissionCoverAdapter(UTNWKCoverSubsystem* InCover, TFunction<FTNWKCoverCard(FName)> InCardFor)
    : Cover(InCover)
    , CardFor(MoveTemp(InCardFor))
{
}

FTNWKMissionCoverAdapter::~FTNWKMissionCoverAdapter()
{
    if (UTNWKCoverSubsystem* Subsystem = Cover.Get())
    {
        Subsystem->OnCoverEvent.Remove(EventHandle);
        // Nobody is left to finish these: the cover subsystem outlives the level this served.
        for (const TPair<FName, FTNWKCoverWorkHandle>& Work : Works) { Subsystem->CompleteWork(Work.Value); }
        for (const TPair<FName, FTNWKCoverToken>& Token : Tokens) { Subsystem->EndCoverWhenReady(Token.Value); }
    }
}

void FTNWKMissionCoverAdapter::Bind()
{
    if (UTNWKCoverSubsystem* Subsystem = Cover.Get())
    {
        EventHandle = Subsystem->OnCoverEvent.AddSP(this, &FTNWKMissionCoverAdapter::HandleCoverEvent);
    }
}

FName FTNWKMissionCoverAdapter::BeginCover(FName Reason, TFunction<void()> OnCovered)
{
    UTNWKCoverSubsystem* Subsystem = Cover.Get();
    if (!Subsystem)
    {
        OnCovered();
        return NAME_None;
    }
    const FTNWKCoverCard Card = CardFor ? CardFor(Reason) : FTNWKCoverCard();
    ETNWKCoverReason CoverReason = ETNWKCoverReason::MissionStartFade;
    switch (Card.Kind)
    {
    case ETNWKCoverCardKind::Chapter: CoverReason = ETNWKCoverReason::ChapterCard; break;
    case ETNWKCoverCardKind::Dated: CoverReason = ETNWKCoverReason::DatedCard; break;
    case ETNWKCoverCardKind::Restart: CoverReason = ETNWKCoverReason::CheckpointRestart; break;
    default:
        if (Reason == TEXT("MissionEnd")) { CoverReason = ETNWKCoverReason::MissionEndFade; }
        break;
    }
    // Read before BeginCover: a cover that is already up covers this one too.
    const bool bAlreadyCovered = Subsystem->IsCovered();
    Latest = Subsystem->BeginCover(CoverReason, Card, FTNWKCoverOptions());
    const FName Name(TEXT("MissionCover"), Latest.Id);
    Tokens.Add(Name, Latest);
    if (bAlreadyCovered && Subsystem->IsCovered())
    {
        OnCovered();
    }
    else
    {
        Waiting.Add(Latest.Id, MoveTemp(OnCovered));
    }
    return Name;
}

bool FTNWKMissionCoverAdapter::IsCovered() const
{
    return Cover.IsValid() && Cover->IsCovered();
}

void FTNWKMissionCoverAdapter::AddPendingWork(FName WorkToken)
{
    if (Cover.IsValid() && Latest.IsValid())
    {
        Works.Add(WorkToken, Cover->AddPendingWork(Latest, WorkToken));
    }
}

void FTNWKMissionCoverAdapter::CompleteWork(FName WorkToken)
{
    FTNWKCoverWorkHandle Handle;
    if (Works.RemoveAndCopyValue(WorkToken, Handle) && Cover.IsValid())
    {
        Cover->CompleteWork(Handle);
    }
}

void FTNWKMissionCoverAdapter::EndCoverWhenReady(FName CoverToken)
{
    FTNWKCoverToken Token;
    if (Tokens.RemoveAndCopyValue(CoverToken, Token) && Cover.IsValid())
    {
        Cover->EndCoverWhenReady(Token);
    }
}

void FTNWKMissionCoverAdapter::HandleCoverEvent(const FTNWKCoverEvent& Event)
{
    TFunction<void()> Work;
    if (Event.Type == ETNWKCoverEventType::Covered && Waiting.RemoveAndCopyValue(Event.Token.Id, Work))
    {
        Work();
    }
}
