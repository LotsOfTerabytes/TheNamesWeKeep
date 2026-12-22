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
    constexpr float TalkRangeCm = 240.0f;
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
        if (FString As; From->TryGetStringField(TEXT("as"), As)) { Talk.As = FName(As); }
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

/** The newest conversation with them that hasn't been heard; after those, what they say when nothing is new. Old talk lapses: nobody jokes about April in a hard autumn. */
const ATNWKOpeningDirector::FSmallTalk* ATNWKOpeningDirector::NextTalk(FName With) const
{
    constexpr int32 Lapses = 5; // Missions.
    const TArrayView<const FName> Told = PlayableMissions();
    int32 Latest = INDEX_NONE;
    for (int32 Index = 0; Index < Told.Num(); ++Index) { if (IsDone(Told[Index])) { Latest = Index; } }
    const FSmallTalk* Again = nullptr;
    const FSmallTalk* Best = nullptr;
    int32 BestAt = INDEX_NONE;
    for (const FSmallTalk& Talk : SmallTalks)
    {
        if (Talk.With != With || Talk.As != Lead) { continue; }
        if (Talk.After.IsNone())
        {
            Again = &Talk;
            continue;
        }
        const int32 At = Told.Find(Talk.After);
        if (At > BestAt && Latest - At <= Lapses && IsDone(Talk.After) && !TalksHeard.Contains(Talk.Lines[0]))
        {
            Best = &Talk;
            BestAt = At;
        }
    }
    return Best ? Best : Again;
}

/** Someone Amos has walked away from still finishes their phrase; that keeps nobody else from talking to him. */
bool ATNWKOpeningDirector::IsStoryTalking() const
{
    return !(LatestTalk == ChatHandle) && IsTalking(LatestTalk);
}

bool ATNWKOpeningDirector::StartChat(FName With)
{
    ATNWKGreyboxPerson* Someone = Person(With);
    const FSmallTalk* Next = NextTalk(With);
    if (!Someone || !Next || !ChatWith.IsNone() || IsStoryTalking()) { return false; }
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
    ChatRest = 0.5f;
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
        && !Subtitles->IsChoiceOpen() && !IsStoryTalking() && AutoOption == INDEX_NONE;
    for (const TPair<FName, TObjectPtr<UTNWKFocusTargetComponent>>& Ear : Ears)
    {
        ATNWKGreyboxPerson* Someone = Person(Ear.Key);
        if (Someone && Ear.Value && Ear.Value->GetAttachParent() != Someone->GetRootComponent())
        {
            // Seven years on, somebody older answers to the name.
            Ear.Value->AttachToComponent(Someone->GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
        }
        if (Ear.Value) { Ear.Value->SetFocusEnabled(bFree && !ChatHeldBy.Contains(Ear.Key) && Someone && !Someone->IsHidden() && !Someone->IsSeated()); }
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
        ChatPrompted = Ear.Key;
        return true;
    }
    return false;
}

FText ATNWKOpeningDirector::ChatVerb(FName With) const
{
    const ATNWKGreyboxPerson* Someone = Person(With);
    return FText::Format(LOCTEXT("TalkTo", "Talk to {0}"), Someone ? Someone->GetDisplayName() : FText::GetEmpty());
}

#if !UE_BUILD_SHIPPING
FString ATNWKOpeningDirector::DebugTalkState(FName With) const
{
    const ATNWKGreyboxPerson* Someone = Person(With);
    const UTNWKFocusTargetComponent* Focused = Player()->GetFocus()->GetFocusedTarget();
    return FString::Printf(TEXT("%.0f cm away, walking %d, seated %d, focus %s, rest %.2f, control %d, horse %d, activity %s, carrying %s, choice %d, latest talk going %d, held %d, chat with %s"),
        Someone ? FVector::Dist2D(Someone->GetActorLocation(), PlayerLocation()) : -1.0, Someone && Someone->IsWalking(), Someone && Someone->IsSeated(), Focused ? *Focused->InteractableId.ToString() : TEXT("none"),
        ChatRest, bHasControl, Player()->GetHorse() != nullptr, *Roam->GetActiveActivity().ToString(), *Roam->GetCarrying().ToString(), Subtitles->IsChoiceOpen(), IsTalking(LatestTalk), ChatHeldBy.Contains(With), *ChatWith.ToString());
}
#endif

/** The prompt is ours to take down only if it is one we put up. */
void ATNWKOpeningDirector::ClearChatPrompt()
{
    // Somebody with an errand to offer has the same words up, from the day's own step: those stay.
    if (ChatPrompted.IsNone()) { return; }
    if (const TOptional<FTNWKPlayPrompt>& Up = Hud->GetPrompt(); Up.IsSet() && Up->Verb.EqualTo(ChatVerb(ChatPrompted))) { Hud->ClearPrompt(); }
    ChatPrompted = NAME_None;
}

#undef LOCTEXT_NAMESPACE
