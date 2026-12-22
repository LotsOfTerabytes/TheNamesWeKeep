// The Names We Keep: unofficial fan concept. When two riders talk, and when they stop to ride (US-AUD-04, DLG-06).
#pragma once

#include "Barks/TNWKBarkTypes.h"
#include "Conversation/TNWKConversationTypes.h"
#include "CoreMinimal.h"
#include "Templates/Function.h"
#include "TNWKRidingTalk.generated.h"

/** Two people travelling together. Speeds are over the ground, in metres a second. */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKRideState
{
    GENERATED_BODY()

    /** Participant IDs, `amos` and `rosa`. The first is the listener who must stay in range: the player. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Riding")
    FName RiderA;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Riding")
    FName RiderB;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Riding")
    float DistanceCm = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Riding")
    float SpeedA = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Riding")
    float SpeedB = 0.f;

    /** Something ahead needs watching: a bad ford, a stranger, a shying horse. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Riding")
    bool bNeedsAttention = false;
};

/** Pure decisions; `UTNWKTalkDirector` carries them out. Range itself is the conversation director's (12 m out, 10 m back). */
class TNWKAUDIO_API FTNWKRidingTalk
{
public:
    enum class EAsk : uint8 { Nothing, Begin, Hold, GoOn };

    static constexpr float TalkWithinCm = 1000.f;
    static constexpr float HysteresisCm = 200.f;
    /** Between a canter (6 m/s) and a gallop (13 m/s): nobody holds a conversation at a gallop. */
    static constexpr float TooFast = 8.5f;
    static constexpr float SlowEnough = 7.5f;
    static constexpr float SettleSeconds = 0.5f;
    static constexpr float SideBySideSeconds = 4.f;
    static constexpr float BetweenTalks = 75.f;

    /** bTalking: a riding conversation is live, held or not. */
    EAsk Tick(float DeltaSeconds, const FTNWKRideState& Ride, bool bTalking);

    /** Begin was asked for and there was nothing to say; ask again later. */
    void NothingToSay() { SinceTalk = 0.f; }
    void Reset();
    bool IsHeld() const { return bHeld; }

    static TArray<FTNWKRideTalk> BuiltInTalks();

    /** The first talk these two may have now, either way round. */
    static const FTNWKRideTalk* Choose(const TArray<FTNWKRideTalk>& Talks, const FTNWKRideState& Ride, FName Mission,
        const TArray<FName>& Heard, TFunctionRef<bool(FName)> IsMissionComplete, TFunctionRef<bool(FName)> HasLine);

    /** Ready for the director, with whatever bridge lines each rider has in the database. */
    static TSharedRef<FTNWKConversationDefinition> MakeDefinition(const FTNWKRideTalk& Talk, TFunctionRef<bool(FName)> HasLine);

private:
    float Together = 0.f;
    float SinceTalk = BetweenTalks;
    float Wanting = 0.f;
    bool bHeld = false;
};
