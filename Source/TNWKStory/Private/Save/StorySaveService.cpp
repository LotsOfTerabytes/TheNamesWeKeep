// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).

#include "Save/StorySaveService.h"

#include "Misc/DateTime.h"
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

FString FStorySaveSnapshot::ToText() const
{
	return Content.IsValid() ? FStorySaveCodec::Write(FStoryWorld(Content.ToSharedRef(), Journal), Physical, Options) : FString();
}

FStorySaveSnapshot FStorySaveService::Snapshot(const FStoryJournalState& State, FStorySaveWriteOptions Options)
{
	FStorySaveSnapshot Out;
	Out.Physical = Carried.Clone();
	for (ISaveContributor* Contributor : Contributors)
	{
		Contributor->SaveTo(Out.Physical);
	}
	if (!Options.Ext.IsValid())
	{
		Options.Ext = CarriedExt;
	}
	if (Options.SavedAt.IsEmpty())
	{
		Options.SavedAt = FDateTime::UtcNow().ToIso8601(); // when it was saved, not when the worker got to it
	}
	Out.Options = MoveTemp(Options);
	Out.Content = State.World().ContentShared();
	Out.Journal = State.World().Journal();
	return Out;
}

FString FStorySaveService::Save(const FStoryJournalState& State, FStorySaveWriteOptions Options)
{
	return Snapshot(State, MoveTemp(Options)).ToText();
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
