// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01).

#include "Scene/TNWKSceneSequencerAdaptor.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "MovieScene.h"
#include "MovieSceneSequencePlaybackSettings.h"
#include "MovieSceneSequencePlayer.h"
#include "Scene/TNWKSceneLog.h"

FTNWKSceneSequencerAdaptor::~FTNWKSceneSequencerAdaptor()
{
    Destroy();
}

bool FTNWKSceneSequencerAdaptor::Create(UWorld* World, ULevelSequence* InSequence)
{
    Destroy();
    if (!World || !InSequence)
    {
        return false;
    }

    FMovieSceneSequencePlaybackSettings Settings;
    Settings.bPauseAtEnd = true;

    ALevelSequenceActor* OutActor = nullptr;
    ULevelSequencePlayer* Player = ULevelSequencePlayer::CreateLevelSequencePlayer(World, InSequence, Settings, OutActor);
    if (!Player || !OutActor)
    {
        UE_LOG(LogTNWKScene, Error, TEXT("Could not create a sequence player for %s."), *InSequence->GetName());
        return false;
    }
    SequenceActor = OutActor;
    Sequence = InSequence;
    return true;
}

ULevelSequencePlayer* FTNWKSceneSequencerAdaptor::GetPlayer() const
{
    ALevelSequenceActor* Actor = SequenceActor.Get();
    return Actor ? Actor->GetSequencePlayer() : nullptr;
}

bool FTNWKSceneSequencerAdaptor::IsValid() const
{
    return GetPlayer() != nullptr;
}

void FTNWKSceneSequencerAdaptor::BindTag(FName BindingTag, AActor* Actor)
{
    ALevelSequenceActor* SeqActor = SequenceActor.Get();
    if (!SeqActor || !Actor || BindingTag.IsNone())
    {
        return;
    }
    TArray<AActor*> Actors;
    Actors.Add(Actor);
    SeqActor->SetBindingByTag(BindingTag, Actors, /*bAllowBindingsFromAsset*/ false);
}

void FTNWKSceneSequencerAdaptor::Play()
{
    if (ULevelSequencePlayer* Player = GetPlayer())
    {
        if (!Player->IsPlaying())
        {
            Player->Play();
        }
    }
}

void FTNWKSceneSequencerAdaptor::Pause()
{
    if (ULevelSequencePlayer* Player = GetPlayer())
    {
        if (Player->IsPlaying())
        {
            Player->Pause();
        }
    }
}

void FTNWKSceneSequencerAdaptor::JumpToSeconds(double Seconds)
{
    ULevelSequencePlayer* Player = GetPlayer();
    if (!Player)
    {
        return;
    }
    const FQualifiedFrameTime Start = Player->GetStartTime();
    const double Clamped = FMath::Clamp(Seconds, 0.0, GetDurationSeconds());

    FMovieSceneSequencePlaybackParams Params;
    Params.Frame = Start.Time + Start.Rate.AsFrameTime(Clamped);
    Params.PositionType = EMovieScenePositionType::Frame;
    Params.UpdateMethod = EUpdatePositionMethod::Jump;
    Player->SetPlaybackPosition(Params);
}

double FTNWKSceneSequencerAdaptor::GetCurrentSeconds() const
{
    ULevelSequencePlayer* Player = GetPlayer();
    if (!Player)
    {
        return 0.0;
    }
    const FQualifiedFrameTime Start = Player->GetStartTime();
    const FQualifiedFrameTime Current = Player->GetCurrentTime();
    return FMath::Max(0.0, Current.AsSeconds() - Start.AsSeconds());
}

double FTNWKSceneSequencerAdaptor::GetDurationSeconds() const
{
    ULevelSequencePlayer* Player = GetPlayer();
    return Player ? Player->GetDuration().AsSeconds() : 0.0;
}

bool FTNWKSceneSequencerAdaptor::IsAtEnd() const
{
    ULevelSequencePlayer* Player = GetPlayer();
    if (!Player)
    {
        return true;
    }
    const FQualifiedFrameTime Start = Player->GetStartTime();
    const double OneFrame = Start.Rate.AsInterval();
    return GetCurrentSeconds() >= GetDurationSeconds() - OneFrame;
}

bool FTNWKSceneSequencerAdaptor::IsFrameLocked() const
{
    const ULevelSequence* Seq = Sequence.Get();
    const UMovieScene* MovieScene = Seq ? Seq->GetMovieScene() : nullptr;
    return MovieScene && MovieScene->GetEvaluationType() == EMovieSceneEvaluationType::FrameLocked;
}

void FTNWKSceneSequencerAdaptor::Destroy()
{
    ALevelSequenceActor* SeqActor = SequenceActor.Get();
    SequenceActor.Reset();
    Sequence.Reset();
    if (!SeqActor)
    {
        return;
    }
    if (ULevelSequencePlayer* Player = SeqActor->GetSequencePlayer())
    {
        Player->Stop();
    }
    SeqActor->ResetBindings();
    UWorld* World = SeqActor->GetWorld();
    if (World && !World->bIsTearingDown)
    {
        SeqActor->Destroy();
    }
}
