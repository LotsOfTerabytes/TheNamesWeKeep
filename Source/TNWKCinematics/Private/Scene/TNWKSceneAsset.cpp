// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01).

#include "Scene/TNWKSceneAsset.h"

#include "Misc/Crc.h"
#include "Scene/TNWKSceneLimits.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "TNWKSceneAsset"

const FPrimaryAssetType UTNWKSceneAsset::PrimaryAssetType(TEXT("TNWKScene"));

FPrimaryAssetId UTNWKSceneAsset::GetPrimaryAssetId() const
{
    return FPrimaryAssetId(PrimaryAssetType, SceneId.IsNone() ? GetFName() : SceneId);
}

int32 UTNWKSceneAsset::GetEffectiveSeed() const
{
    if (PhysicsSeed != 0)
    {
        return PhysicsSeed;
    }
    // FName keeps the first casing it saw, which can differ between runs; hash the lower-case text instead.
    const FString Key = SceneId.ToString().ToLower();
    return static_cast<int32>(FCrc::StrCrc32(*Key));
}

namespace
{
    bool ConditionKeyListed(const UTNWKSceneAsset& Scene, const FTNWKSceneCondition& Condition)
    {
        switch (Condition.Source)
        {
        case ETNWKSceneConditionSource::Outcome:
            return Scene.ReadsOutcomeKeys.Contains(Condition.Key);
        case ETNWKSceneConditionSource::ObjectVariant:
            return Scene.ReadsObjectIds.Contains(Condition.Key);
        case ETNWKSceneConditionSource::Beat:
        default:
            return true;
        }
    }

    template <typename TItem, typename TGetStart>
    bool IsSortedBy(const TArray<TItem>& Items, TGetStart GetStart)
    {
        for (int32 Index = 1; Index < Items.Num(); ++Index)
        {
            if (GetStart(Items[Index]) < GetStart(Items[Index - 1]))
            {
                return false;
            }
        }
        return true;
    }
}

bool UTNWKSceneAsset::ValidateScene(TArray<FString>& OutErrors) const
{
    const int32 ErrorsBefore = OutErrors.Num();
    const FString Name = SceneId.IsNone() ? GetName() : SceneId.ToString();

    if (SceneId.IsNone())
    {
        OutErrors.Add(FString::Printf(TEXT("%s: SceneId is empty."), *Name));
    }
    if (Sequence.IsNull())
    {
        OutErrors.Add(FString::Printf(TEXT("%s: no Level Sequence. Story scenes run in engine (D-CH-07)."), *Name));
    }

    if (CastSlots.Num() > TNWKScene::MaxCast)
    {
        OutErrors.Add(FString::Printf(TEXT("%s: %d cast slots; at most %d."), *Name, CastSlots.Num(), TNWKScene::MaxCast));
    }
    TSet<FName> Roles;
    TSet<FName> Tags;
    for (const FTNWKSceneCastSlot& Slot : CastSlots)
    {
        if (Slot.Role.IsNone() || Slot.BindingTag.IsNone())
        {
            OutErrors.Add(FString::Printf(TEXT("%s: a cast slot has no role or no binding tag."), *Name));
            continue;
        }
        bool bRoleAlready = false;
        Roles.Add(Slot.Role, &bRoleAlready);
        if (bRoleAlready)
        {
            OutErrors.Add(FString::Printf(TEXT("%s: role %s appears twice."), *Name, *Slot.Role.ToString()));
        }
        bool bTagAlready = false;
        Tags.Add(Slot.BindingTag, &bTagAlready);
        if (bTagAlready)
        {
            OutErrors.Add(FString::Printf(TEXT("%s: binding tag %s appears twice."), *Name, *Slot.BindingTag.ToString()));
        }
    }

    TSet<FName> Variants;
    for (const FTNWKSceneVariantRule& Rule : VariantRules)
    {
        if (Rule.VariantId.IsNone())
        {
            OutErrors.Add(FString::Printf(TEXT("%s: a variant rule has no variant ID."), *Name));
        }
        Variants.Add(Rule.VariantId);
        for (const FTNWKSceneCondition& Condition : Rule.AllOf)
        {
            if (!ConditionKeyListed(*this, Condition))
            {
                OutErrors.Add(FString::Printf(
                    TEXT("%s: variant %s reads %s, which the scene does not list; conditions read only the snapshot."),
                    *Name, *Rule.VariantId.ToString(), *Condition.Key.ToString()));
            }
        }
    }
    if (DefaultVariant.IsNone())
    {
        OutErrors.Add(FString::Printf(TEXT("%s: DefaultVariant is empty."), *Name));
    }

    if (LineGates.Num() > TNWKScene::MaxLineGates)
    {
        OutErrors.Add(FString::Printf(TEXT("%s: %d line gates; at most %d."), *Name, LineGates.Num(), TNWKScene::MaxLineGates));
    }
    if (!IsSortedBy(LineGates, [](const FTNWKSceneLineGate& Gate) { return Gate.AtSeconds; }))
    {
        OutErrors.Add(FString::Printf(TEXT("%s: line gates are not in time order."), *Name));
    }
    for (const FTNWKSceneLineGate& Gate : LineGates)
    {
        if (Gate.ConversationId.IsNone() || Gate.LineId.IsNone())
        {
            OutErrors.Add(FString::Printf(TEXT("%s: a line gate has no conversation or line ID."), *Name));
        }
    }

    for (const FTNWKMusicSilenceWindow& Window : MusicSilence)
    {
        if (Window.EndSeconds <= Window.StartSeconds)
        {
            OutErrors.Add(FString::Printf(TEXT("%s: a MusicSilence window ends before it starts."), *Name));
        }
    }

    if (!IsSortedBy(InteractiveSpans, [](const FTNWKSceneInteractiveSpan& Span) { return Span.StartSeconds; }))
    {
        OutErrors.Add(FString::Printf(TEXT("%s: interactive spans are not in time order."), *Name));
    }
    for (int32 Index = 0; Index < InteractiveSpans.Num(); ++Index)
    {
        const FTNWKSceneInteractiveSpan& Span = InteractiveSpans[Index];
        if (Span.EndSeconds < Span.StartSeconds)
        {
            OutErrors.Add(FString::Printf(TEXT("%s: interactive span %d ends before it starts."), *Name, Index));
        }
        if (Index > 0 && Span.StartSeconds < InteractiveSpans[Index - 1].EndSeconds)
        {
            OutErrors.Add(FString::Printf(TEXT("%s: interactive spans %d and %d overlap."), *Name, Index - 1, Index));
        }
    }

    if (bSeamless && CoverPolicy == ETNWKSceneCoverPolicy::StartsBehindCover)
    {
        OutErrors.Add(FString::Printf(TEXT("%s: a seamless scene cannot start behind cover (CIN-02)."), *Name));
    }

    return OutErrors.Num() == ErrorsBefore;
}

#if WITH_EDITOR
EDataValidationResult UTNWKSceneAsset::IsDataValid(FDataValidationContext& Context) const
{
    EDataValidationResult Result = Super::IsDataValid(Context);
    TArray<FString> Errors;
    if (!ValidateScene(Errors))
    {
        for (const FString& Error : Errors)
        {
            Context.AddError(FText::FromString(Error));
        }
        Result = EDataValidationResult::Invalid;
    }
    return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
