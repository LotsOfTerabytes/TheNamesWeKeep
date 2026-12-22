// The Names We Keep: unofficial fan concept.
#include "Music/TNWKMusicDirector.h"

#include "Components/AudioComponent.h"
#include "Conversation/TNWKConversationDirector.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Music/TNWKMusicMind.h"
#include "Music/TNWKPcmWave.h"
#include "Music/TNWKScorePlayer.h"
#include "Music/TNWKSpeechWatch.h"
#include "Stats/Stats.h"
#include "TNWKLog.h"

DECLARE_CYCLE_STAT(TEXT("Music director"), STAT_TNWKMusicDirector, STATGROUP_TNWK);

UTNWKMusicDirector* UTNWKMusicDirector::Get(const UObject* WorldContextObject)
{
    const UWorld* World = (WorldContextObject != nullptr && GEngine != nullptr)
        ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull)
        : nullptr;
    return World != nullptr ? World->GetSubsystem<UTNWKMusicDirector>() : nullptr;
}

bool UTNWKMusicDirector::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTNWKMusicDirector::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Mind = MakeShared<FTNWKMusicMind>();
    Player = MakeShared<FTNWKScorePlayer, ESPMode::ThreadSafe>();
    Speech = MakeShared<FTNWKSpeechWatch>();
    if (UTNWKConversationDirector* Conversations = Cast<UTNWKConversationDirector>(Collection.InitializeDependency(UTNWKConversationDirector::StaticClass())))
    {
        Speech->Bind(*Conversations);
    }
}

void UTNWKMusicDirector::Deinitialize()
{
    if (Stream != nullptr) { Stream->Stop(); }
    Stream = nullptr;
    Wave = nullptr;
    Speech.Reset();
    Player.Reset();
    Mind.Reset();
    Super::Deinitialize();
}

void UTNWKMusicDirector::SetContext(const FTNWKMusicContext& InContext)
{
    Context = InContext;
    bHasContext = true;
}

void UTNWKMusicDirector::SetVolume(float InVolume)
{
    if (Mind.IsValid()) { Mind->SetVolume(FMath::Clamp(InVolume, 0.f, 1.5f)); }
}

void UTNWKMusicDirector::MarkDeath()
{
    if (Mind.IsValid()) { Mind->MarkDeath(); }
}

void UTNWKMusicDirector::SetSilence(FName Reason, bool bSilent)
{
    if (Mind.IsValid()) { Mind->SetHold(Reason, bSilent); }
}

void UTNWKMusicDirector::ApplyMissionMusic(const UTNWKMissionMusicAsset* Asset)
{
    if (Mind.IsValid()) { Mind->SetRows(Asset != nullptr ? Asset->Rows : TArray<FTNWKMissionMusicRow>()); }
}

ETNWKMusicState UTNWKMusicDirector::GetState() const
{
    return Mind.IsValid() ? Mind->GetState() : ETNWKMusicState::Silence;
}

bool UTNWKMusicDirector::IsSounding() const
{
    return Mind.IsValid() && Mind->IsSounding();
}

void UTNWKMusicDirector::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (!bHasContext || !Mind.IsValid()) { return; }
    SCOPE_CYCLE_COUNTER(STAT_TNWKMusicDirector);

    if (!bTriedToOpen)
    {
        bTriedToOpen = true;
        Stream = UTNWKPcmWave::Open(this, Player.ToSharedRef(), Wave);
    }
    CoveredFor = Context.bCovered ? CoveredFor + DeltaTime : 0.f;
    if (Speech->IsAnyoneSpeaking())
    {
        Mind->SetSpeech(Speech->ScoreDuckDb(), Speech->HoldsPhrases(), Speech->IsAnyoneSinging());
    }
    Mind->Tick(DeltaTime, Context);
    Player->Send(Mind->GetCommand()); // A small copy under a lock the audio thread holds only to read it.
}

TStatId UTNWKMusicDirector::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UTNWKMusicDirector, STATGROUP_Tickables);
}
