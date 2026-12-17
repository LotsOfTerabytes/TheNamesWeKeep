// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01, CIN-05).

#include "Scene/TNWKScenePrestreamer.h"

#include "LevelSequence.h"
#include "Scene/TNWKSceneAsset.h"
#include "Scene/TNWKSceneLog.h"

UTNWKScenePrestreamer::FResidentScene* UTNWKScenePrestreamer::Find(FName SceneId)
{
    return Resident.FindByPredicate([SceneId](const FResidentScene& Scene) { return Scene.SceneId == SceneId; });
}

const UTNWKScenePrestreamer::FResidentScene* UTNWKScenePrestreamer::Find(FName SceneId) const
{
    return Resident.FindByPredicate([SceneId](const FResidentScene& Scene) { return Scene.SceneId == SceneId; });
}

void UTNWKScenePrestreamer::Begin(const UTNWKSceneAsset& Scene)
{
    if (FResidentScene* Existing = Find(Scene.SceneId))
    {
        Existing->ArmedOrder = NextOrder++;
        return;
    }

    FResidentScene& Entry = Resident.AddDefaulted_GetRef();
    Entry.SceneId = Scene.SceneId;
    Entry.ArmedOrder = NextOrder++;

    TArray<FSoftObjectPath> Paths;
    Paths.Reserve(Scene.Prestream.Assets.Num() + 1);
    if (!Scene.Sequence.IsNull())
    {
        Paths.Add(Scene.Sequence.ToSoftObjectPath());
    }
    for (const FSoftObjectPath& Path : Scene.Prestream.Assets)
    {
        if (Path.IsValid())
        {
            Paths.AddUnique(Path);
        }
    }
    if (!Paths.IsEmpty())
    {
        Entry.Handle = Streamable.RequestAsyncLoad(MoveTemp(Paths), FStreamableDelegate(), FStreamableManager::AsyncLoadHighPriority);
    }

    if (StreamingHints.IsValid() && !Scene.Prestream.CameraLocations.IsEmpty())
    {
        StreamingHints->AddSceneSources(Scene.SceneId, Scene.Prestream.CameraLocations, Scene.Prestream.SourceRadiusCm);
        Entry.bHasSources = true;
    }

    UE_LOG(LogTNWKScene, Verbose, TEXT("Prestream %s: %d assets, %d camera sources."), *Scene.SceneId.ToString(),
        Scene.Prestream.Assets.Num() + (Scene.Sequence.IsNull() ? 0 : 1), Scene.Prestream.CameraLocations.Num());

    EvictIfNeeded();
}

bool UTNWKScenePrestreamer::IsComplete(FName SceneId) const
{
    const FResidentScene* Entry = Find(SceneId);
    if (!Entry)
    {
        return false;
    }
    if (Entry->Handle.IsValid() && !Entry->Handle->HasLoadCompleted())
    {
        return false;
    }
    if (Entry->bHasSources && StreamingHints.IsValid() && !StreamingHints->AreSceneSourcesResident(SceneId))
    {
        return false;
    }
    return true;
}

bool UTNWKScenePrestreamer::IsResident(FName SceneId) const
{
    return Find(SceneId) != nullptr;
}

void UTNWKScenePrestreamer::Pin(FName SceneId, bool bPinned)
{
    if (FResidentScene* Entry = Find(SceneId))
    {
        Entry->bPinned = bPinned;
    }
    if (!bPinned)
    {
        EvictIfNeeded();
    }
}

void UTNWKScenePrestreamer::Release(FName SceneId)
{
    const int32 Index = Resident.IndexOfByPredicate([SceneId](const FResidentScene& Scene) { return Scene.SceneId == SceneId; });
    if (Index == INDEX_NONE)
    {
        return;
    }
    FResidentScene& Entry = Resident[Index];
    if (Entry.Handle.IsValid())
    {
        Entry.Handle->ReleaseHandle();
    }
    if (Entry.bHasSources && StreamingHints.IsValid())
    {
        StreamingHints->RemoveSceneSources(SceneId);
    }
    Resident.RemoveAt(Index);
}

void UTNWKScenePrestreamer::ReleaseAll()
{
    while (!Resident.IsEmpty())
    {
        Release(Resident.Last().SceneId);
    }
}

void UTNWKScenePrestreamer::EvictIfNeeded()
{
    while (Resident.Num() > MaxResidentScenes)
    {
        int32 Oldest = INDEX_NONE;
        for (int32 Index = 0; Index < Resident.Num(); ++Index)
        {
            if (!Resident[Index].bPinned && (Oldest == INDEX_NONE || Resident[Index].ArmedOrder < Resident[Oldest].ArmedOrder))
            {
                Oldest = Index;
            }
        }
        if (Oldest == INDEX_NONE)
        {
            return;
        }
        UE_LOG(LogTNWKScene, Log, TEXT("Prestream: evicting %s; at most %d scene sets stay resident."),
            *Resident[Oldest].SceneId.ToString(), MaxResidentScenes);
        Release(Resident[Oldest].SceneId);
    }
}

UObject* UTNWKScenePrestreamer::LoadSequenceNow(const UTNWKSceneAsset& Scene)
{
    if (Scene.Sequence.IsNull())
    {
        return nullptr;
    }
    if (ULevelSequence* Loaded = Scene.Sequence.Get())
    {
        return Loaded;
    }
    UE_LOG(LogTNWKScene, Warning, TEXT("%s: sequence not resident at play; loading synchronously (CIN-05 hitch)."),
        *Scene.SceneId.ToString());
    return Scene.Sequence.LoadSynchronous();
}

void UTNWKScenePrestreamer::BeginDestroy()
{
    ReleaseAll();
    Super::BeginDestroy();
}
