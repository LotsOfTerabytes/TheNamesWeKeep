// The Names We Keep: unofficial fan concept. Data assets for the conversation director (US-AUD-03).
#pragma once

#include "CoreMinimal.h"
#include "Conversation/TNWKConversationTypes.h"
#include "Engine/DataAsset.h"
#include "TNWKConversationAssets.generated.h"

/** `DA_Conversation_<id>`. US-AUD-02's screenplay importer writes these; hand-made ones are for prototypes. */
UCLASS(BlueprintType)
class TNWKAUDIO_API UTNWKConversationAsset : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversation")
    FTNWKConversationDefinition Definition;
};

/**
 * Prototype line set until US-AUD-02's `UTNWKLineDatabase` lands (compiled `DA_Lines_<chunk>`). `TEMP_` lines
 * (D-CH-16) may be referenced here and must never reach a shipping configuration.
 */
UCLASS(BlueprintType)
class TNWKAUDIO_API UTNWKLineSetAsset : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lines")
    TArray<FTNWKLineRecord> Lines;
};

/** Director tunables as data. */
UCLASS(BlueprintType)
class TNWKAUDIO_API UTNWKConversationTuningAsset : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tuning")
    FTNWKConversationDirectorTuning Tuning;
};
