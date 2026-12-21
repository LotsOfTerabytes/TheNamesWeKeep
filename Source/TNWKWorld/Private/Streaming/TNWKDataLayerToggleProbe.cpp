#include "Streaming/TNWKDataLayerToggleProbe.h"

#if !UE_BUILD_SHIPPING
#include "Dom/JsonObject.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "WorldPartition/DataLayer/DataLayerAsset.h"
#include "WorldPartition/DataLayer/DataLayerManager.h"
#include "WorldPartition/WorldPartitionSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKDataLayerToggle, Log, All);

namespace
{
    constexpr int32 TransitionCount = 100;
    constexpr double TimeoutSeconds = 15.0;
    constexpr TCHAR ActorIdPrefix[] = TEXT("TNWK.Toggle.Id.");
}
#endif

ATNWKDataLayerToggleProbe::ATNWKDataLayerToggleProbe()
{
#if !UE_BUILD_SHIPPING
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    DataLayer = TSoftObjectPtr<UDataLayerAsset>(FSoftObjectPath(TEXT("/Game/World/Prototype/L_Test_Toggle.L_Test_Toggle")));
#endif
}

void ATNWKDataLayerToggleProbe::BeginPlay()
{
    Super::BeginPlay();
#if !UE_BUILD_SHIPPING
    if (!FParse::Value(FCommandLine::Get(), TEXT("TNWKDataLayerToggleReport="), ReportPath))
    {
        return;
    }

    Manager = UDataLayerManager::GetDataLayerManager(GetWorld());
    Partition = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>();
    if (Manager.IsValid())
    {
        Layer = Manager->GetDataLayerInstanceFromAsset(DataLayer.LoadSynchronous());
    }
    if (!HasAuthority() || !Layer.IsValid() || !Partition.IsValid())
    {
        Finish(TEXT("The probe requires an authoritative World Partition world with L_Test_Toggle."));
        return;
    }

    FString ReferencePath;
    if (FParse::Value(FCommandLine::Get(), TEXT("TNWKDataLayerToggleReference="), ReferencePath) &&
        !LoadReference(ReferencePath))
    {
        Finish(TEXT("The reference must be a successful 100-transition report for this map and layer."));
        return;
    }

    Samples.Reserve(TransitionCount);
    bActivating = Manager->GetDataLayerInstanceRuntimeState(Layer.Get()) == EDataLayerRuntimeState::Activated;
    SetActorTickEnabled(true);
    RequestNextTransition();
#endif
}

void ATNWKDataLayerToggleProbe::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
#if !UE_BUILD_SHIPPING
    if (FPlatformTime::Seconds() > DeadlineSeconds || !Manager.IsValid() || !Layer.IsValid() || !Partition.IsValid())
    {
        Finish(FString::Printf(TEXT("Streaming did not settle on transition %d."), Samples.Num() + 1));
        return;
    }

    const EDataLayerRuntimeState Target = bActivating ? EDataLayerRuntimeState::Activated : EDataLayerRuntimeState::Unloaded;
    if (++WaitedFrames < 2 || Manager->GetDataLayerInstanceEffectiveRuntimeState(Layer.Get()) != Target ||
        !Partition->IsAllStreamingCompleted())
    {
        return;
    }

    TArray<FString> Ids;
    if (!GatherActorIds(Ids) || (bActivating ? Ids.IsEmpty() : !Ids.IsEmpty()))
    {
        Finish(FString::Printf(TEXT("Invalid settled actor list for transition %d."), Samples.Num() + 1));
        return;
    }
    if (bActivating)
    {
        if (!ActivatedIds.IsEmpty() && Ids != ActivatedIds)
        {
            Finish(FString::Printf(TEXT("Activated actors changed on transition %d."), Samples.Num() + 1));
            return;
        }
        ActivatedIds = Ids;
    }

    TSharedRef<FJsonObject> Sample = MakeShared<FJsonObject>();
    Sample->SetBoolField(TEXT("activated"), bActivating);
    TArray<TSharedPtr<FJsonValue>> PackedIds;
    PackedIds.Reserve(Ids.Num());
    for (const FString& Id : Ids)
    {
        PackedIds.Add(MakeShared<FJsonValueString>(Id));
    }
    Sample->SetArrayField(TEXT("actors"), MoveTemp(PackedIds));
    const int32 Index = Samples.Num();
    Samples.Add(MakeShared<FJsonValueObject>(Sample));
    if (!Reference.IsEmpty() && !FJsonValue::CompareEqual(*Reference[Index], *Samples[Index]))
    {
        Finish(FString::Printf(TEXT("Runtime actor list differs from the reference at transition %d."), Index + 1));
        return;
    }

    if (Samples.Num() == TransitionCount)
    {
        Finish();
        return;
    }
    RequestNextTransition();
#endif
}

#if !UE_BUILD_SHIPPING
bool ATNWKDataLayerToggleProbe::LoadReference(const FString& Path)
{
    FString Text;
    TSharedPtr<FJsonObject> Object;
    const TArray<TSharedPtr<FJsonValue>>* Entries = nullptr;
    int32 FormatVersion = 0;
    bool bPassed = false;
    FString Map;
    FString Asset;
    if (!FFileHelper::LoadFileToString(Text, *Path) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Object) || !Object.IsValid() ||
        !Object->TryGetNumberField(TEXT("formatVersion"), FormatVersion) || FormatVersion != 1 ||
        !Object->TryGetBoolField(TEXT("passed"), bPassed) || !bPassed ||
        !Object->TryGetStringField(TEXT("map"), Map) || Map != GetWorld()->GetPackage()->GetName() ||
        !Object->TryGetStringField(TEXT("layer"), Asset) || Asset != DataLayer.ToSoftObjectPath().ToString() ||
        !Object->TryGetArrayField(TEXT("transitions"), Entries) || Entries->Num() != TransitionCount)
    {
        return false;
    }
    Reference = *Entries;
    return true;
}

void ATNWKDataLayerToggleProbe::RequestNextTransition()
{
    bActivating = !bActivating;
    WaitedFrames = 0;
    DeadlineSeconds = FPlatformTime::Seconds() + TimeoutSeconds;
    const EDataLayerRuntimeState Target = bActivating ? EDataLayerRuntimeState::Activated : EDataLayerRuntimeState::Unloaded;
    if (!Manager->SetDataLayerInstanceRuntimeState(Layer.Get(), Target))
    {
        Finish(FString::Printf(TEXT("Data Layer refused transition %d."), Samples.Num() + 1));
    }
}

bool ATNWKDataLayerToggleProbe::GatherActorIds(TArray<FString>& Ids) const
{
    TSet<FString> Seen;
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        if (!It->ContainsDataLayer(Layer.Get()))
        {
            continue;
        }
        FString Id;
        for (const FName Tag : It->Tags)
        {
            const FString Text = Tag.ToString();
            if (Text.StartsWith(ActorIdPrefix, ESearchCase::CaseSensitive))
            {
                if (!Id.IsEmpty())
                {
                    return false;
                }
                Id = Text.RightChop(UE_ARRAY_COUNT(ActorIdPrefix) - 1);
            }
        }
        if (Id.IsEmpty() || Seen.Contains(Id))
        {
            return false;
        }
        Seen.Add(Id);
        Ids.Add(MoveTemp(Id));
    }
    Ids.Sort();
    return true;
}

void ATNWKDataLayerToggleProbe::Finish(const FString& Failure)
{
    SetActorTickEnabled(false);
    TSharedRef<FJsonObject> Report = MakeShared<FJsonObject>();
    Report->SetNumberField(TEXT("formatVersion"), 1);
    Report->SetBoolField(TEXT("passed"), Failure.IsEmpty());
    Report->SetStringField(TEXT("map"), GetWorld()->GetPackage()->GetName());
    Report->SetStringField(TEXT("layer"), DataLayer.ToSoftObjectPath().ToString());
    Report->SetStringField(TEXT("failure"), Failure);
    Report->SetArrayField(TEXT("transitions"), MoveTemp(Samples));

    FString Text;
    const FString Resolved = FPaths::ConvertRelativePathToFull(ReportPath);
    const bool bSaved = FJsonSerializer::Serialize(Report, TJsonWriterFactory<>::Create(&Text)) &&
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Resolved), true) &&
        FFileHelper::SaveStringToFile(Text, *Resolved, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    if (!bSaved)
    {
        UE_LOG(LogTNWKDataLayerToggle, Error, TEXT("Could not write runtime Data Layer report '%s'."), *Resolved);
    }
    else if (!Failure.IsEmpty())
    {
        UE_LOG(LogTNWKDataLayerToggle, Error, TEXT("%s See %s"), *Failure, *Resolved);
    }
    else
    {
        UE_LOG(LogTNWKDataLayerToggle, Display, TEXT("100 transitions recorded in %s"), *Resolved);
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("TNWKDataLayerToggleExit")))
    {
        FPlatformMisc::RequestExitWithStatus(false, bSaved && Failure.IsEmpty() ? 0 : 1, TEXT("TNWKDataLayerToggleProbe"));
    }
}
#endif
