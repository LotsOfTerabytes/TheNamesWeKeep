// The Names We Keep: unofficial fan concept.
#include "Soundscape/TNWKSoundscape.h"

#include "Components/AudioComponent.h"
#include "Conversation/TNWKConversationDirector.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Music/TNWKPcmWave.h"
#include "Music/TNWKSpeechWatch.h"
#include "Soundscape/TNWKSoundscapeModel.h"
#include "Soundscape/TNWKSoundscapeSynth.h"
#include "Stats/Stats.h"
#include "TNWKLog.h"

DECLARE_CYCLE_STAT(TEXT("Soundscape"), STAT_TNWKSoundscape, STATGROUP_TNWK);

UTNWKSoundscape* UTNWKSoundscape::Get(const UObject* WorldContextObject)
{
    const UWorld* World = (WorldContextObject != nullptr && GEngine != nullptr)
        ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull)
        : nullptr;
    return World != nullptr ? World->GetSubsystem<UTNWKSoundscape>() : nullptr;
}

bool UTNWKSoundscape::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTNWKSoundscape::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Synth = MakeShared<FTNWKSoundscapeSynth, ESPMode::ThreadSafe>();
    Speech = MakeShared<FTNWKSpeechWatch>();
    if (UTNWKConversationDirector* Conversations = Cast<UTNWKConversationDirector>(Collection.InitializeDependency(UTNWKConversationDirector::StaticClass())))
    {
        Speech->Bind(*Conversations);
    }
}

void UTNWKSoundscape::Deinitialize()
{
    if (Stream != nullptr) { Stream->Stop(); }
    Stream = nullptr;
    Wave = nullptr;
    Speech.Reset();
    Synth.Reset();
    Super::Deinitialize();
}

void UTNWKSoundscape::SetContext(const FTNWKSoundscapeContext& InContext)
{
    Context = InContext;
    bHasContext = true;
}

void UTNWKSoundscape::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (!bHasContext || !Synth.IsValid()) { return; }
    SCOPE_CYCLE_COUNTER(STAT_TNWKSoundscape);

    FTNWKSoundscapeCommand Command;
    Command.Mix = TNWKSoundscapeModel::Resolve(Context);
    Command.Volume = Volume;
    Command.bSpeech = Speech.IsValid() && Speech->IsAnyoneSpeaking();
    Command.bQuick = Context.bCovered;
    Synth->Send(Command);
    CoveredFor = Context.bCovered ? CoveredFor + DeltaTime : 0.f;

    if (!bTriedToOpen)
    {
        bTriedToOpen = true;
        Stream = UTNWKPcmWave::Open(this, Synth.ToSharedRef(), Wave);
    }
}

TStatId UTNWKSoundscape::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UTNWKSoundscape, STATGROUP_Tickables);
}
