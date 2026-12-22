#include "Subtitles/TNWKSubtitleSubsystem.h"

#include "Conversation/TNWKConversationDirector.h"
#include "Conversation/TNWKConversationScheduler.h"
#include "Conversation/TNWKConversationTypes.h"
#include "Cover/TNWKCoverStyle.h"
#include "Cover/TNWKCoverVisuals.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Subtitles/STNWKSubtitleOverlay.h"
#include "Subtitles/TNWKSubtitleLayout.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKSubtitles, Log, All);

namespace TNWKSubtitleSubsystemPrivate
{
    /** Confirm shows a 5 px underline for 100 ms before the panel closes (DESIGN.md §4, Dialogue choice). */
    static constexpr double ConfirmFlashSeconds = 0.1;

    static ETNWKSubtitleLineEnd ToLineEnd(ETNWKLineEndReason Reason)
    {
        switch (Reason)
        {
        case ETNWKLineEndReason::Interrupted: return ETNWKSubtitleLineEnd::Interrupted;
        case ETNWKLineEndReason::Stopped:     return ETNWKSubtitleLineEnd::Stopped;
        default:                              return ETNWKSubtitleLineEnd::Completed;
        }
    }

    static int64 KeyOf(const FTNWKConversationHandle& Handle)
    {
        return UTNWKSubtitleSubsystem::MakeConversationKey(Handle.Index, Handle.Serial);
    }
}

int64 UTNWKSubtitleSubsystem::MakeConversationKey(int32 HandleIndex, int32 HandleSerial)
{
    return (static_cast<int64>(HandleIndex) << 32) | static_cast<int64>(static_cast<uint32>(HandleSerial));
}

void UTNWKSubtitleSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    Visuals = MakeShared<FTNWKCoverVisuals>();
    const UTNWKCoverStyle* Style = GetDefault<UTNWKCoverStyle>();
    // Fonts are resolved and kept alive by UTNWKCoverSubsystem when imported; until then the engine face is used.
    Visuals->InitFromStyle(*Style, nullptr, nullptr, nullptr);

    WorldActorsHandle = FWorldDelegates::OnWorldInitializedActors.AddUObject(this, &UTNWKSubtitleSubsystem::OnWorldActorsInitialized);
    WorldTearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &UTNWKSubtitleSubsystem::OnWorldBeginTearDown);
}

void UTNWKSubtitleSubsystem::Deinitialize()
{
    FWorldDelegates::OnWorldInitializedActors.Remove(WorldActorsHandle);
    FWorldDelegates::OnWorldBeginTearDown.Remove(WorldTearDownHandle);

    if (TickerHandle.IsValid())
    {
        FTSTicker::RemoveTicker(TickerHandle);
        TickerHandle.Reset();
    }
    UnbindDirector();
    ActiveChoice.Reset();
    RemoveOverlay();
    Model.Reset();
    Super::Deinitialize();
}

double UTNWKSubtitleSubsystem::NowSeconds() const
{
    return FPlatformTime::Seconds();
}

void UTNWKSubtitleSubsystem::OnWorldActorsInitialized(const FActorsInitializedParams& Params)
{
    UWorld* World = Params.World;
    if (World == nullptr || !World->IsGameWorld() || World->GetGameInstance() != GetGameInstance())
    {
        return;
    }
    if (UTNWKConversationDirector* Director = UTNWKConversationDirector::Get(World))
    {
        BindToDirector(Director);
    }
}

void UTNWKSubtitleSubsystem::OnWorldBeginTearDown(UWorld* World)
{
    if (World != nullptr && BoundWorld.Get() == World)
    {
        // The director is still alive here; its scheduler is destroyed when the world's subsystems deinitialise.
        bInWorldTearDown = true;
        UnbindDirector();
        bInWorldTearDown = false;
        Model.Reset();
        if (ActiveChoice.IsSet())
        {
            FinishCloseChoice();
        }
        PushCards();
    }
}

bool UTNWKSubtitleSubsystem::IsBoundToDirector() const
{
    return BoundDirector.IsValid();
}

void UTNWKSubtitleSubsystem::BindToDirector(UTNWKConversationDirector* Director)
{
    using namespace TNWKSubtitleSubsystemPrivate;

    UnbindDirector();
    if (Director == nullptr)
    {
        return;
    }

    FTNWKConversationScheduler& Scheduler = Director->GetScheduler();
    TWeakObjectPtr<UTNWKConversationDirector> WeakDirector(Director);

    SubtitleHandle = Scheduler.OnSubtitle.AddWeakLambda(this, [this](const FTNWKSubtitleEvent& Event)
    {
        FTNWKSubtitleLine Line;
        Line.ConversationKey = KeyOf(Event.Handle);
        Line.LineId = Event.LineId;
        Line.Speaker = Event.Speaker;
        Line.Text = Event.Text;
        Line.DurationSeconds = Event.DurationSeconds;
        Line.Channel = Event.Channel == ETNWKSubtitleChannel::Background
            ? ETNWKSubtitleChannelUI::Background : ETNWKSubtitleChannelUI::Focus;
        HandleLineStarted(Line);
    });

    LineEndedHandle = Scheduler.OnLineEnded.AddWeakLambda(this, [this](const FTNWKLineEvent& Event)
    {
        HandleLineEnded(KeyOf(Event.Handle), Event.LineId, ToLineEnd(Event.EndReason));
    });

    ChoiceOfferedHandle = Scheduler.OnChoiceOffered.AddWeakLambda(this, [this, WeakDirector](const FTNWKChoiceOfferedEvent& Event)
    {
        FTNWKChoiceRequest Request;
        Request.ConversationKey = KeyOf(Event.Handle);
        Request.ChoiceId = Event.ChoiceId;
        Request.MissionId = Event.MissionId;
        Request.TimeoutSeconds = Event.TimeoutSeconds;
        for (int32 Index = 0; Index < Event.Options.Num(); ++Index)
        {
            FTNWKChoiceOptionUI& Option = Request.Options.AddDefaulted_GetRef();
            Option.OptionIndex = Index;
            Option.LineId = Event.Options[Index].LineId;
            Option.Text = Event.Options[Index].Text;
        }

        const FTNWKConversationHandle Handle = Event.Handle;
        OfferChoice(Request, FTNWKOnChoiceConfirmed::CreateLambda([WeakDirector, Handle](int64, int32 OptionIndex)
        {
            if (UTNWKConversationDirector* Live = WeakDirector.Get())
            {
                // The director, not the interface, passes the answer to the mission runtime's choose.
                Live->SelectChoice(Handle, OptionIndex);
            }
        }));
    });

    ChoiceResolvedHandle = Scheduler.OnChoiceResolved.AddWeakLambda(this, [this](const FTNWKChoiceResolvedEvent& Event)
    {
        CloseChoice(KeyOf(Event.Handle));
    });

    ConversationEndedHandle = Scheduler.OnEnded.AddWeakLambda(this, [this](const FTNWKConversationEndEvent& Event)
    {
        HandleConversationEnded(KeyOf(Event.Handle));
    });

    BoundDirector = Director;
    BoundWorld = Director->GetWorld();
    UE_LOG(LogTNWKSubtitles, Log, TEXT("Subtitles bound to the conversation director of %s"), *GetNameSafe(BoundWorld.Get()));
}

void UTNWKSubtitleSubsystem::UnbindDirector()
{
    UTNWKConversationDirector* Director = BoundDirector.Get();
    UWorld* World = BoundWorld.Get();
    // The scheduler exists while the world is live, and still during OnWorldBeginTearDown (subsystems deinitialise
    // later). Anywhere else in a teardown it may be gone, and its delegates with it, so only drop the handles.
    if (Director != nullptr && World != nullptr && (!World->bIsTearingDown || bInWorldTearDown))
    {
        FTNWKConversationScheduler& Scheduler = Director->GetScheduler();
        Scheduler.OnSubtitle.Remove(SubtitleHandle);
        Scheduler.OnLineEnded.Remove(LineEndedHandle);
        Scheduler.OnChoiceOffered.Remove(ChoiceOfferedHandle);
        Scheduler.OnChoiceResolved.Remove(ChoiceResolvedHandle);
        Scheduler.OnEnded.Remove(ConversationEndedHandle);
    }
    SubtitleHandle.Reset();
    LineEndedHandle.Reset();
    ChoiceOfferedHandle.Reset();
    ChoiceResolvedHandle.Reset();
    ConversationEndedHandle.Reset();
    BoundDirector.Reset();
    BoundWorld.Reset();
}

void UTNWKSubtitleSubsystem::HandleLineStarted(const FTNWKSubtitleLine& Line)
{
    Model.StartLine(Line, NowSeconds());
    EnsureOverlay();
    PushCards();
    EnsureTicking();
}

void UTNWKSubtitleSubsystem::HandleLineEnded(int64 ConversationKey, FName LineId, ETNWKSubtitleLineEnd Reason)
{
    Model.EndLine(ConversationKey, LineId, Reason, NowSeconds());
    PushCards();
}

void UTNWKSubtitleSubsystem::HandleConversationEnded(int64 ConversationKey)
{
    Model.EndConversation(ConversationKey);
    if (ActiveChoice.IsSet() && ActiveChoice->Request.ConversationKey == ConversationKey)
    {
        CloseChoice(ConversationKey);
    }
    PushCards();
}

void UTNWKSubtitleSubsystem::ClearCaptions()
{
    if (Model.ClearCaptions()) { PushCards(); }
}

void UTNWKSubtitleSubsystem::ShowCaption(FName CaptionId, const FText& Text, float DurationSeconds)
{
    if (Model.ShowCaption(CaptionId, Text, NowSeconds(), DurationSeconds))
    {
        EnsureOverlay();
        PushCards();
        EnsureTicking();
    }
}

void UTNWKSubtitleSubsystem::OfferChoice(const FTNWKChoiceRequest& Request, FTNWKOnChoiceConfirmed OnConfirmed)
{
    FActiveChoice Choice;
    Choice.Request = Request;
    Choice.OnConfirmed = OnConfirmed;

    if (Choice.Request.Options.Num() > 3)
    {
        UE_LOG(LogTNWKSubtitles, Error, TEXT("Choice %s offers %d options; DLG-11 allows three. Showing the first three."),
            *Request.ChoiceId.ToString(), Request.Options.Num());
        Choice.Request.Options.SetNum(3);
    }
    if (Request.TimeoutSeconds > 0.0f)
    {
        // The interface never shows a timer (DESIGN.md §7). A timed set where timers are forbidden is a data error.
        if (TNWKSubtitleLayout::IsUntimedChoiceMission(Request.MissionId))
        {
            UE_LOG(LogTNWKSubtitles, Error, TEXT("Choice %s in %s has a %.1fs timeout; choices there must never be timed (DLG-11)."),
                *Request.ChoiceId.ToString(), *Request.MissionId.ToString(), Request.TimeoutSeconds);
        }
        else
        {
            UE_LOG(LogTNWKSubtitles, Warning, TEXT("Choice %s has a %.1fs timeout; no timer is shown."),
                *Request.ChoiceId.ToString(), Request.TimeoutSeconds);
        }
    }
    if (Choice.Request.Options.Num() == 0)
    {
        return;
    }

    ActiveChoice = MoveTemp(Choice);
    if (EnsureOverlay())
    {
        PushChoice();
        if (FSlateApplication::IsInitialized())
        {
            // Keys the panel does not use (movement, the camera) still bubble up to the game viewport.
            FSlateApplication::Get().SetAllUserFocus(Overlay, EFocusCause::SetDirectly);
            bFocusTaken = true;
        }
    }
    EnsureTicking();
}

void UTNWKSubtitleSubsystem::CloseChoice(int64 ConversationKey)
{
    if (!ActiveChoice.IsSet() || (ConversationKey != 0 && ActiveChoice->Request.ConversationKey != ConversationKey))
    {
        return;
    }
    const double Now = NowSeconds();
    if (ActiveChoice->ConfirmedAt >= 0.0 && Now - ActiveChoice->ConfirmedAt < TNWKSubtitleSubsystemPrivate::ConfirmFlashSeconds)
    {
        ActiveChoice->CloseAt = ActiveChoice->ConfirmedAt + TNWKSubtitleSubsystemPrivate::ConfirmFlashSeconds;
        EnsureTicking();
        return;
    }
    FinishCloseChoice();
}

void UTNWKSubtitleSubsystem::FinishCloseChoice()
{
    ActiveChoice.Reset();
    if (Overlay.IsValid())
    {
        Overlay->ClearChoice();
    }
    if (bFocusTaken && FSlateApplication::IsInitialized())
    {
        FSlateApplication::Get().SetAllUserFocusToGameViewport();
    }
    bFocusTaken = false;
}

int32 UTNWKSubtitleSubsystem::GetSelectedChoiceRow() const
{
    return ActiveChoice.IsSet() ? ActiveChoice->Selected : INDEX_NONE;
}

void UTNWKSubtitleSubsystem::MoveChoiceSelection(int32 Delta, bool bFromNavigation)
{
    if (!ActiveChoice.IsSet() || ActiveChoice->ConfirmedRow != INDEX_NONE)
    {
        return;
    }
    const int32 Count = ActiveChoice->Request.Options.Num();
    // No wrap: the list is short, and stopping at the ends is the plain behaviour.
    ActiveChoice->Selected = FMath::Clamp(ActiveChoice->Selected + Delta, 0, Count - 1);
    ActiveChoice->bFromNavigation = bFromNavigation;
    PushSelection();
}

void UTNWKSubtitleSubsystem::ConfirmChoice()
{
    if (ActiveChoice.IsSet())
    {
        ConfirmChoiceRow(ActiveChoice->Selected);
    }
}

void UTNWKSubtitleSubsystem::ConfirmChoiceRow(int32 Row)
{
    if (!ActiveChoice.IsSet() || ActiveChoice->ConfirmedRow != INDEX_NONE || !ActiveChoice->Request.Options.IsValidIndex(Row))
    {
        return;
    }
    ActiveChoice->Selected = Row;
    ActiveChoice->ConfirmedRow = Row;
    ActiveChoice->ConfirmedAt = NowSeconds();
    PushSelection();

    // No rumble on selection or confirmation (DESIGN.md §4, Controller feedback): nothing here touches the pad.
    const int64 Key = ActiveChoice->Request.ConversationKey;
    const int32 OptionIndex = ActiveChoice->Request.Options[Row].OptionIndex;
    FTNWKOnChoiceConfirmed Callback = ActiveChoice->OnConfirmed;
    Callback.ExecuteIfBound(Key, OptionIndex);
    EnsureTicking();
}

void UTNWKSubtitleSubsystem::SetSubtitlesEnabled(bool bEnabled)
{
    Model.SetSubtitlesEnabled(bEnabled);
    PushCards();
}

void UTNWKSubtitleSubsystem::SetCaptionsEnabled(bool bEnabled)
{
    Model.SetCaptionsEnabled(bEnabled);
    PushCards();
}

void UTNWKSubtitleSubsystem::SetSubtitleSize(ETNWKSubtitleSize Size)
{
    Model.SetSize(Size);
    PushCards();
}

void UTNWKSubtitleSubsystem::SetScrimOpacity(ETNWKSubtitleScrim Opacity)
{
    ScrimSetting = Opacity;
    PushedRevision = MAX_uint32;
    PushCards();
    PushChoice();
}

void UTNWKSubtitleSubsystem::SetScrimRaised(bool bRaised)
{
    if (bScrimRaised != bRaised)
    {
        bScrimRaised = bRaised;
        PushedRevision = MAX_uint32;
        PushCards();
        PushChoice();
    }
}

void UTNWKSubtitleSubsystem::SetShowBackgroundConversation(bool bEnabled)
{
    Model.SetShowBackground(bEnabled);
    PushCards();
}

void UTNWKSubtitleSubsystem::SetWideHudMargin(bool bWide)
{
    Visuals->bWideHudMargin = bWide;
}

float UTNWKSubtitleSubsystem::CurrentScrimAlpha() const
{
    return TNWKSubtitleLayout::ScrimAlpha(ScrimSetting, bScrimRaised);
}

void UTNWKSubtitleSubsystem::EnsureTicking()
{
    if (!TickerHandle.IsValid())
    {
        TickerHandle = FTSTicker::GetCoreTicker().AddTicker(
            FTickerDelegate::CreateUObject(this, &UTNWKSubtitleSubsystem::TickSubtitles), 0.0f);
    }
}

bool UTNWKSubtitleSubsystem::TickSubtitles(float DeltaSeconds)
{
    const double Now = NowSeconds();
    Model.Tick(Now);
    PushCards();

    if (ActiveChoice.IsSet() && ActiveChoice->CloseAt >= 0.0 && Now >= ActiveChoice->CloseAt)
    {
        FinishCloseChoice();
    }

    // Idle costs nothing: the ticker stops when no card or choice is up.
    if (Model.GetCardCount() == 0 && !ActiveChoice.IsSet())
    {
        TickerHandle.Reset();
        return false;
    }
    return true;
}

bool UTNWKSubtitleSubsystem::EnsureOverlay()
{
    if (Overlay.IsValid())
    {
        return true;
    }
    if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized())
    {
        return false;
    }
    UGameInstance* Instance = GetGameInstance();
    UGameViewportClient* Viewport = Instance != nullptr ? Instance->GetGameViewportClient() : nullptr;
    if (Viewport == nullptr)
    {
        return false;
    }

    TWeakObjectPtr<UTNWKSubtitleSubsystem> WeakThis(this);
    SAssignNew(Overlay, STNWKSubtitleOverlay)
        .Visuals(Visuals)
        .OnChoiceHovered_Lambda([WeakThis](int32 Row)
        {
            if (UTNWKSubtitleSubsystem* Self = WeakThis.Get())
            {
                if (Self->ActiveChoice.IsSet() && Self->ActiveChoice->ConfirmedRow == INDEX_NONE)
                {
                    // Hover looks identical to selection, so mouse, keys and pad look the same (DESIGN.md §4).
                    Self->ActiveChoice->Selected = Row;
                    Self->ActiveChoice->bFromNavigation = false;
                    Self->PushSelection();
                }
            }
        })
        .OnChoiceConfirmed_Lambda([WeakThis](int32 Row)
        {
            if (UTNWKSubtitleSubsystem* Self = WeakThis.Get())
            {
                Self->ConfirmChoiceRow(Row);
            }
        })
        .OnChoiceMoved_Lambda([WeakThis](int32 Delta)
        {
            if (UTNWKSubtitleSubsystem* Self = WeakThis.Get())
            {
                Self->MoveChoiceSelection(Delta, true);
            }
        })
        .IsUseKey([WeakThis](const FKey& Key) { return WeakThis.IsValid() && WeakThis->UseKeys.Contains(Key); });

    Viewport->AddViewportWidgetContent(Overlay.ToSharedRef(), ViewportZOrder);
    OverlayViewport = Viewport;
    PushedRevision = MAX_uint32;
    return true;
}

void UTNWKSubtitleSubsystem::RemoveOverlay()
{
    if (Overlay.IsValid())
    {
        if (UGameViewportClient* Viewport = OverlayViewport.Get())
        {
            Viewport->RemoveViewportWidgetContent(Overlay.ToSharedRef());
        }
    }
    Overlay.Reset();
    OverlayViewport.Reset();
}

void UTNWKSubtitleSubsystem::PushCards()
{
    if (!Overlay.IsValid() || PushedRevision == Model.GetRevision())
    {
        return;
    }
    PushedRevision = Model.GetRevision();
    Overlay->SetCards(Model.GetVisibleCards(), TNWKSubtitleLayout::SubtitlePx(Model.GetSize()), CurrentScrimAlpha());
}

void UTNWKSubtitleSubsystem::PushChoice()
{
    if (!Overlay.IsValid())
    {
        return;
    }
    if (!ActiveChoice.IsSet())
    {
        Overlay->ClearChoice();
        return;
    }
    Overlay->SetChoice(ActiveChoice->Request.Options, CurrentScrimAlpha());
    PushSelection();
}

void UTNWKSubtitleSubsystem::PushSelection()
{
    if (Overlay.IsValid() && ActiveChoice.IsSet())
    {
        Overlay->SetSelection(ActiveChoice->Selected, ActiveChoice->ConfirmedRow, ActiveChoice->bFromNavigation);
    }
}
