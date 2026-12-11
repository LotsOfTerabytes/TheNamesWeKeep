#include "WorldState/TNWKWorldLayerTags.h"

#include "Misc/StringBuilder.h"

namespace TNWKWorldTags
{
    UE_DEFINE_GAMEPLAY_TAG_COMMENT(LayerGroup, "World.Layer.Group", "Parent of every span and season layer exclusivity group.");
    UE_DEFINE_GAMEPLAY_TAG_COMMENT(LayerGroup_Mercy_Build, "World.Layer.Group.Mercy.Build", "Mercy facade dressing: unfinished, evacuated and the 1910 layers.");
    UE_DEFINE_GAMEPLAY_TAG_COMMENT(LayerGroup_Mercy_Press, "World.Layer.Group.Mercy.Press", "Mercy's press room.");
    UE_DEFINE_GAMEPLAY_TAG_COMMENT(LayerGroup_Mercy_Windows, "World.Layer.Group.Mercy.Windows", "Mercy's old and new windows.");
    UE_DEFINE_GAMEPLAY_TAG_COMMENT(LayerGroup_Mercy_Slate, "World.Layer.Group.Mercy.Slate", "Mercy's slate.");
    UE_DEFINE_GAMEPLAY_TAG_COMMENT(LayerGroup_Mercy_Mood, "World.Layer.Group.Mercy.Mood", "Scarcity and aftermath dressing.");
    UE_DEFINE_GAMEPLAY_TAG_COMMENT(LayerGroup_AltSite, "World.Layer.Group.AltSite", "Lark Siding: claims, refuge and the 1910 layers.");
    UE_DEFINE_GAMEPLAY_TAG_COMMENT(LayerGroup_Road, "World.Layer.Group.Road", "Road-edge dressing such as the escape wagon.");
    UE_DEFINE_GAMEPLAY_TAG_COMMENT(LayerGroup_Valley_Age, "World.Layer.Group.Valley.Age", "Valley ageing, such as the 1910 tree growth.");
    UE_DEFINE_GAMEPLAY_TAG_COMMENT(LayerGroup_Season_Foliage, "World.Layer.Group.Season.Foliage", "Season foliage layers (S_Leaf, S_Bare).");
    UE_DEFINE_GAMEPLAY_TAG_COMMENT(LayerGroup_Season_Snow, "World.Layer.Group.Season.Snow", "Season snow layers (S_Snowpack).");

    FGameplayTag FindLayerGroup(FStringView ShortName)
    {
        if (ShortName.IsEmpty())
        {
            return FGameplayTag();
        }
        TStringBuilder<128> Full;
        Full << TEXT("World.Layer.Group.") << ShortName;
        return FGameplayTag::RequestGameplayTag(FName(Full.ToView()), false);
    }

    FString LayerGroupShortName(const FGameplayTag& Group)
    {
        static const FString Prefix(TEXT("World.Layer.Group."));
        FString Name = Group.GetTagName().ToString();
        if (Name.StartsWith(Prefix, ESearchCase::CaseSensitive))
        {
            Name.RightChopInline(Prefix.Len());
        }
        return Name;
    }
}
