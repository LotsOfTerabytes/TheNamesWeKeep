#include "Behaviour/TNWKHorseSenses.h"
#include "Behaviour/TNWKHorseBehaviourComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Horse/TNWKHorse.h"
#include "Horse/TNWKHorseLog.h"

void UTNWKHorseStimulusSource::OnRegister()
{
    Super::OnRegister();
    if (UTNWKHorseSenseSubsystem* Senses = UTNWKHorseSenseSubsystem::Get(this))
    {
        Senses->AddSource(*this);
    }
}

void UTNWKHorseStimulusSource::OnUnregister()
{
    if (UTNWKHorseSenseSubsystem* Senses = UTNWKHorseSenseSubsystem::Get(this))
    {
        Senses->RemoveSource(*this);
    }
    Super::OnUnregister();
}

UTNWKHorseSenseSubsystem* UTNWKHorseSenseSubsystem::Get(const UObject* WorldContext)
{
    const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return World ? World->GetSubsystem<UTNWKHorseSenseSubsystem>() : nullptr;
}

bool UTNWKHorseSenseSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTNWKHorseSenseSubsystem::ReportSudden(ETNWKHorseStimulus Kind, const FVector& Location, float Strength, float RangeMetres)
{
    for (const TWeakObjectPtr<UTNWKHorseBehaviourComponent>& Horse : Horses)
    {
        if (UTNWKHorseBehaviourComponent* Mind = Horse.Get())
        {
            Mind->Startle(Kind, Location, Strength, RangeMetres);
        }
    }
}

ETNWKWhistleResult UTNWKHorseSenseSubsystem::Whistle(AActor* Whistler, FName HorseId)
{
    for (const TWeakObjectPtr<UTNWKHorseBehaviourComponent>& Horse : Horses)
    {
        UTNWKHorseBehaviourComponent* Mind = Horse.Get();
        const ATNWKHorse* Body = Mind ? Mind->GetHorse() : nullptr;
        if (Body && (HorseId.IsNone() ? Mind->GetLastRider() == Whistler : Body->GetHorseId() == HorseId))
        {
            return Mind->HearWhistle(Whistler);
        }
    }
    return ETNWKWhistleResult::NoHorse;
}

ATNWKHorse* UTNWKHorseSenseSubsystem::FindLastRidden(const AActor* Rider) const
{
    for (const TWeakObjectPtr<UTNWKHorseBehaviourComponent>& Horse : Horses)
    {
        const UTNWKHorseBehaviourComponent* Mind = Horse.Get();
        if (Rider && Mind && Mind->GetLastRider() == Rider)
        {
            return Mind->GetHorse();
        }
    }
    return nullptr;
}

void UTNWKHorseSenseSubsystem::AddHorse(UTNWKHorseBehaviourComponent& Horse)
{
    Horses.AddUnique(&Horse);
}

void UTNWKHorseSenseSubsystem::RemoveHorse(UTNWKHorseBehaviourComponent& Horse)
{
    Horses.Remove(&Horse);
}

void UTNWKHorseSenseSubsystem::AddSource(UTNWKHorseStimulusSource& Source)
{
    if (Sources.Num() >= MaxSources)
    {
        UE_LOG(LogTNWKHorses, Warning, TEXT("%s: horses already mind %d things; this one is ignored."), *GetNameSafe(Source.GetOwner()), MaxSources);
        return;
    }
    Sources.AddUnique(&Source);
}

void UTNWKHorseSenseSubsystem::RemoveSource(UTNWKHorseStimulusSource& Source)
{
    Sources.Remove(&Source);
}
