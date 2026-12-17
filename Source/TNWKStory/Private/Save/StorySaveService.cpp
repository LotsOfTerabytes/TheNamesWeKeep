// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).

#include "Save/StorySaveService.h"

#include "WorldState/StoryJournalState.h"
#include "WorldState/StoryWorld.h"

void FStorySaveService::RegisterContributor(ISaveContributor* Contributor)
{
	if (Contributor)
	{
		Contributors.AddUnique(Contributor);
	}
}

void FStorySaveService::UnregisterContributor(ISaveContributor* Contributor)
{
	Contributors.Remove(Contributor);
}

void FStorySaveService::ResetCarried()
{
	Carried = FStorySavePhysical();
	CarriedExt = MakeShared<FJsonObject>();
}

FString FStorySaveService::Save(const FStoryJournalState& State, FStorySaveWriteOptions Options)
{
	FStorySavePhysical Physical = Carried.Clone();
	for (ISaveContributor* Contributor : Contributors)
	{
		Contributor->SaveTo(Physical);
	}
	if (!Options.Ext.IsValid())
	{
		Options.Ext = CarriedExt;
	}
	return FStorySaveCodec::Write(State.World(), Physical, Options);
}

FStorySaveLoadResult FStorySaveService::Load(FStoryJournalState& State, const FString& Text, const FStorySaveLoadOptions& Options)
{
	FStorySaveLoadResult R = FStorySaveCodec::Load(State.World().ContentShared(), Text, Options);
	if (!R.bOk || !R.World.IsValid())
	{
		return R;
	}
	State.Replace(MoveTemp(*R.World));
	R.World.Reset(); // moved into the state; read it through State from here on
	Carried = R.Physical.Clone();
	CarriedExt = R.Ext;
	for (ISaveContributor* Contributor : Contributors)
	{
		Contributor->LoadFrom(R.Physical);
	}
	return R;
}
