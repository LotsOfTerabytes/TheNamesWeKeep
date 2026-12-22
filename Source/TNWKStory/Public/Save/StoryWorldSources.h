// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).
// The clock, the weather and the ground's wetness and snow in a save, without this module knowing who runs them.
// The Atmosphere Director's module, or a small adapter in the game module, implements a source and hands it to
// UTNWKSaveSubsystem::GetWorldSources(). One object may implement more than one source.
//
// Sources come and go with their map; the records do not:
//   - Bound after a load: the source gets the loaded record at once, the one time it is owed.
//   - Unbound (map change, contained map): its last answer is kept, and saves carry that until another is bound.
// The story date is never here: it comes from the journal.

#pragma once

#include "CoreMinimal.h"
#include "Misc/Optional.h"
#include "Save/StorySaveTypes.h"

/** Runs on the game thread. Capture is part of a save's 1 ms, so it should only copy values. */
template <typename RecordType>
class IStoryRecordSource
{
public:
	virtual ~IStoryRecordSource() = default;
	virtual void CaptureForSave(RecordType& Out) const = 0;
	/** Called under cover: apply the record at once, with no blend (nothing changes in view, D-WS-04). */
	virtual void RestoreFromSave(const RecordType& Record) = 0;
};

using IStoryClockSource = IStoryRecordSource<FStoryClockRecord>;
using IStoryWeatherSource = IStoryRecordSource<FStoryWeatherRecord>;
using IStorySurfaceSource = IStoryRecordSource<FStorySurfaceRecord>;

/** One reserved record and whoever answers for it now. */
template <typename RecordType>
class TStoryRecordSlot
{
public:
	/** Null unbinds. The old source must still be alive: its last answer is kept. */
	void Bind(IStoryRecordSource<RecordType>* InSource)
	{
		if (InSource == Source)
		{
			return;
		}
		if (Source)
		{
			Held = Capture();
		}
		Source = InSource;
		if (Source && bOwedToSource && Held.IsSet())
		{
			Source->RestoreFromSave(Held.GetValue());
			bOwedToSource = false;
		}
	}

	void Save(FStorySavePhysical& Physical) const
	{
		if (Source && !bOwedToSource)
		{
			Physical.Entities.WriteEntity(RecordType::Key(), Capture().ToJson());
		}
		else if (Held.IsSet())
		{
			Physical.Entities.WriteEntity(RecordType::Key(), Held.GetValue().ToJson());
		}
		// Neither: whatever an earlier load carried stays as it was.
	}

	void Load(const FStorySavePhysical& Physical)
	{
		Reset();
		const TSharedPtr<FJsonObject> Entity = Physical.Entities.ReadEntity(RecordType::Key());
		RecordType Record;
		if (!Entity.IsValid() || !RecordType::FromJson(*Entity, Record))
		{
			return;
		}
		Held = Record;
		if (Source)
		{
			Source->RestoreFromSave(Record);
		}
		else
		{
			bOwedToSource = true;
		}
	}

	/** Forgets the held record (a new game). The source stays bound. */
	void Reset()
	{
		Held.Reset();
		bOwedToSource = false;
	}

	/** The record a save would write now, if any. */
	TOptional<RecordType> Current() const
	{
		return Source && !bOwedToSource ? TOptional<RecordType>(Capture()) : Held;
	}

private:
	RecordType Capture() const
	{
		RecordType Record;
		Source->CaptureForSave(Record);
		return Record;
	}

	IStoryRecordSource<RecordType>* Source = nullptr;
	TOptional<RecordType> Held;
	/** Held came from a load and no source has had it yet. */
	bool bOwedToSource = false;
};

/** The contributor for world.clock, world.weather and world.surface. */
class TNWKSTORY_API FStoryWorldSources final : public ISaveContributor
{
public:
	void SetClockSource(IStoryClockSource* Source) { Clock.Bind(Source); }
	void SetWeatherSource(IStoryWeatherSource* Source) { Weather.Bind(Source); }
	void SetSurfaceSource(IStorySurfaceSource* Source) { Surface.Bind(Source); }

	/** What a save would hold now; unset when nobody has ever answered. */
	TOptional<FStoryClockRecord> GetClock() const { return Clock.Current(); }
	TOptional<FStoryWeatherRecord> GetWeather() const { return Weather.Current(); }
	TOptional<FStorySurfaceRecord> GetSurface() const { return Surface.Current(); }

	/** For a new game: nothing from the last one carries over. */
	void Reset();

	virtual FString GetSaveContributorName() const override { return TEXT("world"); }
	virtual void SaveTo(FStorySavePhysical& Physical) override;
	virtual void LoadFrom(const FStorySavePhysical& Physical) override;

private:
	TStoryRecordSlot<FStoryClockRecord> Clock;
	TStoryRecordSlot<FStoryWeatherRecord> Weather;
	TStoryRecordSlot<FStorySurfaceRecord> Surface;
};
