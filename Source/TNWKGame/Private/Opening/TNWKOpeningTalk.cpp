// The Names We Keep: unofficial fan concept. Small talk: on a free day Amos can walk up to anyone in Mercy and pass the time.
// The conversations are the writers' (docs/SMALL_TALK.md, by way of lines.json); nothing said here changes anything.

#include "Opening/TNWKOpeningDirector.h"

#include "Camera/PlayerCameraManager.h"
#include "Player/TNWKCameraComfortSettings.h"
#include "Conversation/TNWKConversationDirector.h"
#include "Dom/JsonObject.h"
#include "FreeRoam/TNWKFreeRoamDirector.h"
#include "Lines/TNWKLinesJsonProvider.h"
#include "Misc/FileHelper.h"
#include "Opening/TNWKGreybox.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKFocusTargetComponent.h"
#include "Player/TNWKInteractionFocusComponent.h"
#include "Player/TNWKGameplayCameraComponent.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Subtitles/TNWKSubtitleSubsystem.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

#define LOCTEXT_NAMESPACE "TNWKOpeningTalk"

namespace
{
    /** Walk further off than this and the talk is over. */
    constexpr double EarshotCm = 700.0;
    constexpr float TalkRangeCm = 220.0f;
}

void ATNWKOpeningDirector::SetupSmallTalk()
{
    FString Text;
    TSharedPtr<FJsonObject> Root;
    if (!FFileHelper::LoadFileToString(Text, *FTNWKLinesJsonProvider::DefaultPath()) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root)
    {
        Problem(TEXT("the small talk could not be read"));
        return;
    }
    const TArray<TSharedPtr<FJsonValue>>* Listed = nullptr;
    Root->TryGetArrayField(TEXT("talks"), Listed);
    for (const TSharedPtr<FJsonValue>& Each : Listed ? *Listed : TArray<TSharedPtr<FJsonValue>>())
    {
        const TSharedPtr<FJsonObject>& From = Each->AsObject();
        FString With, After;
        TArray<FString> Lines;
        if (!From || !From->TryGetStringField(TEXT("with"), With) || !From->TryGetStringArrayField(TEXT("lines"), Lines) || Lines.IsEmpty()) { continue; }
        FSmallTalk& Talk = SmallTalks.AddDefaulted_GetRef();
        Talk.With = FName(With);
        if (From->TryGetStringField(TEXT("after"), After)) { Talk.After = FName(After); }
        for (const FString& Line : Lines) { Talk.Lines.Add(FName(Line)); }
    }
    for (const FSmallTalk& Talk : SmallTalks)
    {
        ATNWKGreyboxPerson* Someone = Person(Talk.With);
        if (!Someone || Ears.Contains(Talk.With)) { continue; }
        UTNWKFocusTargetComponent* Ear = NewObject<UTNWKFocusTargetComponent>(Someone);
        Ear->InteractableId = FName(*FString::Printf(TEXT("talk_%s"), *Talk.With.ToString()));
        Ear->Kind = ETNWKFocusKind::Person;
        Ear->Range = TalkRangeCm;
        Ear->ConeHalfAngleDeg = 180.0f;
        Ear->Priority = -0.5f; // Anything the story wants done here comes first.
        Ear->SetupAttachment(Someone->GetRootComponent());
        Ear->SetRelativeLocation(FVector(0, 0, 100));
        Ear->SetFocusEnabled(false);
        Ear->RegisterComponent();
        Ears.Add(Talk.With, Ear);
    }
}

/** The first conversation with them that hasn't been heard and whose time has come; after those, what they say when nothing is new. */
const ATNWKOpeningDirector::FSmallTalk* ATNWKOpeningDirector::NextTalk(FName With) const
{
    const FStoryWorld& World = Story->GetJournalState()->World();
    const FSmallTalk* Again = nullptr;
    for (const FSmallTalk& Talk : SmallTalks)
    {
        if (Talk.With != With) { continue; }
        if (Talk.After.IsNone()) { Again = &Talk; }
        else if (!TalksHeard.Contains(Talk.Lines[0]) && World.Status(Talk.After) == EStoryMissionStatus::Complete) { return &Talk; }
    }
    return Again;
}

bool ATNWKOpeningDirector::StartChat(FName With)
{
    ATNWKGreyboxPerson* Someone = Person(With);
    const FSmallTalk* Next = NextTalk(With);
    if (!Someone || !Next || IsTalking(ChatHandle) || IsTalking(LatestTalk)) { return false; }
    ChatHandle = Talk(Next->Lines);
    if (!ChatHandle.IsValid()) { return false; }
    ChatWith = With;
    ChatFor = 0.0f;
    if (!Next->After.IsNone()) { TalksHeard.Add(Next->Lines[0]); }
    Someone->StandStill();
    Someone->LookAt(Player());
    return true;
}

void ATNWKOpeningDirector::EndChat()
{
    if (ChatWith.IsNone()) { return; }
    if (IsTalking(ChatHandle)) { Conversations->Stop(ChatHandle); }
    if (ATNWKGreyboxPerson* Someone = Person(ChatWith)) { Someone->LookAt(nullptr); }
    ChatWith = NAME_None;
    ChatRest = 0.8f;
}

bool ATNWKOpeningDirector::TickChat(float DeltaSeconds)
{
    ChatRest = FMath::Max(0.0f, ChatRest - DeltaSeconds);
    if (!ChatWith.IsNone())
    {
        const ATNWKGreyboxPerson* Someone = Person(ChatWith);
        if (!IsTalking(ChatHandle) || !Someone || FVector::Dist2D(Someone->GetActorLocation(), PlayerLocation()) > EarshotCm) { EndChat(); }
        else if ((ChatFor += DeltaSeconds) < 2.0f && !Input().HasLookInput() && Controller() && Controller()->PlayerCameraManager && UTNWKCameraComfortSettings::Get()->GetComfort().bAutoRecentre)
        {
            // Round to Amos's shoulder, so he doesn't stand in front of whoever he is talking to.
            const float Now = static_cast<float>(Controller()->PlayerCameraManager->GetCameraRotation().Yaw);
            const float Straight = static_cast<float>((Someone->GetActorLocation() - PlayerLocation()).Rotation().Yaw);
            const float Off = FMath::FindDeltaAngleDegrees(Straight, Now);
            const float Want = Off < 0.0f ? -34.0f : 34.0f;
            if (FMath::Abs(Off) < 32.0f)
            {
                FTNWKPlayerInputFrame Turn;
                Turn.bInvertAlreadyApplied = true;
                Turn.LookMouseDegrees.X = FMath::Clamp((Want - Off) * 2.2f, -55.0f, 55.0f) * DeltaSeconds;
                Player()->GetGameplayCamera()->AddLookInput(Turn);
            }
        }
    }
    const bool bFree = ChatWith.IsNone() && ChatRest <= 0.0f && bHasControl && !Player()->GetHorse() && Roam->GetActiveActivity().IsNone() && Roam->GetCarrying().IsNone()
        && !Subtitles->IsChoiceOpen() && !IsTalking(LatestTalk) && AutoOption == INDEX_NONE;
    for (const TPair<FName, TObjectPtr<UTNWKFocusTargetComponent>>& Ear : Ears)
    {
        const ATNWKGreyboxPerson* Someone = Person(Ear.Key);
        if (Ear.Value) { Ear.Value->SetFocusEnabled(bFree && Ear.Key != ChatHeldBy && Someone && !Someone->IsHidden() && !Someone->IsSeated()); }
    }
    if (!bFree) { return false; }

    const UTNWKFocusTargetComponent* Focused = Player()->GetFocus()->GetFocusedTarget();
    for (const TPair<FName, TObjectPtr<UTNWKFocusTargetComponent>>& Ear : Ears)
    {
        if (!Focused || Ear.Value != Focused) { continue; }
        if (Input().bPrimaryPressed && StartChat(Ear.Key)) { return true; }
        FTNWKPlayPrompt Prompt;
        Prompt.Verb = ChatVerb(Ear.Key);
        Hud->SetPrompt(Prompt);
        return true;
    }
    return false;
}

FText ATNWKOpeningDirector::ChatVerb(FName With) const
{
    const ATNWKGreyboxPerson* Someone = Person(With);
    return FText::Format(LOCTEXT("TalkTo", "Talk to {0}"), Someone ? Someone->GetDisplayName() : FText::GetEmpty());
}

/** The prompt is ours to take down only if it is one we put up. */
void ATNWKOpeningDirector::ClearChatPrompt()
{
    const TOptional<FTNWKPlayPrompt>& Up = Hud->GetPrompt();
    if (!Up.IsSet()) { return; }
    for (const TPair<FName, TObjectPtr<UTNWKFocusTargetComponent>>& Ear : Ears)
    {
        if (Up->Verb.EqualTo(ChatVerb(Ear.Key))) { Hud->ClearPrompt(); return; }
    }
}

#undef LOCTEXT_NAMESPACE
