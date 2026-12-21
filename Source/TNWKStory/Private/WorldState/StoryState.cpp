#include "WorldState/StoryState.h"

#include "Misc/ScopeRWLock.h"

#if !UE_BUILD_SHIPPING
#include "Dom/JsonObject.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SWindow.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKStoryState, Log, All);

class FSnapshotStoryBackend final : public IStoryBackend
{
public:
    bool LoadCatalog(uint64* FileReadCompleted);
    TSharedPtr<const FStoryView> ReadSelector(FName Key) const;
    const TMap<FName, FIntPoint>& GetSelectors() const { return Records; }
    SIZE_T GetCatalogAllocatedSize() const { return Catalog.GetAllocatedSize() + Records.GetAllocatedSize(); }

    // The owner serializes publication and reads of the immutable view.
    TSharedRef<const FStoryView> GetStoryView() const override { return Selected; }
    void SetStoryView(TSharedRef<const FStoryView> Next) { Selected = MoveTemp(Next); }

private:
    TArray<uint8> Catalog;
    TMap<FName, FIntPoint> Records;
    TSharedRef<const FStoryView> Selected = MakeShared<FStoryView>();
};
#endif

namespace
{
    template <typename Key, typename Value>
    TOptional<Value> FindOptional(const TMap<Key, Value>& Map, Key Id)
    {
        if (const Value* Found = Map.Find(Id)) return *Found;
        return {};
    }
}

FStoryBeat IStoryState::CurrentBeat() const { return GetStoryView()->Beat; }
FStoryDate IStoryState::StoryDate() const { return GetStoryView()->Date; }
FName IStoryState::Chapter() const { return GetStoryView()->Chapter; }
FName IStoryState::Protagonist() const { return GetStoryView()->Protagonist; }
TOptional<FStoryValue> IStoryState::Fact(FName Id) const { return FindOptional(GetStoryView()->Facts, Id); }
TOptional<FStoryValue> IStoryState::Outcome(FName Id) const { return FindOptional(GetStoryView()->Outcomes, Id); }
TOptional<FStoryVariant> IStoryState::Resolve(FName Id) const { return FindOptional(GetStoryView()->Objects, Id); }
TOptional<double> IStoryState::Value(FName Id) const { return FindOptional(GetStoryView()->Values, Id); }
EStoryFreeRoam IStoryState::FreeRoam() const { return GetStoryView()->FreeRoam; }
TArray<FName> IStoryState::AvailableMissions() const { return GetStoryView()->AvailableMissions; }
TArray<FString> IStoryState::PendingAcks() const { return GetStoryView()->PendingAckIds; }

TOptional<EStoryBand> IStoryState::Band(FName Track, FName Person) const
{
    const TSharedRef<const FStoryView> Current = GetStoryView();
    if (Person.IsNone()) return FindOptional(Current->Bands, Track);
    if (const TMap<FName, EStoryBand>* People = Current->PersonBands.Find(Track)) return FindOptional(*People, Person);
    return {};
}

TArray<FString> IStoryState::WhyNotStart(FName Mission) const
{
    const TSharedRef<const FStoryView> Current = GetStoryView();
    if (const TArray<FString>* Reasons = Current->StartBlocks.Find(Mission)) return *Reasons;
    if (Current->AvailableMissions.Contains(Mission)) return {};
    return { FString::Printf(TEXT("unknown mission '%s'"), *Mission.ToString()) };
}

TArray<FName> IStoryState::ExpiringArcs(FName BeforeMission) const
{
    return GetStoryView()->ExpiringArcs.FindRef(BeforeMission);
}

bool IStoryState::Knows(FName Person, FName FactId) const
{
    const TSharedRef<const FStoryView> Current = GetStoryView();
    const TSet<FName>* Facts = Current->Knowledge.Find(Person);
    return Facts && Facts->Contains(FactId);
}

void UTNWKStorySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
#if !UE_BUILD_SHIPPING
    const bool bReportPerformance = FParse::Param(FCommandLine::Get(), TEXT("TNWKStoryPerf"));
    const uint64 Start = bReportPerformance ? FPlatformTime::Cycles64() : 0;
    uint64 FileReadCompleted = 0;
    const TSharedRef<FSnapshotStoryBackend> Snapshots = MakeShared<FSnapshotStoryBackend>();
    if (Snapshots->LoadCatalog(bReportPerformance ? &FileReadCompleted : nullptr))
    {
        const uint64 CatalogLoaded = bReportPerformance ? FPlatformTime::Cycles64() : 0;
        SnapshotBackend = Snapshots;
        {
            FWriteScopeLock Lock(ViewLock);
            Backend = Snapshots;
        }
        RegisterCommands();
        const uint64 InitialSelectionStarted = bReportPerformance ? FPlatformTime::Cycles64() : 0;
        const bool bSelected = SelectCanonical(SelectedProfile, TEXT("P01"), EStoryBeatPhase::After);
        if (bReportPerformance)
        {
            const uint64 Finished = FPlatformTime::Cycles64();
            UE_LOG(LogTNWKStoryState, Display,
                TEXT("state=load_diagnostic selectors=%d catalog_load_ms=%.3f catalog_read_decode_ms=%.3f catalog_index_ms=%.3f initial_selection_ms=%.3f catalog_owned_bytes=%llu initial_selected=%d"),
                Snapshots->GetSelectors().Num(), FPlatformTime::ToMilliseconds64(CatalogLoaded - Start),
                FPlatformTime::ToMilliseconds64(FileReadCompleted - Start),
                FPlatformTime::ToMilliseconds64(CatalogLoaded - FileReadCompleted),
                FPlatformTime::ToMilliseconds64(Finished - InitialSelectionStarted),
                static_cast<uint64>(Snapshots->GetCatalogAllocatedSize()), bSelected);
        }
    }
#endif
}

void UTNWKStorySubsystem::Deinitialize()
{
#if !UE_BUILD_SHIPPING
    for (IConsoleObject* Command : Commands)
    {
        IConsoleManager::Get().UnregisterConsoleObject(Command, false);
    }
    Commands.Reset();
    if (const TSharedPtr<SWindow> Window = Picker.Pin()) Window->RequestDestroyWindow();
    Picker.Reset();
    {
        FWriteScopeLock Lock(ViewLock);
        Backend.Reset();
    }
    SnapshotBackend.Reset();
#endif
    Super::Deinitialize();
}

TSharedRef<const FStoryView> UTNWKStorySubsystem::GetStoryView() const
{
    FReadScopeLock Lock(ViewLock);
    return Backend ? Backend->GetStoryView() : EmptyView;
}

#if !UE_BUILD_SHIPPING
namespace
{
    const TCHAR* PhaseName(EStoryBeatPhase Phase)
    {
        return Phase == EStoryBeatPhase::After ? TEXT("After") : TEXT("Running");
    }

    bool ParsePhase(const FString& Text, EStoryBeatPhase& Phase)
    {
        if (Text.Equals(TEXT("After"), ESearchCase::IgnoreCase)) { Phase = EStoryBeatPhase::After; return true; }
        if (Text.Equals(TEXT("Running"), ESearchCase::IgnoreCase)) { Phase = EStoryBeatPhase::Running; return true; }
        return false;
    }

    const TArray<TSharedPtr<FJsonValue>>* GetArray(const FJsonObject& Object, const TCHAR* Key)
    {
        const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
        Object.TryGetArrayField(Key, Values);
        return Values;
    }

    const FJsonObject* GetObject(const FJsonObject& Object, const TCHAR* Key)
    {
        const TSharedPtr<FJsonObject>* Value = nullptr;
        return Object.TryGetObjectField(Key, Value) && Value ? Value->Get() : nullptr;
    }

    template <typename Value>
    bool ReadStrings(const FJsonValue& Json, TArray<Value>& Out)
    {
        const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
        if (!Json.TryGetArray(Items) || !Items) return false;
        Out.Reserve(Items->Num());
        for (const TSharedPtr<FJsonValue>& Item : *Items)
        {
            FString Text;
            if (!Item->TryGetString(Text)) return false;
            Out.Emplace(*Text);
        }
        return true;
    }

    bool ReadValue(const FJsonValue& Json, FStoryValue& Out)
    {
        switch (Json.Type)
        {
            case EJson::Boolean: Out = FStoryCoreValue::MakeBool(Json.AsBool()); return true;
            case EJson::Number: Out = FStoryCoreValue::MakeNumber(Json.AsNumber()); return true;
            case EJson::String: Out = FStoryCoreValue::MakeString(Json.AsString()); return true;
            case EJson::Array:
            {
                TArray<FString> Names;
                if (!ReadStrings(Json, Names)) return false;
                Out = FStoryCoreValue::MakeList(Names);
                return true;
            }
            default: return false;
        }
    }

    template <typename Value, typename Reader>
    bool ReadMap(const FJsonObject& Parent, const TCHAR* Key, TMap<FName, Value>& Out, Reader Read)
    {
        const FJsonObject* Object = GetObject(Parent, Key);
        if (!Object) return false;
        Out.Reserve(Object->Values.Num());
        for (const auto& [Id, Json] : Object->Values)
        {
            Value Parsed{};
            if (!Read(*Json, Parsed)) return false;
            Out.Add(FName(*Id), MoveTemp(Parsed));
        }
        return true;
    }

    bool ReadView(const FJsonObject& Object, FStoryView& Out)
    {
        const FJsonObject* Beat = GetObject(Object, TEXT("beat"));
        FString Mission, Phase, Date, Chapter, Protagonist, FreeRoam;
        if (!Beat || !Beat->TryGetStringField(TEXT("mission"), Mission) || !Beat->TryGetStringField(TEXT("phase"), Phase) ||
            !Beat->TryGetNumberField(TEXT("ordinal"), Out.Beat.Ordinal) || !ParsePhase(Phase, Out.Beat.Phase) ||
            !Object.TryGetStringField(TEXT("date"), Date) || !Object.TryGetStringField(TEXT("chapter"), Chapter) ||
            !Object.TryGetStringField(TEXT("protagonist"), Protagonist) || !Object.TryGetStringField(TEXT("freeRoam"), FreeRoam) ||
            !StoryCoreNames::ParseFreeRoam(FreeRoam, Out.FreeRoam))
        {
            return false;
        }

        Out.Beat.Mission = FName(*Mission);
        Out.Date.Day = FStoryDay::Parse(Date);
        Out.Chapter = FName(*Chapter);
        Out.Protagonist = FName(*Protagonist);
        if (Out.Date.Day == FStoryDay::None || Out.Beat.Ordinal < 0) return false;

        const auto ReadBand = [](const FJsonValue& Json, EStoryBand& Value)
        {
            FString Text;
            return Json.TryGetString(Text) && StoryCoreNames::ParseBand(Text, Value);
        };
        const FJsonObject* Bands = GetObject(Object, TEXT("bands"));
        if (!Bands) return false;
        for (const auto& [Track, Json] : Bands->Values)
        {
            EStoryBand Band;
            const FName TrackId(*Track);
            if (ReadBand(*Json, Band))
            {
                Out.Bands.Add(TrackId, Band);
                continue;
            }
            const TSharedPtr<FJsonObject>* People = nullptr;
            if (!Json->TryGetObject(People) || !People || !People->IsValid()) return false;
            TMap<FName, EStoryBand>& PersonBands = Out.PersonBands.Add(TrackId);
            for (const auto& [Person, Entry] : (*People)->Values)
            {
                if (!ReadBand(*Entry, Band)) return false;
                PersonBands.Add(FName(*Person), Band);
            }
        }

        const auto ReadVariant = [](const FJsonValue& Json, FStoryVariant& Variant)
        {
            const TSharedPtr<FJsonObject>* Entry = nullptr;
            FString Id, Asset;
            if (!Json.TryGetObject(Entry) || !Entry || !Entry->IsValid() ||
                !(*Entry)->TryGetStringField(TEXT("variant"), Id) || !(*Entry)->TryGetStringField(TEXT("asset"), Asset)) return false;
            Variant = { FName(*Id), FName(*Asset) };
            return true;
        };
        if (!ReadMap(Object, TEXT("facts"), Out.Facts, ReadValue) ||
            !ReadMap(Object, TEXT("outcomes"), Out.Outcomes, ReadValue) ||
            !ReadMap(Object, TEXT("objects"), Out.Objects, ReadVariant) ||
            !ReadMap(Object, TEXT("whyNotStart"), Out.StartBlocks, ReadStrings<FString>) ||
            !ReadMap(Object, TEXT("expiringArcs"), Out.ExpiringArcs, ReadStrings<FName>) ||
            !ReadMap(Object, TEXT("values"), Out.Values, [](const FJsonValue& Json, double& Value) { return Json.TryGetNumber(Value); }) ||
            !ReadMap(Object, TEXT("knows"), Out.Knowledge, [](const FJsonValue& Json, TSet<FName>& OutFacts)
            {
                TArray<FName> Names;
                if (!ReadStrings(Json, Names)) return false;
                for (FName Name : Names) OutFacts.Add(Name);
                return true;
            }))
        {
            return false;
        }

        const TSharedPtr<FJsonValue>* Available = Object.Values.Find(TEXT("availableMissions"));
        const TArray<TSharedPtr<FJsonValue>>* Acks = GetArray(Object, TEXT("pendingAcks"));
        if (!Available || !ReadStrings(**Available, Out.AvailableMissions) || !Acks) return false;
        for (const TSharedPtr<FJsonValue>& Value : *Acks)
        {
            const TSharedPtr<FJsonObject>* Ack = nullptr;
            FString Id;
            if (!Value->TryGetObject(Ack) || !Ack || !Ack->IsValid() || !(*Ack)->TryGetStringField(TEXT("id"), Id)) return false;
            Out.PendingAckIds.Add(MoveTemp(Id));
        }
        return true;
    }

    bool SameOutcome(const FStoryValue* A, const FStoryValue* B)
    {
        if (!A || !B) return A == B;
        if (A->IsList() && B->IsList()) return A->List == B->List;
        return A->StrictEquals(*B);
    }
}

bool FSnapshotStoryBackend::LoadCatalog(uint64* FileReadCompleted)
{
    const FString Path = FPaths::ProjectDir() / TEXT("world-state/exports/beat-snapshots.json");
    const auto Fail = [this, &Path]()
    {
        Records.Reset();
        Catalog.Reset();
        UE_LOG(LogTNWKStoryState, Warning, TEXT("Cannot load %s. Run node world-state/tools/export-beats.js and restage."), *Path);
        return false;
    };
    if (!FFileHelper::LoadFileToArray(Catalog, *Path))
    {
        return Fail();
    }
    // The export is UTF-8 and selector records are single-line JSON. Retain
    // byte offsets rather than a second, twice-as-large TCHAR catalog copy.
    if (FileReadCompleted) *FileReadCompleted = FPlatformTime::Cycles64();
    constexpr ANSICHAR Prefix[] = "{\"formatVersion\":1,";
    if (Catalog.Num() < UE_ARRAY_COUNT(Prefix) - 1 || FMemory::Memcmp(Catalog.GetData(), Prefix, UE_ARRAY_COUNT(Prefix) - 1) != 0) return Fail();

    constexpr ANSICHAR Header[] = "\"snapshots\":{";
    int32 Start = INDEX_NONE;
    for (int32 Offset = 0; Offset + UE_ARRAY_COUNT(Header) - 1 <= Catalog.Num(); ++Offset)
    {
        if (FMemory::Memcmp(Catalog.GetData() + Offset, Header, UE_ARRAY_COUNT(Header) - 1) == 0)
        {
            Start = Offset;
            break;
        }
    }
    if (Start == INDEX_NONE) return Fail();
    Start += UE_ARRAY_COUNT(Header) - 1;
    const auto ConsumeLineEnding = [this](int32& Offset)
    {
        if (Offset < Catalog.Num() && Catalog[Offset] == '\r') ++Offset;
        if (Offset == Catalog.Num() || Catalog[Offset] != '\n') return false;
        ++Offset;
        return true;
    };
    if (!ConsumeLineEnding(Start)) return Fail();

    // Bound the scan to this row and keep CRLF in the source so indexing requires no catalogue copy.
    while (Start < Catalog.Num() && Catalog[Start] == '"')
    {
        int32 Cursor = Start + 1;
        int32 EndKey = INDEX_NONE;
        for (; Cursor < Catalog.Num() && Catalog[Cursor] != '\n'; ++Cursor)
        {
            if (EndKey == INDEX_NONE && Catalog[Cursor] == '"' &&
                Cursor + 1 < Catalog.Num() && Catalog[Cursor + 1] == ':')
            {
                EndKey = Cursor;
            }
        }
        if (Cursor == Catalog.Num() || EndKey == INDEX_NONE) return Fail();
        const int32 End = Cursor - (Catalog[Cursor - 1] == '\r' ? 1 : 0);
        if (EndKey + 2 >= End) return Fail();

        const int32 DataStart = EndKey + 2;
        const int32 Length = End - DataStart - (Catalog[End - 1] == ',' ? 1 : 0);
        const FUTF8ToTCHAR KeyText(reinterpret_cast<const ANSICHAR*>(Catalog.GetData() + Start + 1), EndKey - Start - 1);
        const FName Key(FString(KeyText.Length(), KeyText.Get()));
        if (Records.Contains(Key) || Catalog[DataStart] != '{' || Catalog[DataStart + Length - 1] != '}')
            return Fail();
        Records.Add(Key, FIntPoint(DataStart, Length));
        Start = Cursor + 1;
    }

    if (Records.IsEmpty()) return Fail();
    for (int32 ClosingBrace = 0; ClosingBrace < 2; ++ClosingBrace)
    {
        if (Start == Catalog.Num() || Catalog[Start++] != '}' || !ConsumeLineEnding(Start)) return Fail();
    }
    if (Start != Catalog.Num()) return Fail();
    return true;
}

TSharedPtr<const FStoryView> FSnapshotStoryBackend::ReadSelector(FName Key) const
{
    const FIntPoint* Span = Records.Find(Key);
    if (!Span) return nullptr;
    const FUTF8ToTCHAR Converted(reinterpret_cast<const ANSICHAR*>(Catalog.GetData() + Span->X), Span->Y);
    const FString Record(Converted.Length(), Converted.Get());
    TSharedPtr<FJsonObject> Object;
    const TSharedRef<FStoryView> Next = MakeShared<FStoryView>();
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Record), Object) || !Object || !ReadView(*Object, *Next))
    {
        UE_LOG(LogTNWKStoryState, Warning, TEXT("Invalid story snapshot %s"), *Key.ToString());
        return nullptr;
    }
    return Next;
}

bool UTNWKStorySubsystem::Select(FName Key)
{
    check(IsInGameThread());
    if (bPublishing || !SnapshotBackend) return false;
    const TSharedPtr<const FStoryView> Next = SnapshotBackend->ReadSelector(Key);
    if (!Next) return false;
    Publish(Next.ToSharedRef());
    return true;
}

bool UTNWKStorySubsystem::SelectCanonical(FName Profile, FName Mission, EStoryBeatPhase Phase)
{
    const FString Key = FString::Printf(TEXT("profile/%s/%s/%s"), *Profile.ToString(), *Mission.ToString(), PhaseName(Phase));
    if (!Select(FName(*Key))) return false;
    SelectedProfile = Profile;
    return true;
}

bool UTNWKStorySubsystem::SelectFixture(FName Fixture)
{
    return Select(FName(*(TEXT("fixture/") + Fixture.ToString())));
}

bool UTNWKStorySubsystem::SelectOutcome(FName OutcomeId, FStringView Value)
{
    const FString Key = FString::Printf(TEXT("outcome/%s/%.*s"), *OutcomeId.ToString(), Value.Len(), Value.GetData());
    return Select(FName(*Key));
}

void UTNWKStorySubsystem::Publish(TSharedRef<const FStoryView> Next)
{
    TGuardValue<bool> Publishing(bPublishing, true);
    const TSharedRef<const FStoryView> Previous = GetStoryView();
    {
        FWriteScopeLock Lock(ViewLock);
        SnapshotBackend->SetStoryView(Next);
    }

    if (Previous->Date != Next->Date) DateChanged.Broadcast(Next->Date);
    TSet<FName> ChangedCandidates;
    for (const auto& [Id, Value] : Previous->Outcomes) ChangedCandidates.Add(Id);
    for (const auto& [Id, Value] : Next->Outcomes) ChangedCandidates.Add(Id);
    TArray<FName> Ordered = ChangedCandidates.Array();
    Ordered.Sort(FNameLexicalLess());
    for (FName Id : Ordered)
    {
        if (!SameOutcome(Previous->Outcomes.Find(Id), Next->Outcomes.Find(Id)))
            OutcomeSet.Broadcast(Id, FindOptional(Next->Outcomes, Id));
    }
    if (Previous->Beat != Next->Beat) BeatChanged.Broadcast(Next->Beat);
}

void UTNWKStorySubsystem::OpenPicker()
{
    if (!FSlateApplication::IsInitialized()) return;
    if (const TSharedPtr<SWindow> Existing = Picker.Pin())
    {
        Existing->BringToFront(true);
        return;
    }

    TArray<FName> Keys;
    SnapshotBackend->GetSelectors().GetKeys(Keys);
    Keys.Sort(FNameLexicalLess());
    const TSharedRef<SWindow> Window = SNew(SWindow)
        .Title(FText::FromString(TEXT("Story snapshots")))
        .ClientSize(FVector2D(610.0f, 520.0f));
    const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
    const TWeakObjectPtr<UTNWKStorySubsystem> WeakStory(this);
    for (FName Key : Keys)
    {
        List->AddSlot().AutoHeight().Padding(2.0f)
        [
            SNew(SButton)
            .Text(FText::FromName(Key))
            .OnClicked_Lambda([WeakStory, Key]()
            {
                if (UTNWKStorySubsystem* Story = WeakStory.Get()) Story->Select(Key);
                return FReply::Handled();
            })
        ];
    }
    Window->SetContent(SNew(SScrollBox) + SScrollBox::Slot()[List]);
    Picker = Window;
    FSlateApplication::Get().AddWindow(Window);
}


void UTNWKStorySubsystem::RegisterCommands()
{
    const auto Add = [this](const TCHAR* Name, const TCHAR* Help, auto Handler)
    {
        if (IConsoleManager::Get().FindConsoleObject(Name)) return;
        Commands.Add(IConsoleManager::Get().RegisterConsoleCommand(Name, Help,
            FConsoleCommandWithArgsDelegate::CreateWeakLambda(this, MoveTemp(Handler)), ECVF_Default));
    };
    const auto List = [this](FStringView Prefix)
    {
        TArray<FString> Choices;
        for (const auto& [Key, Span] : SnapshotBackend->GetSelectors())
        {
            FString Name = Key.ToString();
            if (Name.StartsWith(FString(Prefix), ESearchCase::IgnoreCase)) Choices.Add(MoveTemp(Name));
        }
        Choices.Sort();
        UE_LOG(LogTNWKStoryState, Display, TEXT("Available snapshots: %s"), *FString::Join(Choices, TEXT(", ")));
    };
    Add(TEXT("tnwk.Story.Beat"), TEXT("Select a mission beat (P01 After or C4_04 Running)."), [this, List](const TArray<FString>& Args)
    {
        EStoryBeatPhase Phase = EStoryBeatPhase::After;
        if (Args.Num() < 1 || Args.Num() > 2 || (Args.Num() == 2 && !ParsePhase(Args[1], Phase)) ||
            !SelectCanonical(SelectedProfile, FName(*Args[0]), Phase)) List(TEXT("profile/") + SelectedProfile.ToString());
    });
    Add(TEXT("tnwk.Story.Profile"), TEXT("Select generous, middling or careless for the current beat."), [this](const TArray<FString>& Args)
    {
        const FStoryBeat Beat = CurrentBeat();
        if (Args.Num() != 1 || !SelectCanonical(FName(*Args[0]), Beat.Mission, Beat.Phase))
            UE_LOG(LogTNWKStoryState, Display, TEXT("Available profiles: generous, middling, careless"));
    });
    Add(TEXT("tnwk.Story.Outcome"), TEXT("Select an authored outcome fixture by id and value."), [this, List](const TArray<FString>& Args)
    {
        if (Args.Num() != 2 || !SelectOutcome(FName(*Args[0]), Args[1])) List(TEXT("outcome/"));
    });
    Add(TEXT("tnwk.Story.Fixture"), TEXT("Select a named QA snapshot."), [this, List](const TArray<FString>& Args)
    {
        if (Args.Num() != 1 || !SelectFixture(FName(*Args[0]))) List(TEXT("fixture/"));
    });
    Add(TEXT("tnwk.Story.Picker"), TEXT("Open the debug snapshot picker."), [this](const TArray<FString>&)
    {
        OpenPicker();
    });
    Add(TEXT("tnwk.Story.Dump"), TEXT("Log the current story beat and world object variants."), [this](const TArray<FString>&)
    {
        const TSharedRef<const FStoryView> Current = GetStoryView();
        UE_LOG(LogTNWKStoryState, Display, TEXT("Beat %s %s (%d) on %s"), *Current->Beat.Mission.ToString(),
            PhaseName(Current->Beat.Phase), Current->Beat.Ordinal, *Current->Date.ToString());
        TArray<FName> Ids;
        Current->Objects.GetKeys(Ids);
        Ids.Sort(FNameLexicalLess());
        for (FName Id : Ids)
        {
            const FStoryVariant& Result = Current->Objects.FindChecked(Id);
            UE_LOG(LogTNWKStoryState, Display, TEXT("%s=%s (%s)"), *Id.ToString(), *Result.Variant.ToString(), *Result.Asset.ToString());
        }
    });
}
#endif
