// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01).

#include "Scene/TNWKSceneCast.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Scene/TNWKSceneLimits.h"

FName FTNWKActorTagCastSource::RoleFromTag(FName Tag)
{
    if (Tag.IsNone())
    {
        return NAME_None;
    }
    const FString Text = Tag.ToString();
    const int32 PrefixLength = FCString::Strlen(TNWKScene::CastTagPrefix);
    if (Text.Len() <= PrefixLength || !Text.StartsWith(TNWKScene::CastTagPrefix, ESearchCase::IgnoreCase))
    {
        return NAME_None;
    }
    return FName(*Text.RightChop(PrefixLength));
}

void FTNWKActorTagCastSource::Gather(UWorld* World)
{
    Tagged.Reset();
    PlayerPawn.Reset();
    if (!World)
    {
        return;
    }

    if (APlayerController* Controller = World->GetFirstPlayerController())
    {
        PlayerPawn = Controller->GetPawn();
    }

    for (TActorIterator<AActor> It(World); It; ++It)
    {
        AActor* Actor = *It;
        if (!IsValid(Actor) || Actor->Tags.IsEmpty())
        {
            continue;
        }
        for (const FName Tag : Actor->Tags)
        {
            const FName Role = RoleFromTag(Tag);
            if (Role.IsNone())
            {
                continue;
            }
            // The first actor found keeps the role; the binder reports duplicates of the same actor, not of a role.
            if (!Tagged.Contains(Role))
            {
                Tagged.Add(Role, Actor);
            }
        }
    }
}

void FTNWKActorTagCastSource::Register(FName Role, AActor* Actor)
{
    if (!Role.IsNone() && IsValid(Actor))
    {
        Registered.Add(Role, Actor);
    }
}

void FTNWKActorTagCastSource::Unregister(FName Role, const AActor* Actor)
{
    if (const TWeakObjectPtr<AActor>* Found = Registered.Find(Role))
    {
        if (!Actor || Found->Get() == Actor || !Found->IsValid())
        {
            Registered.Remove(Role);
        }
    }
}

void FTNWKActorTagCastSource::Reset()
{
    Registered.Reset();
    Tagged.Reset();
    PlayerPawn.Reset();
}

AActor* FTNWKActorTagCastSource::FindCastMember(FName Role) const
{
    if (Role == TNWKScene::PlayerRole)
    {
        return PlayerPawn.Get();
    }
    if (const TWeakObjectPtr<AActor>* Found = Registered.Find(Role))
    {
        if (AActor* Actor = Found->Get())
        {
            return Actor;
        }
    }
    if (const TWeakObjectPtr<AActor>* Found = Tagged.Find(Role))
    {
        return Found->Get();
    }
    return nullptr;
}
