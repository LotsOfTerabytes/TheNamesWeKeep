#include "Wiring/TNWKProofWiringSubsystem.h"

#include "Atmosphere/TNWKAtmosphereDirector.h"
#include "Barks/TNWKTalkDirector.h"
#include "Conversation/TNWKConversationAssets.h"
#include "Conversation/TNWKConversationDirector.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "Engine/GameInstance.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Lines/TNWKLineChunkProvider.h"
#include "Lines/TNWKLineDatabase.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerTypes.h"
#include "Scene/TNWKSceneAsset.h"
#include "Scene/TNWKSceneDirector.h"
#include "Wiring/TNWKCoverChangePolicy.h"
#include "Wiring/TNWKLineConditionSourceAdapter.h"
#include "Wiring/TNWKLineStoryViewAdapter.h"
#include "Wiring/TNWKSceneConversationsAdapter.h"
#include "Wiring/TNWKScenePlayerCamera.h"
#include "Wiring/TNWKStoryDateAdapter.h"
#include "Wiring/TNWKStoryLayerContext.h"
#include "WorldState/StoryState.h"
#include "WorldState/TNWKStorySubsystem.h"
#include "WorldState/TNWKWorldStateDirector.h"

bool UTNWKProofWiringSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTNWKProofWiringSubsystem::Deinitialize()
{
    Unwire();
    Super::Deinitialize();
}

bool UTNWKProofWiringSubsystem::Wire()
{
    if (bWired)
    {
        return Story.IsValid() && Story->IsReady();
    }

    UWorld* World = GetWorld();
    UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
    if (!GameInstance)
    {
        UE_LOG(LogTNWKPlayer, Warning, TEXT("Proof wiring: no game instance; nothing wired."));
        return false;
    }
    bWired = true;

    UTNWKStorySubsystem* StorySubsystem = GameInstance->GetSubsystem<UTNWKStorySubsystem>();
    Story = StorySubsystem;
    IStoryState* State = StorySubsystem ? StorySubsystem->GetStoryState() : nullptr;
    if (!State)
    {
        UE_LOG(LogTNWKPlayer, Warning, TEXT("Proof wiring: story state not ready (%s); the atmosphere and layers fall back to their defaults."),
            StorySubsystem ? *FString::Join(StorySubsystem->GetLoadErrors(), TEXT("; ")) : TEXT("no UTNWKStorySubsystem"));
    }

    // 1. Atmosphere story date (REN-01).
    if (StorySubsystem)
    {
        if (UTNWKAtmosphereDirector* AtmosphereDirector = World->GetSubsystem<UTNWKAtmosphereDirector>())
        {
            DateAdapter = MakeShared<FTNWKStoryDateAdapter>(StorySubsystem);
            AtmosphereDirector->SetStoryDateSource(DateAdapter.Get(), this);
            Atmosphere = AtmosphereDirector;
        }
        else
        {
            UE_LOG(LogTNWKPlayer, Warning, TEXT("Proof wiring: no Atmosphere Director in this world."));
        }
    }

    // 2. The player's protagonist-swap check reads the Cover API.
    UTNWKCoverSubsystem* CoverSubsystem = GameInstance->GetSubsystem<UTNWKCoverSubsystem>();
    if (CoverSubsystem)
    {
        ATNWKPlayerCharacter::IsCoveredQuery.BindWeakLambda(CoverSubsystem, [CoverSubsystem](const UWorld*)
        {
            return CoverSubsystem->IsCovered();
        });
        bBoundCoverQuery = true;
    }
    else
    {
        UE_LOG(LogTNWKPlayer, Warning, TEXT("Proof wiring: no Cover API; protagonist swaps and layer changes stay held."));
    }

    // 3. The World State Director: story view, story events and a cover-backed change policy.
    UWorldStateDirector* Director = World->GetSubsystem<UWorldStateDirector>();
    WorldDirector = Director;
    if (Director && StorySubsystem)
    {
        LayerContext = MakeShared<FTNWKStoryLayerContext>(StorySubsystem, Director);
        Director->SetStoryContext(LayerContext.Get(), this);
        if (CoverSubsystem)
        {
            CoverPolicy = MakeShared<FTNWKCoverChangePolicy>(CoverSubsystem);
            CoverPolicy->Bind();
            Director->SetChangePolicy(CoverPolicy);
        }
        if (State)
        {
            BeatHandle = State->OnBeatChanged().AddUObject(this, &UTNWKProofWiringSubsystem::HandleBeatChanged);
            OutcomeHandle = State->OnOutcomeSet().AddUObject(this, &UTNWKProofWiringSubsystem::HandleOutcomeSet);
            DateHandle = State->OnDateChanged().AddUObject(this, &UTNWKProofWiringSubsystem::HandleDateChanged);
        }
        // The Director's own begin-play resolve ran before this context existed: resolve now, as at load.
        Director->NotifyStoryLoaded();
    }
    else if (!Director)
    {
        UE_LOG(LogTNWKPlayer, Warning, TEXT("Proof wiring: no World State Director in this world."));
    }

    // 4 and 5. Dialogue and scenes.
    WireDialogue(StorySubsystem);
    WireScenes();

    UE_LOG(LogTNWKPlayer, Log, TEXT("Proof wiring: story %s, atmosphere %s, cover %s, world state %s, dialogue %s, scenes %s."),
        State ? TEXT("ready") : TEXT("missing"), Atmosphere.IsValid() ? TEXT("wired") : TEXT("missing"),
        CoverSubsystem ? TEXT("wired") : TEXT("missing"), LayerContext ? TEXT("wired") : TEXT("missing"),
        LineDatabase ? TEXT("wired") : TEXT("missing"), SceneConversations ? TEXT("wired") : TEXT("missing"));
    return State != nullptr;
}

void UTNWKProofWiringSubsystem::Unwire()
{
    if (!bWired)
    {
        return;
    }
    bWired = false;

    if (UTNWKStorySubsystem* StorySubsystem = Story.Get())
    {
        if (IStoryState* State = StorySubsystem->GetStoryState())
        {
            State->OnBeatChanged().Remove(BeatHandle);
            State->OnOutcomeSet().Remove(OutcomeHandle);
            State->OnDateChanged().Remove(DateHandle);
        }
    }
    BeatHandle.Reset();
    OutcomeHandle.Reset();
    DateHandle.Reset();

    if (UWorldStateDirector* Director = WorldDirector.Get())
    {
        Director->SetStoryContext(nullptr);
        Director->SetChangePolicy(nullptr);
    }
    if (UTNWKAtmosphereDirector* AtmosphereDirector = Atmosphere.Get())
    {
        AtmosphereDirector->SetStoryDateSource(nullptr);
    }
    if (bBoundCoverQuery)
    {
        ATNWKPlayerCharacter::IsCoveredQuery.Unbind();
        bBoundCoverQuery = false;
    }
    if (UTNWKSceneDirector* Scenes = SceneDirector.Get())
    {
        Scenes->OnSceneStarted.RemoveDynamic(this, &UTNWKProofWiringSubsystem::HandleSceneStarted);
        Scenes->OnSceneEnded.RemoveDynamic(this, &UTNWKProofWiringSubsystem::HandleSceneEnded);
        Scenes->SetConversations(nullptr);
    }
    if (UTNWKConversationDirector* Conversations = ConversationDirector.Get())
    {
        // The database and story view must be cleared before they go (SetLineDatabase's contract).
        Conversations->SetLineDatabase(nullptr, nullptr);
        if (UTNWKTalkDirector* Talkers = UTNWKTalkDirector::Get(Conversations)) { Talkers->SetLines(nullptr, nullptr); }
    }
    if (LineDatabase)
    {
        LineDatabase->SetConditionSource(nullptr);
    }
    if (ScenePlayerCamera && ScenePlayerCamera->IsTaken())
    {
        ScenePlayerCamera->HandBackCamera(NAME_None);
    }
    SceneConversations.Reset();
    ScenePlayerCamera.Reset();
    LineStoryView.Reset();
    LineConditions.Reset();
    LineDatabase = nullptr;
    SceneDirector.Reset();
    ConversationDirector.Reset();

    CoverPolicy.Reset();
    LayerContext.Reset();
    DateAdapter.Reset();
    WorldDirector.Reset();
    Atmosphere.Reset();
    Story.Reset();
}

void UTNWKProofWiringSubsystem::HandleBeatChanged(const FStoryBeat& /*Beat*/)
{
    // The protagonist changes at a beat (C3_01, C6_02, E01), so the Player cast alias follows.
    RefreshPlayerCastAlias();
    if (UWorldStateDirector* Director = WorldDirector.Get())
    {
        Director->NotifyBeatChanged();
    }
}

void UTNWKProofWiringSubsystem::RefreshPlayerCastAlias()
{
    UTNWKConversationDirector* Conversations = ConversationDirector.Get();
    const UTNWKStorySubsystem* StorySubsystem = Story.Get();
    const IStoryState* State = StorySubsystem ? StorySubsystem->GetStoryState() : nullptr;
    if (Conversations && State && !State->Protagonist().IsNone())
    {
        Conversations->SetCastRoleAlias(TEXT("Player"), State->Protagonist());
    }
}

void UTNWKProofWiringSubsystem::HandleOutcomeSet(FName /*Key*/, const FStoryCoreValue& /*Value*/)
{
    if (UWorldStateDirector* Director = WorldDirector.Get())
    {
        Director->NotifyOutcomeSet();
    }
}

void UTNWKProofWiringSubsystem::HandleDateChanged(int32 /*OldDay*/, int32 /*NewDay*/)
{
    if (UWorldStateDirector* Director = WorldDirector.Get())
    {
        Director->NotifyDateChanged();
    }
}

void UTNWKProofWiringSubsystem::WireDialogue(UTNWKStorySubsystem* StorySubsystem)
{
    UWorld* World = GetWorld();
    UTNWKConversationDirector* Conversations = World ? World->GetSubsystem<UTNWKConversationDirector>() : nullptr;
    ConversationDirector = Conversations;
    if (!Conversations)
    {
        UE_LOG(LogTNWKPlayer, Warning, TEXT("Proof wiring: no conversation director in this world."));
        return;
    }

    if (StorySubsystem)
    {
        LineStoryView = MakeShared<FTNWKLineStoryViewAdapter>(StorySubsystem);
        LineConditions = MakeShared<FTNWKLineConditionSourceAdapter>(StorySubsystem);
    }

    // US-AUD-02's database over the reference lines.json; every chunk (one per mission) requested up front,
    // loaded off the game thread. Missing file: the director keeps its built-in table.
    LineDatabase = NewObject<UTNWKLineDatabase>(this, TEXT("ProofLineDatabase"));
    LineDatabase->UseReferenceLinesJson();
    // Conditions compile against the story before any line is served; without a source, conditioned lines stay off.
    LineDatabase->SetConditionSource(LineConditions.Get());
    TArray<FName> ChunkIds;
    if (const TSharedPtr<ITNWKLineChunkProvider, ESPMode::ThreadSafe>& Provider = LineDatabase->GetChunkProvider())
    {
        Provider->GetChunkIds(ChunkIds);
    }
    for (const FName ChunkId : ChunkIds)
    {
        LineDatabase->RequestChunk(ChunkId);
    }
    if (ChunkIds.IsEmpty())
    {
        UE_LOG(LogTNWKPlayer, Warning, TEXT("Proof wiring: no dialogue chunks; run node tools/import-screenplay.js to write Saved/Dialogue/lines.json."));
    }
    Conversations->SetLineDatabase(LineDatabase, LineStoryView.Get());
    if (UTNWKTalkDirector* Talkers = UTNWKTalkDirector::Get(World)) { Talkers->SetLines(LineDatabase, LineStoryView.Get()); }
    RefreshPlayerCastAlias();
}

bool UTNWKProofWiringSubsystem::IsDialogueReady() const
{
    return !LineDatabase || LineDatabase->GetPendingLoadCount() == 0;
}

void UTNWKProofWiringSubsystem::WireScenes()
{
    UWorld* World = GetWorld();
    UTNWKSceneDirector* Scenes = World ? World->GetSubsystem<UTNWKSceneDirector>() : nullptr;
    SceneDirector = Scenes;
    if (!Scenes)
    {
        UE_LOG(LogTNWKPlayer, Warning, TEXT("Proof wiring: no scene director in this world."));
        return;
    }

    if (UTNWKConversationDirector* Conversations = ConversationDirector.Get())
    {
        SceneConversations = MakeShared<FTNWKSceneConversationsAdapter>(Conversations, Scenes);
        SceneConversations->Bind();
        Scenes->SetConversations(SceneConversations);
    }

    ScenePlayerCamera = MakeShared<FTNWKScenePlayerCamera>(World);

    // The player plays their protagonist's role, so a test scene binds them without actor tags.
    if (APlayerController* PlayerController = World->GetFirstPlayerController())
    {
        if (ATNWKPlayerCharacter* Player = Cast<ATNWKPlayerCharacter>(PlayerController->GetPawn()))
        {
            const FName Role = Player->GetProtagonist() == ETNWKPlayableCharacter::Nell ? FName(TEXT("nell")) : FName(TEXT("amos"));
            Scenes->RegisterCastMember(Role, Player);
        }
    }
    Scenes->OnSceneStarted.AddDynamic(this, &UTNWKProofWiringSubsystem::HandleSceneStarted);
    Scenes->OnSceneEnded.AddDynamic(this, &UTNWKProofWiringSubsystem::HandleSceneEnded);
}

void UTNWKProofWiringSubsystem::RegisterSceneConversation(const UTNWKConversationAsset* Conversation)
{
    if (SceneConversations)
    {
        SceneConversations->RegisterConversation(Conversation);
    }
}

void UTNWKProofWiringSubsystem::HandleSceneStarted(FName SceneId)
{
    if (ScenePlayerCamera)
    {
        ScenePlayerCamera->TakeCamera(SceneId);
    }
}

void UTNWKProofWiringSubsystem::HandleSceneEnded(FName SceneId, ETNWKSceneEndReason Reason)
{
    if (ScenePlayerCamera)
    {
        ScenePlayerCamera->HandBackCamera(SceneId);
    }
}

#if !UE_BUILD_SHIPPING
namespace TNWKProofCommands
{
    /** tnwk.Proof.PlayScene /Game/Path/SC_Test.SC_Test: arm the scene, wait for its prestream (up to 10 s), play it. */
    void PlayScene(const TArray<FString>& Args, UWorld* World)
    {
        if (Args.IsEmpty() || !World)
        {
            UE_LOG(LogTNWKPlayer, Display, TEXT("Usage: tnwk.Proof.PlayScene /Game/Path/SC_Name.SC_Name"));
            return;
        }
        UTNWKSceneDirector* Scenes = World->GetSubsystem<UTNWKSceneDirector>();
        UTNWKSceneAsset* Scene = LoadObject<UTNWKSceneAsset>(nullptr, *Args[0]);
        if (!Scenes || !Scene)
        {
            UE_LOG(LogTNWKPlayer, Warning, TEXT("tnwk.Proof.PlayScene: %s."), !Scenes ? TEXT("no scene director in this world") : TEXT("scene asset not found"));
            return;
        }
        if (!Scenes->ArmScene(Scene))
        {
            UE_LOG(LogTNWKPlayer, Warning, TEXT("tnwk.Proof.PlayScene: %s could not be armed."), *Scene->SceneId.ToString());
            return;
        }
        const TWeakObjectPtr<UTNWKSceneDirector> WeakScenes = Scenes;
        const FName SceneId = Scene->SceneId;
        const double Deadline = FPlatformTime::Seconds() + 10.0;
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakScenes, SceneId, Deadline](float) -> bool
        {
            UTNWKSceneDirector* Director = WeakScenes.Get();
            if (!Director)
            {
                return false;
            }
            if (Director->IsSceneReady(SceneId))
            {
                const bool bPlayed = Director->PlayScene(SceneId);
                UE_LOG(LogTNWKPlayer, Display, TEXT("tnwk.Proof.PlayScene: %s %s."), *SceneId.ToString(), bPlayed ? TEXT("playing") : TEXT("refused (another scene is active?)"));
                return false;
            }
            if (FPlatformTime::Seconds() > Deadline)
            {
                UE_LOG(LogTNWKPlayer, Warning, TEXT("tnwk.Proof.PlayScene: %s still prestreaming after 10 s; not played."), *SceneId.ToString());
                return false;
            }
            return true;
        }));
    }

    void ReleaseScene(const TArray<FString>& Args, UWorld* World)
    {
        if (UTNWKSceneDirector* Scenes = World ? World->GetSubsystem<UTNWKSceneDirector>() : nullptr)
        {
            Scenes->ReleaseScene();
        }
    }

    static FAutoConsoleCommandWithWorldAndArgs PlaySceneCommand(TEXT("tnwk.Proof.PlayScene"),
        TEXT("Arm and play a scene asset: tnwk.Proof.PlayScene /Game/Path/SC_Name.SC_Name"),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&PlayScene));

    static FAutoConsoleCommandWithWorldAndArgs ReleaseSceneCommand(TEXT("tnwk.Proof.ReleaseScene"),
        TEXT("Release the active scene back to play (scenes that hold at their end)"),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ReleaseScene));
}
#endif
