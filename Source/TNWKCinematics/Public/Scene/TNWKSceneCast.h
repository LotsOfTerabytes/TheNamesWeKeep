// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01).

#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "Scene/TNWKSceneInterfaces.h"

class UWorld;

/**
 * Fallback cast source: one pass over the world's actors, reading tags of the form `Cast.<Role>`, plus the controlled
 * pawn for role `Player`. Characters registered explicitly win over tags. ai-behaviour's essential set or a character
 * registry can replace this through ITNWKSceneCastSource without changing the director.
 */
class TNWKCINEMATICS_API FTNWKActorTagCastSource : public ITNWKSceneCastSource
{
public:
    /** Scan World once. Cost is one actor iteration, so the director calls it when a scene starts, never per frame. */
    void Gather(UWorld* World);

    /** Register or replace the live character for a role (characters may call this from BeginPlay). */
    void Register(FName Role, AActor* Actor);
    void Unregister(FName Role, const AActor* Actor);

    void Reset();

    //~ ITNWKSceneCastSource
    virtual AActor* FindCastMember(FName Role) const override;

    /** Role named by a tag, or NAME_None if the tag is not a cast tag. */
    static FName RoleFromTag(FName Tag);

private:
    TMap<FName, TWeakObjectPtr<AActor>> Registered;
    TMap<FName, TWeakObjectPtr<AActor>> Tagged;
    TWeakObjectPtr<AActor> PlayerPawn;
};
