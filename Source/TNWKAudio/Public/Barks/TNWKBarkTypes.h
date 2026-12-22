// The Names We Keep: unofficial fan concept. Data for barks, riding talk and what people remember saying (US-AUD-04).
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TNWKBarkTypes.generated.h"

/** Events people remark on. Any other name works too: a new event is a name and some rows. */
namespace TNWKBarkEvents
{
    /** The player walks up. */
    inline FName Greet() { return FName(TEXT("Greet")); }
    /** The player has been about for a while and nobody has spoken. */
    inline FName Remark() { return FName(TEXT("Remark")); }
    /** The player sits down by the fire. */
    inline FName ByTheFire() { return FName(TEXT("ByTheFire")); }
    /** DLG-12: something the player is carrying won't go through. */
    inline FName WontFit() { return FName(TEXT("WontFit")); }
    inline FName DoorComesOff() { return FName(TEXT("DoorComesOff")); }
    inline FName Bumped() { return FName(TEXT("Bumped")); }
    inline FName AtThePress() { return FName(TEXT("AtThePress")); }
}

/** One line somebody may say when something happens. The words live in the line database under `LineId`. */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKBarkLine
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bark")
    FName Speaker;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bark")
    FName Event;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bark")
    FName LineId;

    /** Only once this mission is complete, so nobody quotes a scene before it happens. None: from the start. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bark")
    FName After;

    /** Not once this mission is complete. None: always. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bark")
    FName Until;

    /** Said once in a whole playthrough. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bark")
    bool bOnce = false;
};

/** Talk between two people riding together, played once. */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKRideTalk
{
    GENERATED_BODY()

    /** Also the prefix of its bridge lines: `<TalkId>_<speaker>_bridge_01` and on. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Riding")
    FName TalkId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Riding")
    FName RiderA;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Riding")
    FName RiderB;

    /** Only while this mission runs. None: any time. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Riding")
    FName Mission;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Riding")
    FName After;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Riding")
    FName Until;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Riding")
    TArray<FName> Lines;
};

/** Optional `DA_BarkSet`: replaces the rows in code. */
UCLASS(BlueprintType)
class TNWKAUDIO_API UTNWKBarkSet : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Barks")
    TArray<FTNWKBarkLine> Barks;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Barks")
    TArray<FTNWKRideTalk> RideTalks;
};

USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKSaidLine
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
    FName LineId;

    /** Seconds of play since it was last said. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
    float SecondsAgo = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
    int32 Times = 0;
};

/** What has been said this playthrough, for the save. It holds no opinion of the player and no story fact. */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKTalkMemory
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
    TArray<FTNWKSaidLine> Said;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
    TArray<FName> RideTalksHeard;
};
