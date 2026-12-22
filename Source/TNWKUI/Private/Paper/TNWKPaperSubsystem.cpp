#include "Paper/TNWKPaperSubsystem.h"

#include "Cover/TNWKCoverStyle.h"
#include "Cover/TNWKCoverVisuals.h"
#include "Engine/GameInstance.h"
#include "Paper/STNWKPaperScreen.h"
#include "Paper/TNWKScreenHost.h"
#include "Prompts/TNWKPromptSubsystem.h"

namespace TNWKPaperSubsystemPrivate
{
    static TAttribute<bool> UsingController(const UGameInstance* Game)
    {
        const TWeakObjectPtr<const UTNWKPromptSubsystem> Prompts = Game ? Game->GetSubsystem<UTNWKPromptSubsystem>() : nullptr;
        return TAttribute<bool>::CreateLambda([Prompts]() { return Prompts.IsValid() && Prompts->IsUsingController(); });
    }
}

void UTNWKPaperSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Collection.InitializeDependency<UTNWKPromptSubsystem>();
    Visuals = MakeShared<FTNWKCoverVisuals>();
    Visuals->InitFromStyle(*GetDefault<UTNWKCoverStyle>(), nullptr, nullptr, nullptr);
    Map = MakeShared<FTNWKSurveyMapModel>();
    Host = MakeShared<FTNWKScreenHost>();
}

void UTNWKPaperSubsystem::Deinitialize()
{
    Closed.Unbind();
    if (Host.IsValid()) { Host->Hide(); }
    Super::Deinitialize();
}

bool UTNWKPaperSubsystem::IsOpen() const
{
    return Host.IsValid() && Host->IsShown();
}

void UTNWKPaperSubsystem::SetTextSize(ETNWKTextSize Size)
{
    Visuals->TextSize = Size;
}

void UTNWKPaperSubsystem::SetPageKeys(const TArray<FKey>& ForMap, const TArray<FKey>& ForNotebook)
{
    MapKeys = ForMap;
    NotebookKeys = ForNotebook;
}

void UTNWKPaperSubsystem::KeepFocus() const
{
    if (Host.IsValid()) { Host->KeepFocus(); }
}

void UTNWKPaperSubsystem::Show(const TSharedRef<SWidget>& Widget, FSimpleDelegate OnClosed)
{
    Closed = OnClosed;
    Host->Show(GetGameInstance(), Widget, PaperZOrder);
}

void UTNWKPaperSubsystem::Open(const FTNWKPaperStory& Story, ETNWKPaperTab Tab, FSimpleDelegate OnClosed)
{
    TArray<FName> Started = Story.Completed;
    if (!Story.Mission.IsNone()) { Started.AddUnique(Story.Mission); }
    Map->SetStory(Started, Story.Completed, Story.MercyState);
    const FTNWKMissionNote* Note = FTNWKNotebook::FindMission(Story.Mission);
    Map->SetErrand(Note ? Note->Place : FName());

    if (!FTNWKScreenHost::Prepare(GetGameInstance(), *Visuals))
    {
        OnClosed.ExecuteIfBound(); // No screen to show it on: never leave the caller paused.
        return;
    }
    const TWeakObjectPtr<UTNWKPaperSubsystem> Weak(this);
    Show(SNew(STNWKPaperScreen)
        .Visuals(Visuals)
        .Story(Story)
        .Map(Map)
        .StartTab(Tab)
        .MapKeys(MapKeys)
        .NotebookKeys(NotebookKeys)
        .UsingController(TNWKPaperSubsystemPrivate::UsingController(GetGameInstance()))
        .OnReadAloud(OnReadAloud)
        .OnMarksChanged_Lambda([Weak]() { if (Weak.IsValid()) { Weak->OnMarksChanged.Broadcast(); } })
        .OnClose_Lambda([Weak]() { if (Weak.IsValid()) { Weak->Close(); } }), OnClosed);
}

bool UTNWKPaperSubsystem::OpenDocument(FName Document, FSimpleDelegate OnClosed)
{
    if (!FTNWKPaperDocument::Find(Document) || !FTNWKScreenHost::Prepare(GetGameInstance(), *Visuals))
    {
        return false;
    }
    FTNWKPaperStory Only;
    Only.Documents.Add(Document);
    const TWeakObjectPtr<UTNWKPaperSubsystem> Weak(this);
    Show(SNew(STNWKPaperScreen)
        .Visuals(Visuals)
        .Story(Only)
        .Map(Map)
        .bOneDocument(true)
        .UsingController(TNWKPaperSubsystemPrivate::UsingController(GetGameInstance()))
        .OnReadAloud(OnReadAloud)
        .OnClose_Lambda([Weak]() { if (Weak.IsValid()) { Weak->Close(); } }), OnClosed);
    return true;
}

bool UTNWKPaperSubsystem::OpenSlate(const FTNWKSlateCounts& Counts, FSimpleDelegate OnClosed)
{
    if (TNWKSlate::Lines(Counts).Num() == 0 || !FTNWKScreenHost::Prepare(GetGameInstance(), *Visuals))
    {
        return false;
    }
    const TWeakObjectPtr<UTNWKPaperSubsystem> Weak(this);
    Show(SNew(STNWKSlateView)
        .Visuals(Visuals)
        .Counts(Counts)
        .UsingController(TNWKPaperSubsystemPrivate::UsingController(GetGameInstance()))
        .OnClose_Lambda([Weak]() { if (Weak.IsValid()) { Weak->Close(); } }), OnClosed);
    return true;
}

void UTNWKPaperSubsystem::Close()
{
    if (!IsOpen()) { return; }
    const FSimpleDelegate Done = Closed;
    Closed.Unbind();
    Host->Hide();
    Done.ExecuteIfBound();
}

void UTNWKPaperSubsystem::UpdatePlayer(const FVector& WorldLocation, float WorldYaw)
{
    const FName Reached = Map->UpdatePlayer(WorldLocation, WorldYaw);
    if (!Reached.IsNone())
    {
        if (const FTNWKMapPlace* Place = FTNWKSurveySheet::Get().FindPlace(Reached)) { OnPlaceReached.Broadcast(*Place); }
        OnMarksChanged.Broadcast();
    }
}
