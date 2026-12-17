// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).
// Port of world-state/src/save.js. Messages are Node's, word for word; the load order is Node's.

#include "Save/StorySaveCodec.h"

#include "Misc/DateTime.h"
#include "Save/StorySha256.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryJson.h"
#include "WorldState/StoryWorld.h"

namespace StorySaveCodecPrivate
{
	static const TCHAR* const KnownTop[] = {
		TEXT("format"), TEXT("schemaVersion"), TEXT("contentVersion"), TEXT("build"), TEXT("savedAt"),
		TEXT("summary"), TEXT("journal"), TEXT("physical"), TEXT("ext"), TEXT("checksum")
	};

	static bool IsKnownTop(const FString& Key)
	{
		for (const TCHAR* K : KnownTop)
		{
			if (Key.Equals(K, ESearchCase::CaseSensitive))
			{
				return true;
			}
		}
		return false;
	}

	static TSharedRef<FJsonObject> ShallowCopy(const FJsonObject& In)
	{
		const TSharedRef<FJsonObject> Out = MakeShared<FJsonObject>();
		Out->Values = In.Values;
		return Out;
	}

	static FStorySaveLoadResult Fail(EStorySaveError Error, const FString& Message)
	{
		FStorySaveLoadResult R;
		R.bOk = false;
		R.Error = Error;
		R.Message = Message;
		return R;
	}

	static int32 IntField(const FJsonObject& O, const TCHAR* Key, int32 Default)
	{
		double D = 0.0;
		return O.TryGetNumberField(Key, D) ? static_cast<int32>(D) : Default;
	}
}

FString FStorySaveCodec::ChecksumOf(const FJsonObject& Save)
{
	// save.js:checksumOf: every field but the checksum, canonical, hashed as UTF-8.
	const TSharedRef<FJsonObject> Rest = StorySaveCodecPrivate::ShallowCopy(Save);
	Rest->RemoveField(TEXT("checksum"));
	return TEXT("sha256:") + FStorySha256::HexDigestUtf8(FStoryJson::Canonical(TSharedPtr<FJsonObject>(Rest)));
}

void FStorySaveCodec::Reseal(const TSharedRef<FJsonObject>& Save)
{
	Save->SetStringField(TEXT("checksum"), ChecksumOf(*Save));
}

FString FStorySaveCodec::ToText(const TSharedRef<FJsonObject>& Save)
{
	return FStoryJson::Pretty(MakeShared<FJsonValueObject>(Save)) + TEXT("\n");
}

TSharedRef<FJsonObject> FStorySaveCodec::Build(const FStoryWorld& World, const FStorySavePhysical& Physical, const FStorySaveWriteOptions& Options)
{
	// save.js:makeSave and summarize. Key order follows Node's object literal, so files read alike.
	const FStoryContent& C = World.Content();
	const FStoryProjection& S = World.State();
	const TSharedRef<FJsonObject> Save = MakeShared<FJsonObject>();
	Save->SetStringField(TEXT("format"), Format());
	Save->SetNumberField(TEXT("schemaVersion"), CurrentVersion);
	Save->SetStringField(TEXT("contentVersion"), C.Version);
	Save->SetStringField(TEXT("build"), Options.Build.IsEmpty() ? FString(TEXT("reference")) : Options.Build);
	Save->SetStringField(TEXT("savedAt"), Options.SavedAt.IsEmpty() ? FDateTime::UtcNow().ToIso8601() : Options.SavedAt);

	const TSharedRef<FJsonObject> Summary = MakeShared<FJsonObject>();
	const FName Chapter = World.Chapter();
	FString Label = FString::Printf(TEXT("Free roam, %s"), *Chapter.ToString());
	if (!S.Active.IsNone())
	{
		const FStoryMissionDef* M = C.FindMission(S.Active);
		Label = FString::Printf(TEXT("%s, %s"), *S.Active.ToString(), M ? *M->Title : TEXT(""));
	}
	Summary->SetStringField(TEXT("storyDate"), FStoryDay::Format(S.Date));
	Summary->SetStringField(TEXT("chapter"), Chapter.ToString());
	Summary->SetStringField(TEXT("protagonist"), World.Protagonist().ToString());
	Summary->SetStringField(TEXT("label"), Label);
	if (Options.PlaySeconds >= 0)
	{
		Summary->SetNumberField(TEXT("playSeconds"), Options.PlaySeconds);
	}
	Save->SetObjectField(TEXT("summary"), Summary);

	TArray<TSharedPtr<FJsonValue>> Journal;
	Journal.Reserve(World.Journal().Num());
	for (const FStoryEvent& E : World.Journal())
	{
		Journal.Add(MakeShared<FJsonValueObject>(FStoryJson::EventToJson(E)));
	}
	Save->SetArrayField(TEXT("journal"), Journal);

	// physical: Node writes { player: { zone: state.zone || 'mercy' }, entities: {} } when given nothing.
	const TSharedRef<FJsonObject> Player = StorySaveCodecPrivate::ShallowCopy(*Physical.Player);
	if (!Player->HasField(TEXT("zone")))
	{
		Player->SetStringField(TEXT("zone"), S.Zone.IsNone() ? FString(TEXT("mercy")) : S.Zone.ToString());
	}
	const TSharedRef<FJsonObject> PhysicalJson = MakeShared<FJsonObject>();
	PhysicalJson->SetObjectField(TEXT("player"), Player);
	PhysicalJson->SetObjectField(TEXT("entities"), Physical.Entities.ToJson());
	Save->SetObjectField(TEXT("physical"), PhysicalJson);

	if (Options.Ext.IsValid() && Options.Ext->Values.Num() > 0)
	{
		Save->SetObjectField(TEXT("ext"), Options.Ext);
	}
	Reseal(Save);
	return Save;
}

FString FStorySaveCodec::Write(const FStoryWorld& World, const FStorySavePhysical& Physical, const FStorySaveWriteOptions& Options)
{
	return ToText(Build(World, Physical, Options));
}

FStorySaveLoadResult FStorySaveCodec::Load(const TSharedRef<const FStoryContent>& Content, const FString& Text, const FStorySaveLoadOptions& Options)
{
	using namespace StorySaveCodecPrivate;

	TSharedPtr<FJsonValue> Root;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<TCHAR>::Create(Text), Root) || !Root.IsValid())
	{
		return Fail(EStorySaveError::Unreadable, TEXT("The save file is not valid JSON."));
	}
	const TSharedPtr<FJsonObject> SavePtr = Root->Type == EJson::Object ? Root->AsObject() : nullptr;
	FString FormatText;
	if (!SavePtr.IsValid() || !SavePtr->TryGetStringField(TEXT("format"), FormatText) || FormatText != Format())
	{
		return Fail(EStorySaveError::Format, TEXT("This is not a save file for this game."));
	}
	const TSharedRef<FJsonObject> Save = SavePtr.ToSharedRef();
	const TSharedPtr<FJsonValue> VersionValue = Save->TryGetField(TEXT("schemaVersion"));
	if (!VersionValue.IsValid() || VersionValue->Type != EJson::Number)
	{
		return Fail(EStorySaveError::Format, TEXT("The save file has no version."));
	}

	FStorySaveLoadResult R;
	FString Stored;
	Save->TryGetStringField(TEXT("checksum"), Stored);
	if (Stored != ChecksumOf(*Save))
	{
		if (!Options.bAllowChecksumMismatch)
		{
			return Fail(EStorySaveError::Checksum, TEXT("The save file is damaged. Try the backup slot."));
		}
		R.Warnings.Add(TEXT("checksum mismatch accepted"));
	}

	int32 Version = static_cast<int32>(VersionValue->AsNumber());
	if (Version > Options.CurrentVersion)
	{
		return Fail(EStorySaveError::Newer, FString::Printf(
			TEXT("This save was made by a newer version of the game (format %d). Update the game to load it."), Version));
	}

	// Step-by-step migration, never skipping a version.
	while (Version < Options.CurrentVersion)
	{
		const FStorySaveMigration* M = Options.Migrations.FindByPredicate([Version](const FStorySaveMigration& X) { return X.From == Version; });
		if (!M)
		{
			return Fail(EStorySaveError::Migration, FString::Printf(TEXT("No migration from save format %d."), Version));
		}
		if (M->Run)
		{
			M->Run(Save);
		}
		Save->SetNumberField(TEXT("schemaVersion"), M->To);
		R.Warnings.Add(FString::Printf(TEXT("migrated save format %d to %d"), M->From, M->To));
		Version = M->To;
	}

	// Keep what this build does not understand.
	const TSharedPtr<FJsonObject>* ExtPtr = nullptr;
	if (Save->TryGetObjectField(TEXT("ext"), ExtPtr) && ExtPtr->IsValid())
	{
		R.Ext->Values = (*ExtPtr)->Values;
	}
	TArray<FString> TopKeys;
	Save->Values.GetKeys(TopKeys);
	for (const FString& Key : TopKeys)
	{
		if (!IsKnownTop(Key))
		{
			R.Ext->SetField(Key, Save->Values.FindChecked(Key));
			Save->RemoveField(Key);
			R.Warnings.Add(FString::Printf(TEXT("kept unknown field '%s' aside"), *Key));
		}
	}

	// Upcast old event layouts, drop event types this build cannot interpret.
	TArray<FStoryEvent> Events;
	const TArray<TSharedPtr<FJsonValue>>* JournalPtr = nullptr;
	if (Save->TryGetArrayField(TEXT("journal"), JournalPtr))
	{
		Events.Reserve(JournalPtr->Num());
		for (const TSharedPtr<FJsonValue>& V : *JournalPtr)
		{
			const TSharedPtr<FJsonObject> E = (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : nullptr;
			if (!E.IsValid())
			{
				return Fail(EStorySaveError::Schema, TEXT("The save file layout is not valid."));
			}
			FString Type;
			E->TryGetStringField(TEXT("type"), Type);
			int32 EventVersion = IntField(*E, TEXT("v"), 0);
			const TSharedPtr<FJsonObject>* DataPtr = nullptr;
			const TSharedRef<FJsonObject> Data = (E->TryGetObjectField(TEXT("data"), DataPtr) && DataPtr->IsValid())
				? ShallowCopy(**DataPtr) : MakeShared<FJsonObject>();
			for (const FStoryEventUpcaster& U : Options.Upcasters)
			{
				if (U.Type == Type && U.From == EventVersion)
				{
					if (U.Run) { U.Run(Data); }
					EventVersion = U.To;
				}
			}
			const EStoryEventType Known = FStoryEvent::NameToType(Type);
			if (Known == EStoryEventType::Unknown)
			{
				R.Warnings.Add(FString::Printf(TEXT("event %d: type '%s' is not part of the story journal and was dropped"), IntField(*E, TEXT("seq"), 0), *Type));
				continue;
			}
			if (EventVersion > FStoryEvent::CurrentVersion(Known))
			{
				return Fail(EStorySaveError::Newer, FString::Printf(TEXT("Event '%s' version %d is newer than this build."), *Type, EventVersion));
			}
			const TSharedRef<FJsonObject> Upcast = ShallowCopy(*E);
			Upcast->SetNumberField(TEXT("v"), EventVersion);
			Upcast->SetObjectField(TEXT("data"), Data);
			FStoryEvent Event;
			FString Error;
			if (!FStoryJson::EventFromJson(Upcast, Event, Error))
			{
				return Fail(EStorySaveError::Schema, TEXT("The save file layout is not valid."));
			}
			Events.Add(MoveTemp(Event));
		}
	}
	for (int32 I = 0; I < Events.Num(); ++I)
	{
		Events[I].Seq = I + 1;
	}
	FStoryJson::ApplyAliases(Events, Content->MissionAliases, Content->FlagAliases, R.Warnings);

	// physical, as written; never read by story conditions.
	const TSharedPtr<FJsonObject>* PhysicalPtr = nullptr;
	if (Save->TryGetObjectField(TEXT("physical"), PhysicalPtr) && PhysicalPtr->IsValid())
	{
		const TSharedPtr<FJsonObject>* PlayerPtr = nullptr;
		if ((*PhysicalPtr)->TryGetObjectField(TEXT("player"), PlayerPtr) && PlayerPtr->IsValid())
		{
			R.Physical.Player = PlayerPtr->ToSharedRef();
		}
		const TSharedPtr<FJsonObject>* EntitiesPtr = nullptr;
		if ((*PhysicalPtr)->TryGetObjectField(TEXT("entities"), EntitiesPtr) && EntitiesPtr->IsValid())
		{
			R.Physical.Entities.FromJson(**EntitiesPtr, &R.Warnings);
		}
	}

	Save->TryGetStringField(TEXT("contentVersion"), R.ContentVersion);
	const TSharedPtr<FJsonObject>* SummaryPtr = nullptr;
	if (Save->TryGetObjectField(TEXT("summary"), SummaryPtr) && SummaryPtr->IsValid())
	{
		R.PlaySeconds = IntField(**SummaryPtr, TEXT("playSeconds"), -1); // informational; nothing else in the summary is read
	}

	R.World = MakeShared<FStoryWorld>(Content, MoveTemp(Events));
	R.Warnings.Append(R.World->State().Warnings);
	R.bOk = true;
	return R;
}
