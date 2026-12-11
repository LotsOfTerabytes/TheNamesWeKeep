// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-01 Mercy daily life: reactions to story state, as data.
//
// A rule maps a played acknowledgement (reactions.json) or a story condition to behaviour:
// ack.supper.refusal makes one resident eat standing apart at the next supper; C4_04 keeps Tom from
// beginning his usual supper routine; ack.mercy.talk pauses ambient talk near Amos.
// Rules are applied to each resident only while it is unseen or under cover (D-WS-04); actors store
// nothing about the player's acts, the rule is re-derived from story state after every change and load.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DailyLife/TNWKDailyLifeTypes.h"
#include "TNWKStoryReactionTable.generated.h"

USTRUCT(BlueprintType)
struct TNWKAI_API FTNWKStoryReactionRule
{
    GENERATED_BODY()

    /** Name used in logs and validation. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life")
    FName RuleId;

    /** Played acknowledgement that triggers the rule, for example "ack.supper.refusal". Empty: the gate alone decides. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life")
    FName AcknowledgementId;

    /** Story condition that must also hold. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life")
    FTNWKStoryGate Gate;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life")
    ETNWKReactionEffect Effect = ETNWKReactionEffect::ReplaceActivity;

    /** Residents the rule applies to; empty means every scheduled resident. With bPickOne, the candidates in order. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life")
    TArray<FName> Residents;

    /** Pick exactly one resident on the roster, seeded by the acknowledgement's journal position, so loads agree. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life")
    bool bPickOne = false;

    /** Activity replaced, for example "meal.supper". */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life", meta = (EditCondition = "Effect == ETNWKReactionEffect::ReplaceActivity"))
    FName WhenActivity;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life", meta = (EditCondition = "Effect == ETNWKReactionEffect::ReplaceActivity"))
    FName ReplacementActivity;

    /** Place for the replacement; empty keeps the block's place. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life", meta = (EditCondition = "Effect == ETNWKReactionEffect::ReplaceActivity"))
    FName ReplacementPlace;

    /** Interactables for the replacement; empty means stand at the place. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life", meta = (EditCondition = "Effect == ETNWKReactionEffect::ReplaceActivity"))
    TArray<FName> ReplacementInteractables;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life", meta = (EditCondition = "Effect == ETNWKReactionEffect::ReplaceActivity"))
    FName ReplacementVerb;

    /** For acknowledgement rules: game minutes the rule lasts after the acknowledgement played (1440 covers the next supper once). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life", meta = (ClampMin = "1"))
    int32 LastsMinutes = 1440;

    /** For PauseAmbientTalk: distance from the player within which talk pauses, in centimetres (6 m). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life", meta = (EditCondition = "Effect == ETNWKReactionEffect::PauseAmbientTalk"))
    float AmbientTalkRadius = 600.0f;
};

UCLASS(BlueprintType, meta = (DisplayName = "TNWK Story Reaction Table"))
class TNWKAI_API UTNWKStoryReactionTable : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life")
    TArray<FTNWKStoryReactionRule> Rules;
};
