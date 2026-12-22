#include "Cover/TNWKCoverSubsystem.h"

#include "Play/TNWKPlayHudSubsystem.h"

#include "Cover/STNWKCoverCard.h"
#include "Cover/STNWKCoverOverlay.h"
#include "Cover/STNWKNoticeScreen.h"
#include "Cover/TNWKCoverLog.h"
#include "Cover/TNWKCoverStyle.h"
#include "Cover/TNWKCoverVisuals.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Rendering/SlateRenderer.h"
#include "TNWKPlatformSubsystem.h"
#include "Widgets/SWindow.h"

class ISlateViewportProvider;

namespace TNWKCoverSubsystemPrivate
{
    static constexpr int32 RecordHistory = 64;

    static const UObject* LoadFont(const TSoftObjectPtr<UFont>& Font)
    {
        return Font.IsNull() ? nullptr : Font.LoadSynchronous();
    }

    /** `TNWK.Cover.Dump`: prints every game instance's cover state to the log. */
    static FAutoConsoleCommand DumpCommand(
        TEXT("TNWK.Cover.Dump"),
        TEXT("Logs the cover state: phase, tokens, pending work and recent records."),
        FConsoleCommandDelegate::CreateLambda([]()
        {
            if (GEngine == nullptr)
            {
                return;
            }
            for (const FWorldContext& Context : GEngine->GetWorldContexts())
            {
                if (const UGameInstance* Instance = Context.OwningGameInstance)
                {
                    if (const UTNWKCoverSubsystem* Cover = Instance->GetSubsystem<UTNWKCoverSubsystem>())
                    {
                        TArray<FString> Lines;
                        Cover->GetDebugLines(Lines);
                        for (const FString& Line : Lines)
                        {
                            UE_LOG(LogTNWKCover, Display, TEXT("%s"), *Line);
                        }
                    }
                }
            }
        }));
}

void UTNWKCoverSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    PresentState = MakeShared<FTNWKCoverPresentState, ESPMode::ThreadSafe>();
    Visuals = MakeShared<FTNWKCoverVisuals>();
    RecentRecords.Reserve(TNWKCoverSubsystemPrivate::RecordHistory);
    ResolveStyle();
}

void UTNWKCoverSubsystem::Deinitialize()
{
    if (TickerHandle.IsValid())
    {
        FTSTicker::RemoveTicker(TickerHandle);
        TickerHandle.Reset();
    }

    if (ActiveNotice.IsSet())
    {
        // The game is shutting down: the caller never gets an answer, and nothing starts.
        ActiveNotice.Reset();
    }
    RestoreInput();
    ApplyWorldRendering(true);
    TearDownPresentation();
    Stack.Reset();

    Super::Deinitialize();
}

double UTNWKCoverSubsystem::NowSeconds() const
{
    // Real time: cover holds and limits are wall-clock budgets on the laptop, unaffected by pause or time dilation.
    return FPlatformTime::Seconds();
}

void UTNWKCoverSubsystem::ResolveStyle()
{
    UTNWKCoverStyle* Resolved = Style != nullptr ? Style.Get() : GetMutableDefault<UTNWKCoverStyle>();
    LoadedFonts.Reset();

    const UObject* Display = TNWKCoverSubsystemPrivate::LoadFont(Resolved->DisplayFont);
    const UObject* Print = TNWKCoverSubsystemPrivate::LoadFont(Resolved->PrintFont);
    const UObject* Text = TNWKCoverSubsystemPrivate::LoadFont(Resolved->TextFont);
    for (const UObject* Font : { Display, Print, Text })
    {
        if (Font != nullptr)
        {
            LoadedFonts.Add(const_cast<UObject*>(Font));
        }
    }
    Visuals->InitFromStyle(*Resolved, Display, Print, Text);
}

void UTNWKCoverSubsystem::SetStyle(UTNWKCoverStyle* InStyle)
{
    Style = InStyle;
    ResolveStyle();
    ShownRevision = MAX_uint32;
}

void UTNWKCoverSubsystem::SetChapterTitles(UTNWKChapterTitles* InTitles)
{
    ChapterTitles = InTitles;
}

const UTNWKChapterTitles* UTNWKCoverSubsystem::GetChapterTitles() const
{
    return ChapterTitles != nullptr ? ChapterTitles.Get() : GetDefault<UTNWKChapterTitles>();
}

FTNWKCoverToken UTNWKCoverSubsystem::BeginCover(ETNWKCoverReason Reason, const FTNWKCoverCard& Card,
    const FTNWKCoverOptions& Options)
{
    check(IsInGameThread());

    const UTNWKCoverStyle* Resolved = Style != nullptr ? Style.Get() : GetDefault<UTNWKCoverStyle>();
    const FTNWKCoverTiming Timing = Resolved->ResolveTiming(Reason, Card, Options, bReducedMotion);
    const FTNWKCoverToken Token = Stack.Begin(Reason, Card, Options, Timing, NowSeconds());

    if (Stack.GetActiveTokenCount() > FTNWKCoverStack::DesignCapacity)
    {
        UE_LOG(LogTNWKCover, Warning, TEXT("Cover tokens above design capacity: %d active (designed for %d)"),
            Stack.GetActiveTokenCount(), FTNWKCoverStack::DesignCapacity);
    }

    EnsurePresentation();
    EnsureTicking();
    FlushEvents();
    return Token;
}

FTNWKCoverToken UTNWKCoverSubsystem::BeginFade(ETNWKCoverReason Reason)
{
    return BeginCover(Reason, FTNWKCoverCard(), FTNWKCoverOptions());
}

bool UTNWKCoverSubsystem::IsCovered() const
{
    return Stack.IsCovered();
}

ETNWKCoverPhase UTNWKCoverSubsystem::GetPhase() const
{
    return Stack.GetPhase();
}

bool UTNWKCoverSubsystem::IsTokenActive(FTNWKCoverToken Token) const
{
    return Stack.IsTokenActive(Token);
}

FTNWKCoverWorkHandle UTNWKCoverSubsystem::AddPendingWork(FTNWKCoverToken Token, FName WorkName)
{
    check(IsInGameThread());
    const FTNWKCoverWorkHandle Handle = Stack.AddPendingWork(Token, WorkName, NowSeconds());
    if (!Handle.IsValid())
    {
        UE_LOG(LogTNWKCover, Warning, TEXT("AddPendingWork '%s' ignored: token %d is not active"), *WorkName.ToString(), Token.Id);
    }
    else if (Stack.GetPendingWorkCount() > FTNWKCoverStack::DesignCapacity)
    {
        UE_LOG(LogTNWKCover, Warning, TEXT("Cover work above design capacity: %d pending"), Stack.GetPendingWorkCount());
    }
    return Handle;
}

bool UTNWKCoverSubsystem::CompleteWork(FTNWKCoverWorkHandle Handle)
{
    check(IsInGameThread());
    const bool bCompleted = Stack.CompleteWork(Handle, NowSeconds());
    if (!bCompleted)
    {
        UE_LOG(LogTNWKCover, Warning, TEXT("CompleteWork ignored: handle %d is unknown or already complete"), Handle.Id);
    }
    return bCompleted;
}

bool UTNWKCoverSubsystem::EndCoverWhenReady(FTNWKCoverToken Token)
{
    check(IsInGameThread());
    const bool bEnded = Stack.EndWhenReady(Token);
    if (!bEnded)
    {
        UE_LOG(LogTNWKCover, Warning, TEXT("EndCoverWhenReady ignored: token %d is not active"), Token.Id);
    }
    return bEnded;
}

FTNWKCoverToken UTNWKCoverSubsystem::ShowNotice(const FTNWKNoticeRequest& Request, FTNWKOnNoticeAnswered OnAnswered)
{
    check(IsInGameThread());

    if (Request.Kind == ETNWKNoticeKind::ContentAndPhotosensitivity && !bContentNoticesEnabled)
    {
        OnAnswered.ExecuteIfBound(ETNWKNoticeAnswer::Continue, FTNWKCoverToken());
        return FTNWKCoverToken();
    }

    if (ActiveNotice.IsSet())
    {
        UE_LOG(LogTNWKCover, Warning, TEXT("ShowNotice for %s refused: notice for %s is still waiting for the player"),
            *Request.MissionId.ToString(), *ActiveNotice->Request.MissionId.ToString());
        OnAnswered.ExecuteIfBound(ETNWKNoticeAnswer::NotYet, FTNWKCoverToken());
        return FTNWKCoverToken();
    }

    FTNWKCoverCard Card;
    Card.Kind = ETNWKCoverCardKind::Notice;
    Card.Title = Request.Title;

    FTNWKCoverOptions Options;
    Options.bAwaitingPlayer = true;

    FActiveNotice Notice;
    Notice.Request = Request;
    Notice.Callback = OnAnswered;
    ActiveNotice = MoveTemp(Notice);

    const FTNWKCoverToken Token = BeginCover(ETNWKCoverReason::Notice, Card, Options);
    ActiveNotice->Token = Token;
    if (Stack.GetPhase() == ETNWKCoverPhase::Covered)
    {
        ActiveNotice->CoveredAt = NowSeconds(); // Covered already, so no Covered event will come to say so: it would never take an answer.
    }
    // The notice was built before its token was known; build it again now.
    ShownRevision = MAX_uint32;
    return Token;
}

void UTNWKCoverSubsystem::SetReducedMotion(bool bEnabled)
{
    bReducedMotion = bEnabled;
    Visuals->bReducedMotion = bEnabled;
}

void UTNWKCoverSubsystem::SetTextSize(ETNWKTextSize Size)
{
    Visuals->TextSize = Size;
}

void UTNWKCoverSubsystem::SetWideHudMargin(bool bWide)
{
    Visuals->bWideHudMargin = bWide;
}

void UTNWKCoverSubsystem::SetContentNoticesEnabled(bool bEnabled)
{
    bContentNoticesEnabled = bEnabled;
}

void UTNWKCoverSubsystem::GetDebugLines(TArray<FString>& OutLines) const
{
    Stack.GetDebugLines(OutLines, NowSeconds());
    OutLines.Add(FString::Printf(TEXT("  presentation=%s presentedAlpha=%.3f presentedSerial=%llu paintSerial=%llu"),
        bSimulatedPresentation ? TEXT("simulated") : bPresentFallback ? TEXT("painted (fallback)") : TEXT("presented"),
        PresentState.IsValid() ? PresentState->PresentedAlpha.load() : 0.0f,
        PresentState.IsValid() ? PresentState->PresentedSerial.load() : 0ull,
        PresentState.IsValid() ? PresentState->PaintSerial.load() : 0ull));
    for (const FTNWKCoverRecord& Record : RecentRecords)
    {
        OutLines.Add(FString::Printf(TEXT("  record token %d %s covered %.2fs%s work=%d"), Record.Token.Id,
            TNWKCover::ReasonName(Record.Reason),
            Record.CoveredAt >= 0.0 ? Record.ReleasedAt - Record.CoveredAt : 0.0,
            Record.bOverran ? TEXT(" OVERRUN") : TEXT(""), Record.Work.Num()));
    }
}

void UTNWKCoverSubsystem::EnsureTicking()
{
    if (!TickerHandle.IsValid())
    {
        TickerHandle = FTSTicker::GetCoreTicker().AddTicker(
            FTickerDelegate::CreateUObject(this, &UTNWKCoverSubsystem::TickCover), 0.0f);
    }
}

bool UTNWKCoverSubsystem::EnsurePresentation()
{
    if (Overlay.IsValid())
    {
        return true;
    }

    if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized())
    {
        // Servers, commandlets and -nullrhi runs: no pixels, so presentation is simulated one frame behind.
        bSimulatedPresentation = true;
        return false;
    }

    UGameInstance* Instance = GetGameInstance();
    UGameViewportClient* Viewport = Instance != nullptr ? Instance->GetGameViewportClient() : nullptr;
    if (Viewport == nullptr)
    {
        // Retried every tick; if no viewport appears the present-stall fallback takes over.
        return false;
    }

    bSimulatedPresentation = false;
    bPresentFallback = false;
    ShownRevision = MAX_uint32;

    const TSharedPtr<SWindow> Window = Viewport->GetWindow();
    PresentState->GameWindow.store(Window.Get());

    SAssignNew(Overlay, STNWKCoverOverlay)
        .Visuals(Visuals)
        .PresentState(PresentState);
    Overlay->SetVisibility(EVisibility::Collapsed);
    Viewport->AddViewportWidgetContent(Overlay.ToSharedRef(), ViewportZOrder);
    OverlayViewport = Viewport;

    if (FSlateRenderer* Renderer = FSlateApplication::Get().GetRenderer())
    {
        TWeakPtr<FTNWKCoverPresentState, ESPMode::ThreadSafe> WeakState = PresentState;
        BackBufferHandle = Renderer->OnBackBufferReadyToPresent().AddLambda(
            [WeakState](SWindow& PresentedWindow, ISlateViewportProvider&)
            {
                // Render thread, just before present: publish the alpha of the paint this frame was drawn from.
                if (const TSharedPtr<FTNWKCoverPresentState, ESPMode::ThreadSafe> State = WeakState.Pin())
                {
                    const void* GameWindow = State->GameWindow.load();
                    if (GameWindow == nullptr || GameWindow == &PresentedWindow)
                    {
                        State->PresentedAlpha.store(State->RenderThreadAlpha);
                        State->PresentedSerial.store(State->RenderThreadSerial);
                    }
                }
            });
        PresentState->bRenderThreadHook.store(true);
    }
    return true;
}

void UTNWKCoverSubsystem::TearDownPresentation()
{
    if (BackBufferHandle.IsValid() && FSlateApplication::IsInitialized())
    {
        if (FSlateRenderer* Renderer = FSlateApplication::Get().GetRenderer())
        {
            Renderer->OnBackBufferReadyToPresent().Remove(BackBufferHandle);
        }
    }
    BackBufferHandle.Reset();
    if (PresentState.IsValid())
    {
        PresentState->bRenderThreadHook.store(false);
    }

    if (Overlay.IsValid())
    {
        if (UGameViewportClient* Viewport = OverlayViewport.Get())
        {
            Viewport->RemoveViewportWidgetContent(Overlay.ToSharedRef());
        }
    }
    Overlay.Reset();
    NoticeWidget.Reset();
    OverlayViewport.Reset();
}

FTNWKCoverFrame UTNWKCoverSubsystem::BuildFrame(double Now)
{
    FTNWKCoverFrame Frame;
    Frame.Now = Now;

    const bool bOpaqueRequested = Stack.GetPhase() == ETNWKCoverPhase::Covering && Stack.GetRequestedAlpha() >= 1.0f;
    if (bOpaqueRequested)
    {
        if (OpaqueRequestedSince < 0.0)
        {
            OpaqueRequestedSince = Now;
        }
    }
    else
    {
        OpaqueRequestedSince = -1.0;
    }

    const UTNWKCoverStyle* Resolved = Style != nullptr ? Style.Get() : GetDefault<UTNWKCoverStyle>();
    if (bOpaqueRequested && !bPresentFallback && Now - OpaqueRequestedSince > Resolved->PresentStallSeconds)
    {
        bPresentFallback = true;
        UE_LOG(LogTNWKCover, Warning,
            TEXT("CoverPresentStalled: no presented opaque frame %.2fs after full alpha; using painted alpha (overlay=%s)"),
            Now - OpaqueRequestedSince, Overlay.IsValid() ? TEXT("yes") : TEXT("no"));
    }

    if (Overlay.IsValid() && !bPresentFallback && PresentState->bRenderThreadHook.load())
    {
        Frame.PresentedAlpha = PresentState->PresentedAlpha.load();
        Frame.PresentedSerial = PresentState->PresentedSerial.load();
        Frame.LatestPaintSerial = PresentState->PaintSerial.load();
    }
    else if (Overlay.IsValid())
    {
        Frame.PresentedAlpha = PresentState->PaintedAlpha.load();
        Frame.PresentedSerial = PresentState->PaintSerial.load();
        Frame.LatestPaintSerial = Frame.PresentedSerial;
    }
    else
    {
        // Simulated: last frame "presented" what was pushed last tick.
        ++SimulatedSerial;
        Frame.PresentedAlpha = LastPushedAlpha;
        Frame.PresentedSerial = SimulatedSerial;
        Frame.LatestPaintSerial = SimulatedSerial;
    }
    return Frame;
}

bool UTNWKCoverSubsystem::TickCover(float DeltaSeconds)
{
    SCOPE_CYCLE_COUNTER(STAT_TNWKUICoverTick);

    if (!Overlay.IsValid() && !bSimulatedPresentation)
    {
        EnsurePresentation();
    }

    const double Now = NowSeconds();
    Stack.Advance(BuildFrame(Now));
    ApplyWorldRendering(false);
    PushPresentation(Now);
    FlushEvents();

    if (!Stack.IsActive())
    {
        RestoreInput();
        if (Overlay.IsValid())
        {
            Overlay->SetVisibility(EVisibility::Collapsed);
        }
        OpaqueRequestedSince = -1.0;
        bPresentFallback = false;
        TickerHandle.Reset();
        return false;
    }
    return true;
}

void UTNWKCoverSubsystem::ApplyWorldRendering(bool bForceRestore)
{
    UGameInstance* Instance = GetGameInstance();
    UGameViewportClient* Viewport = Instance != nullptr ? Instance->GetGameViewportClient() : nullptr;
    const bool bSuspend = !bForceRestore && Stack.ShouldSuspendWorldRendering();

    if (Viewport == nullptr)
    {
        bWorldRenderingSuspended = false;
        return;
    }

    if (bSuspend && !bWorldRenderingSuspended)
    {
        bSavedDisableWorldRendering = Viewport->bDisableWorldRendering != 0;
        Viewport->bDisableWorldRendering = true;
        bWorldRenderingSuspended = true;
    }
    else if (!bSuspend && bWorldRenderingSuspended)
    {
        // Restored before the reveal's prime frame, so the first visible world frame is fully built.
        Viewport->bDisableWorldRendering = bSavedDisableWorldRendering;
        bWorldRenderingSuspended = false;
    }
}

void UTNWKCoverSubsystem::PushPresentation(double Now)
{
    const float Alpha = Stack.GetRequestedAlpha();
    LastPushedAlpha = Alpha;

    if (!Overlay.IsValid())
    {
        return;
    }

    if (ShownRevision != Stack.GetDisplayRevision())
    {
        ShownRevision = Stack.GetDisplayRevision();
        const FTNWKCoverCard& Card = Stack.GetDisplayedCard();
        const FLinearColor Ground = Card.IsPaper() ? TNWKCoverLayout::Paper() : TNWKCoverLayout::Scrim();
        const UTNWKCoverStyle* Resolved = Style != nullptr ? Style.Get() : GetDefault<UTNWKCoverStyle>();
        const float Blend = bReducedMotion ? Resolved->ReducedMotionFadeSeconds : Resolved->CardFadeInSeconds;
        Overlay->SetContent(BuildContent(Card, Stack.GetDisplayedToken()), Ground, Blend);
    }

    const bool bNoticeUp = ActiveNotice.IsSet() && NoticeWidget.IsValid();
    Overlay->SetVisibility(Stack.IsActive()
        ? (bNoticeUp ? EVisibility::Visible : EVisibility::HitTestInvisible)
        : EVisibility::Collapsed);
    Overlay->SetFadeAlpha(Alpha);
}

TSharedRef<SWidget> UTNWKCoverSubsystem::BuildContent(const FTNWKCoverCard& Card, FTNWKCoverToken Token)
{
    if (Card.Kind == ETNWKCoverCardKind::Notice && ActiveNotice.IsSet() && ActiveNotice->Token == Token && !Card.bHideContent)
    {
        bool bController = true;
        if (const UGameInstance* Instance = GetGameInstance())
        {
            if (const UTNWKPlatformSubsystem* Platform = Instance->GetSubsystem<UTNWKPlatformSubsystem>())
            {
                bController = Platform->GetInputDevice() != ETNWKInputDevice::KeyboardMouse;
                // Until the platform tracks the device itself, the play HUD knows what the player last used.
                const UTNWKPlayHudSubsystem* Hud = Instance->GetSubsystem<UTNWKPlayHudSubsystem>();
                if (Hud && Platform->GetInputDevice() == ETNWKInputDevice::Unknown)
                {
                    bController = Hud->IsUsingGamepad();
                }
            }
        }

        TWeakObjectPtr<UTNWKCoverSubsystem> WeakThis(this);
        SAssignNew(NoticeWidget, STNWKNoticeScreen)
            .Request(ActiveNotice->Request)
            .Visuals(Visuals)
            .UseControllerSymbols(bController)
            .IsArmed_Lambda([WeakThis]() { return WeakThis.IsValid() && WeakThis->IsNoticeArmed(); })
            .OnAnswered_Lambda([WeakThis, Token](ETNWKNoticeAnswer Answer)
            {
                if (UTNWKCoverSubsystem* Self = WeakThis.Get())
                {
                    Self->HandleNoticeAnswer(Token, Answer);
                }
            });

        if (Stack.IsCovered())
        {
            TakeInputForNotice();
        }
        return NoticeWidget.ToSharedRef();
    }

    NoticeWidget.Reset();
    return SNew(STNWKCoverCard)
        .Card(Card)
        .Visuals(Visuals);
}

bool UTNWKCoverSubsystem::IsNoticeArmed() const
{
    if (!ActiveNotice.IsSet() || ActiveNotice->CoveredAt < 0.0)
    {
        return false;
    }
    const UTNWKCoverStyle* Resolved = Style != nullptr ? Style.Get() : GetDefault<UTNWKCoverStyle>();
    return NowSeconds() - ActiveNotice->CoveredAt >= Resolved->NoticeArmSeconds;
}

void UTNWKCoverSubsystem::TakeInputForNotice()
{
    if (!NoticeWidget.IsValid() || !FSlateApplication::IsInitialized())
    {
        return;
    }

    UGameInstance* Instance = GetGameInstance();
    APlayerController* Controller = Instance != nullptr ? Instance->GetFirstLocalPlayerController() : nullptr;
    if (Controller != nullptr)
    {
        if (!bInputTaken)
        {
            bSavedShowMouseCursor = Controller->bShowMouseCursor != 0;
        }
        FInputModeUIOnly Mode;
        Mode.SetWidgetToFocus(NoticeWidget);
        Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        Controller->SetInputMode(Mode);
        Controller->SetShowMouseCursor(true);
    }
    FSlateApplication::Get().SetAllUserFocus(NoticeWidget, EFocusCause::SetDirectly);
    bInputTaken = true;
}

void UTNWKCoverSubsystem::RestoreInput()
{
    if (!bInputTaken)
    {
        return;
    }
    bInputTaken = false;

    // TEMP: hands input back to play directly. The input layer (US-ENG-05) should own mode changes once it lands.
    UGameInstance* Instance = GetGameInstance();
    if (APlayerController* Controller = Instance != nullptr ? Instance->GetFirstLocalPlayerController() : nullptr)
    {
        Controller->SetInputMode(FInputModeGameOnly());
        Controller->SetShowMouseCursor(bSavedShowMouseCursor);
    }
    if (FSlateApplication::IsInitialized())
    {
        FSlateApplication::Get().SetAllUserFocusToGameViewport();
    }
}

void UTNWKCoverSubsystem::HandleNoticeAnswer(FTNWKCoverToken Token, ETNWKNoticeAnswer Answer)
{
    if (!ActiveNotice.IsSet() || ActiveNotice->Token != Token)
    {
        return;
    }

    FActiveNotice Notice = MoveTemp(ActiveNotice.GetValue());
    ActiveNotice.Reset();

    // Keep the paper, drop the text, so nothing else can be pressed while the caller decides.
    FTNWKCoverCard Answered;
    Answered.Kind = ETNWKCoverCardKind::Notice;
    Answered.bHideContent = true;
    Stack.UpdateCard(Token, Answered);
    Stack.MarkPlayerAnswered(Token, NowSeconds());
    RestoreInput();

    UE_LOG(LogTNWKCover, Log, TEXT("Notice for %s answered %s"), *Notice.Request.MissionId.ToString(),
        Answer == ETNWKNoticeAnswer::Continue ? TEXT("Continue") : TEXT("NotYet"));

    if (Answer == ETNWKNoticeAnswer::NotYet)
    {
        // Control returns within the 300 ms reveal (US-UI-04 criterion 5: within 1 s). Nothing in the story changes.
        Stack.EndWhenReady(Token);
    }
    Notice.Callback.ExecuteIfBound(Answer, Token);
    EnsureTicking();
}

void UTNWKCoverSubsystem::FlushEvents()
{
    for (const FTNWKCoverEvent& Event : Stack.ConsumeEvents())
    {
        switch (Event.Type)
        {
        case ETNWKCoverEventType::Overrun:
        {
            TArray<FString> Names;
            for (const FName& Name : Event.PendingWork)
            {
                Names.Add(Name.ToString());
            }
            UE_LOG(LogTNWKCover, Warning, TEXT("CoverOverrun token=%d reason=%s covered=%.2fs limit=%.2fs pending=[%s]"),
                Event.Token.Id, TNWKCover::ReasonName(Event.Reason), Event.CoveredSeconds, Event.HoldLimitSeconds,
                *FString::Join(Names, TEXT(", ")));
            break;
        }
        case ETNWKCoverEventType::Stale:
            UE_LOG(LogTNWKCover, Warning, TEXT("CoverStale token=%d reason=%s: no EndCoverWhenReady and no work for %.1fs"),
                Event.Token.Id, TNWKCover::ReasonName(Event.Reason), Event.CoveredSeconds);
            break;
        case ETNWKCoverEventType::Covered:
            UE_LOG(LogTNWKCover, Verbose, TEXT("Covered token=%d reason=%s"), Event.Token.Id, TNWKCover::ReasonName(Event.Reason));
            if (ActiveNotice.IsSet() && ActiveNotice->Token == Event.Token)
            {
                ActiveNotice->CoveredAt = Event.Time;
                TakeInputForNotice();
            }
            break;
        case ETNWKCoverEventType::Released:
            UE_LOG(LogTNWKCover, Verbose, TEXT("Released token=%d reason=%s after %.2fs covered"), Event.Token.Id,
                TNWKCover::ReasonName(Event.Reason), Event.CoveredSeconds);
            break;
        default:
            break;
        }
        OnCoverEvent.Broadcast(Event);
    }

    for (FTNWKCoverRecord& Record : Stack.ConsumeRecords())
    {
        if (RecentRecords.Num() >= TNWKCoverSubsystemPrivate::RecordHistory)
        {
            RecentRecords.RemoveAt(0, 1, EAllowShrinking::No);
        }
        OnCoverRecorded.Broadcast(Record);
        RecentRecords.Add(MoveTemp(Record));
    }
}
