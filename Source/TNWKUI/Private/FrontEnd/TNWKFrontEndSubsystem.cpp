#include "FrontEnd/TNWKFrontEndSubsystem.h"

#include "Cover/TNWKCoverStyle.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "Cover/TNWKCoverVisuals.h"
#include "Engine/GameInstance.h"
#include "FrontEnd/STNWKSettingsScreen.h"
#include "FrontEnd/TNWKBindingList.h"
#include "Paper/TNWKPaperSubsystem.h"
#include "Paper/TNWKScreenHost.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Prompts/TNWKPromptSubsystem.h"
#include "Subtitles/TNWKSubtitleSubsystem.h"

void UTNWKFrontEndSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Collection.InitializeDependency<UTNWKCoverSubsystem>();
    Collection.InitializeDependency<UTNWKSubtitleSubsystem>();
    Collection.InitializeDependency<UTNWKPromptSubsystem>();
    Collection.InitializeDependency<UTNWKPaperSubsystem>();
    Collection.InitializeDependency<UTNWKPlayHudSubsystem>();
    Visuals = MakeShared<FTNWKCoverVisuals>();
    Visuals->InitFromStyle(*GetDefault<UTNWKCoverStyle>(), nullptr, nullptr, nullptr);
    Host = MakeShared<FTNWKScreenHost>();
    Remap = MakeShared<FTNWKRemapModel>();
    UTNWKPlayerSettingsStore::Get()->Values.Sanitise();
    ApplyToInterface();
}

void UTNWKFrontEndSubsystem::Deinitialize()
{
    Closed.Unbind();
    if (Host.IsValid()) { Host->Hide(); }
    if (bUnsaved) { UTNWKPlayerSettingsStore::Get()->SaveConfig(); }
    Remap.Reset();
    Super::Deinitialize();
}

const FTNWKPlayerSettings& UTNWKFrontEndSubsystem::GetSettings() const
{
    return UTNWKPlayerSettingsStore::Get()->Values;
}

void UTNWKFrontEndSubsystem::SetSettings(const FTNWKPlayerSettings& Settings, bool bSave)
{
    UTNWKPlayerSettingsStore* Store = UTNWKPlayerSettingsStore::Get();
    Store->Values = Settings;
    Store->Values.Sanitise();
    ApplyToInterface();
    OnSettingsChanged.Broadcast(Store->Values);
    bUnsaved = !bSave;
    if (bSave) { Store->SaveConfig(); }
}

void UTNWKFrontEndSubsystem::ApplyToInterface() const
{
    const FTNWKPlayerSettings& Now = GetSettings();
    Visuals->TextSize = Now.TextSize;
    Visuals->bReducedMotion = Now.bReducedMotion;
    const UGameInstance* Game = GetGameInstance();
    if (!Game) { return; }
    if (UTNWKCoverSubsystem* Cover = Game->GetSubsystem<UTNWKCoverSubsystem>())
    {
        Cover->SetTextSize(Now.TextSize);
        Cover->SetReducedMotion(Now.bReducedMotion);
        Cover->SetWideHudMargin(Now.bWideMargin);
        Cover->SetContentNoticesEnabled(Now.bContentNotices);
    }
    if (UTNWKSubtitleSubsystem* Subtitles = Game->GetSubsystem<UTNWKSubtitleSubsystem>())
    {
        Subtitles->SetSubtitlesEnabled(Now.bSubtitles);
        Subtitles->SetCaptionsEnabled(Now.bCaptions);
        Subtitles->SetSubtitleSize(Now.SubtitleSize);
        Subtitles->SetScrimOpacity(Now.SubtitleScrim);
        Subtitles->SetWideHudMargin(Now.bWideMargin);
    }
    if (UTNWKPromptSubsystem* Prompts = Game->GetSubsystem<UTNWKPromptSubsystem>())
    {
        Prompts->SetTextSize(Now.TextSize);
        Prompts->SetWideMargin(Now.bWideMargin);
    }
    if (UTNWKPaperSubsystem* PaperScreens = Game->GetSubsystem<UTNWKPaperSubsystem>())
    {
        PaperScreens->SetTextSize(Now.TextSize);
    }
    if (UTNWKPlayHudSubsystem* Hud = Game->GetSubsystem<UTNWKPlayHudSubsystem>())
    {
        Hud->SetTextSize(Now.TextSize);
        Hud->SetWideMargin(Now.bWideMargin);
        Hud->SetToggleHolds(Now.bToggleHolds);
    }
}

void UTNWKFrontEndSubsystem::SetRowsInUse(TConstArrayView<const TCHAR*> Ids)
{
    RowsInUse.Reset();
    for (const TCHAR* Id : Ids)
    {
        ensureMsgf(FTNWKSettingsPage::FindRow(FName(Id)), TEXT("There is no setting called %s"), Id);
        RowsInUse.Add(FName(Id));
    }
}

void UTNWKFrontEndSubsystem::SetBindings(const TSharedPtr<ITNWKBindingList>& InBindings)
{
    bHasBindings = InBindings.IsValid();
    Remap->SetList(InBindings);
}

void UTNWKFrontEndSubsystem::OpenSettings(ETNWKSettingsPage Page, FSimpleDelegate OnClosed)
{
    if (!FTNWKScreenHost::Prepare(GetGameInstance(), *Visuals))
    {
        OnClosed.ExecuteIfBound(); // No screen to show it on: never leave the caller paused.
        return;
    }
    Closed = OnClosed;
    const TWeakObjectPtr<UTNWKFrontEndSubsystem> Weak(this);
    const TWeakObjectPtr<const UTNWKPromptSubsystem> Prompts = GetGameInstance()->GetSubsystem<UTNWKPromptSubsystem>();
    Host->Show(GetGameInstance(), SNew(STNWKSettingsScreen)
        .Visuals(Visuals)
        .Settings(GetSettings())
        .Remap(bHasBindings ? Remap : TSharedPtr<FTNWKRemapModel>())
        .InUse(RowsInUse)
        .StartPage(Page)
        .UsingController_Lambda([Prompts]() { return Prompts.IsValid() && Prompts->IsUsingController(); })
        .OnEdited_Lambda([Weak](const FTNWKPlayerSettings& Edited) { if (Weak.IsValid()) { Weak->SetSettings(Edited, false); } })
        .OnClose_Lambda([Weak]() { if (Weak.IsValid()) { Weak->Close(); } }), SettingsZOrder);
}

bool UTNWKFrontEndSubsystem::IsOpen() const
{
    return Host.IsValid() && Host->IsShown();
}

void UTNWKFrontEndSubsystem::KeepFocus() const
{
    if (Host.IsValid()) { Host->KeepFocus(); }
}

void UTNWKFrontEndSubsystem::Dismiss()
{
    Closed.Unbind();
    Close();
}

void UTNWKFrontEndSubsystem::Close()
{
    if (!IsOpen()) { return; }
    const FSimpleDelegate Done = Closed;
    Closed.Unbind();
    Host->Hide();
    if (bUnsaved)
    {
        UTNWKPlayerSettingsStore::Get()->SaveConfig();
        bUnsaved = false;
    }
    Done.ExecuteIfBound();
}
