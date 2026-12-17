#include "Horse/TNWKHorseRegistrySubsystem.h"
#include "Horse/TNWKHorse.h"
#include "Horse/TNWKHorseEntityStore.h"
#include "Horse/TNWKHorseIdentity.h"
#include "Horse/TNWKHorseRecordCodec.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "TNWKHorseLog.h"

void UTNWKHorseRegistrySubsystem::Deinitialize()
{
    LiveHorses.Reset();
    Records.Reset();
    Identities.Reset();
    Super::Deinitialize();
}

bool UTNWKHorseRegistrySubsystem::RegisterIdentity(UTNWKHorseIdentity* Identity)
{
    if (!Identity || !TNWKHorseIds::IsValidHorseId(Identity->HorseId))
    {
        UE_LOG(LogTNWKHorses, Warning, TEXT("RegisterIdentity: missing identity or invalid horse id."));
        return false;
    }
    const FName HorseId = Identity->HorseId;
    if (!Records.Contains(HorseId) && Records.Num() >= Capacity)
    {
        UE_LOG(LogTNWKHorses, Error, TEXT("RegisterIdentity: registry is full (%d horses); %s refused."), Capacity, *HorseId.ToString());
        return false;
    }
    Identities.Add(HorseId, Identity);
    if (!Records.Contains(HorseId))
    {
        Records.Add(HorseId, Identity->MakeInitialRecord());
    }
    return true;
}

bool UTNWKHorseRegistrySubsystem::HasHorse(FName HorseId) const
{
    return Records.Contains(HorseId);
}

bool UTNWKHorseRegistrySubsystem::GetAppearance(FName HorseId, FTNWKHorseAppearance& OutAppearance) const
{
    if (const FTNWKHorseRecord* Record = Records.Find(HorseId))
    {
        OutAppearance = Record->MakeAppearance();
        return true;
    }
    return false;
}

TArray<FName> UTNWKHorseRegistrySubsystem::GetHorsesOwnedBy(FName OwnerId) const
{
    TArray<FName> Result;
    for (const TPair<FName, FTNWKHorseRecord>& Pair : Records)
    {
        if (Pair.Value.OwnerId == OwnerId)
        {
            Result.Add(Pair.Key);
        }
    }
    Result.Sort(FNameLexicalLess());
    return Result;
}

TArray<FName> UTNWKHorseRegistrySubsystem::GetAllHorseIds() const
{
    TArray<FName> Result;
    Records.GetKeys(Result);
    Result.Sort(FNameLexicalLess());
    return Result;
}

bool UTNWKHorseRegistrySubsystem::SetTackPiece(FName HorseId, const FTNWKTackPiece& Piece)
{
    FTNWKHorseRecord* Record = Records.Find(HorseId);
    if (!Record)
    {
        return false;
    }
    Record->SetTackPiece(Piece);
    NotifyLiveAppearance(HorseId);
    return true;
}

bool UTNWKHorseRegistrySubsystem::RemoveTackSlot(FName HorseId, ETNWKTackSlot Slot)
{
    FTNWKHorseRecord* Record = Records.Find(HorseId);
    if (!Record || !Record->RemoveTackSlot(Slot))
    {
        return false;
    }
    NotifyLiveAppearance(HorseId);
    return true;
}

ETNWKHorseSpawnResult UTNWKHorseRegistrySubsystem::SpawnHorse(UObject* WorldContextObject, FName HorseId,
    TSubclassOf<ATNWKHorse> HorseClass, const FTransform& Transform, ATNWKHorse*& OutHorse)
{
    OutHorse = nullptr;
    const FTNWKHorseRecord* Record = Records.Find(HorseId);
    if (!Record)
    {
        return ETNWKHorseSpawnResult::UnknownHorse;
    }
    if (ATNWKHorse* Existing = FindLiveHorse(HorseId))
    {
        // One actor per named horse: a horse is never in two places.
        OutHorse = Existing;
        return ETNWKHorseSpawnResult::AlreadyLive;
    }
    UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
    if (!World)
    {
        return ETNWKHorseSpawnResult::NoWorld;
    }
    UClass* Class = HorseClass ? HorseClass.Get() : ATNWKHorse::StaticClass();
    ATNWKHorse* Horse = World->SpawnActorDeferred<ATNWKHorse>(Class, Transform, nullptr, nullptr,
        ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
    if (!Horse)
    {
        return ETNWKHorseSpawnResult::SpawnFailed;
    }
    Horse->InitialiseFromRecord(*Record);
    Horse->FinishSpawning(Transform);
    LiveHorses.Add(HorseId, Horse);
    OutHorse = Horse;
    return ETNWKHorseSpawnResult::Spawned;
}

ATNWKHorse* UTNWKHorseRegistrySubsystem::FindLiveHorse(FName HorseId) const
{
    const TWeakObjectPtr<ATNWKHorse>* Found = LiveHorses.Find(HorseId);
    return Found ? Found->Get() : nullptr;
}

bool UTNWKHorseRegistrySubsystem::WriteBack(ATNWKHorse* Horse, bool bStabled, FName ZoneId, FName PlaceId)
{
    if (!Horse)
    {
        return false;
    }
    FTNWKHorseRecord* Record = Records.Find(Horse->GetHorseId());
    if (!Record)
    {
        return false;
    }
    Horse->CaptureIntoRecord(*Record);
    Record->Whereabouts.bStabled = bStabled;
    if (!ZoneId.IsNone())
    {
        Record->Whereabouts.ZoneId = ZoneId;
    }
    if (!PlaceId.IsNone() || !bStabled)
    {
        Record->Whereabouts.PlaceId = PlaceId;
    }
    Record->Condition.Clamp(GetBondFloor(Record->HorseId));
    return true;
}

bool UTNWKHorseRegistrySubsystem::StableAndDespawn(ATNWKHorse* Horse, FName ZoneId, FName PlaceId)
{
    if (!WriteBack(Horse, true, ZoneId, PlaceId))
    {
        return false;
    }
    LiveHorses.Remove(Horse->GetHorseId());
    Horse->Destroy();
    return true;
}

const FTNWKHorseRecord* UTNWKHorseRegistrySubsystem::FindRecord(FName HorseId) const
{
    return Records.Find(HorseId);
}

bool UTNWKHorseRegistrySubsystem::SetRecord(const FTNWKHorseRecord& Record)
{
    if (!TNWKHorseIds::IsValidHorseId(Record.HorseId))
    {
        return false;
    }
    if (!Records.Contains(Record.HorseId) && Records.Num() >= Capacity)
    {
        return false;
    }
    FTNWKHorseRecord& Stored = Records.Add(Record.HorseId, Record);
    Stored.Condition.Clamp(GetBondFloor(Record.HorseId));
    NotifyLiveAppearance(Record.HorseId);
    return true;
}

bool UTNWKHorseRegistrySubsystem::GetCondition(FName HorseId, FTNWKHorseCondition& OutCondition) const
{
    if (const FTNWKHorseRecord* Record = Records.Find(HorseId))
    {
        OutCondition = Record->Condition;
        return true;
    }
    return false;
}

bool UTNWKHorseRegistrySubsystem::SetCondition(FName HorseId, const FTNWKHorseCondition& Condition)
{
    FTNWKHorseRecord* Record = Records.Find(HorseId);
    if (!Record)
    {
        return false;
    }
    Record->Condition = Condition;
    Record->Condition.Clamp(GetBondFloor(HorseId));
    return true;
}

int32 UTNWKHorseRegistrySubsystem::SaveTo(ITNWKHorseEntityStore& Store)
{
    for (const TPair<FName, TWeakObjectPtr<ATNWKHorse>>& Pair : LiveHorses)
    {
        if (ATNWKHorse* Horse = Pair.Value.Get())
        {
            if (FTNWKHorseRecord* Record = Records.Find(Pair.Key))
            {
                Horse->CaptureIntoRecord(*Record);
                Record->Condition.Clamp(GetBondFloor(Pair.Key));
            }
        }
    }
    int32 Written = 0;
    for (const FName HorseId : GetAllHorseIds())
    {
        Store.WriteEntity(HorseId.ToString(), FTNWKHorseRecordCodec::ToJson(Records.FindChecked(HorseId)));
        ++Written;
    }
    return Written;
}

int32 UTNWKHorseRegistrySubsystem::LoadFrom(const ITNWKHorseEntityStore& Store, TArray<FString>* OutErrors)
{
    ResetToStartingRecords();

    TArray<FString> EntityIds;
    Store.GetEntityIds(EntityIds);
    int32 Loaded = 0;
    for (const FString& EntityId : EntityIds)
    {
        const TSharedPtr<FJsonObject> Object = Store.ReadEntity(EntityId);
        if (!Object.IsValid() || !FTNWKHorseRecordCodec::IsHorseEntity(*Object))
        {
            continue; // carried objects and other physical entities belong to other systems
        }
        FTNWKHorseRecord Record;
        FString Error;
        if (!FTNWKHorseRecordCodec::FromJson(FName(*EntityId), *Object, Record, Error))
        {
            const FString Message = FString::Printf(TEXT("%s: %s"), *EntityId, *Error);
            UE_LOG(LogTNWKHorses, Warning, TEXT("LoadFrom skipped a horse record: %s"), *Message);
            if (OutErrors)
            {
                OutErrors->Add(Message);
            }
            continue;
        }
        if (SetRecord(Record))
        {
            ++Loaded;
        }
        else if (OutErrors)
        {
            OutErrors->Add(FString::Printf(TEXT("%s: registry full"), *EntityId));
        }
    }

    for (const TPair<FName, TWeakObjectPtr<ATNWKHorse>>& Pair : LiveHorses)
    {
        if (ATNWKHorse* Horse = Pair.Value.Get())
        {
            if (const FTNWKHorseRecord* Record = Records.Find(Pair.Key))
            {
                Horse->InitialiseFromRecord(*Record);
            }
        }
    }
    return Loaded;
}

void UTNWKHorseRegistrySubsystem::ResetToStartingRecords()
{
    Records.Reset();
    for (const TPair<FName, TObjectPtr<UTNWKHorseIdentity>>& Pair : Identities)
    {
        if (Pair.Value)
        {
            Records.Add(Pair.Key, Pair.Value->MakeInitialRecord());
        }
    }
}

void UTNWKHorseRegistrySubsystem::NotifyLiveAppearance(FName HorseId)
{
    ATNWKHorse* Horse = FindLiveHorse(HorseId);
    const FTNWKHorseRecord* Record = Records.Find(HorseId);
    if (Horse && Record)
    {
        Horse->RefreshAppearance(Record->MakeAppearance());
    }
}

float UTNWKHorseRegistrySubsystem::GetBondFloor(FName HorseId) const
{
    const TObjectPtr<UTNWKHorseIdentity>* Identity = Identities.Find(HorseId);
    return (Identity && *Identity) ? (*Identity)->GetBondFloor() : 0.0f;
}
