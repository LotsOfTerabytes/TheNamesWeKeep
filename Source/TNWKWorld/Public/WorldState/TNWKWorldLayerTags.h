#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "NativeGameplayTags.h"

/**
 * Exclusivity groups for span and season layers (US-WLD-02 scope; WORLD_STREAMING_ARCHITECTURE.md §2). Native tags,
 * so they exist without any Config entry. Layers in one group must never be active together.
 */
namespace TNWKWorldTags
{
    TNWKWORLD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(LayerGroup);
    TNWKWORLD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(LayerGroup_Mercy_Build);
    TNWKWORLD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(LayerGroup_Mercy_Press);
    TNWKWORLD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(LayerGroup_Mercy_Windows);
    TNWKWORLD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(LayerGroup_Mercy_Slate);
    TNWKWORLD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(LayerGroup_Mercy_Mood);
    TNWKWORLD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(LayerGroup_AltSite);
    TNWKWORLD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(LayerGroup_Road);
    TNWKWORLD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(LayerGroup_Valley_Age);
    TNWKWORLD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(LayerGroup_Season_Foliage);
    TNWKWORLD_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(LayerGroup_Season_Snow);

    /** `Mercy.Build` to `World.Layer.Group.Mercy.Build`; an invalid tag when no such group is registered. */
    TNWKWORLD_API FGameplayTag FindLayerGroup(FStringView ShortName);

    /** `World.Layer.Group.Mercy.Build` to `Mercy.Build`, for logs and the golden table. */
    TNWKWORLD_API FString LayerGroupShortName(const FGameplayTag& Group);
}
