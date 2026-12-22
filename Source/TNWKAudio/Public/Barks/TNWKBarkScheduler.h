// The Names We Keep: unofficial fan concept. Who says what in passing, and how often (US-AUD-04, DLG-12). No world here:
// the tests run a 30-minute session in a moment.
#pragma once

#include "Barks/TNWKBarkTypes.h"
#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Templates/Function.h"

struct FTNWKBarkTuning
{
    /** DLG-12: no bark again within 10 minutes of play. */
    float LineCooldown = 600.f;
    /** One person doesn't chatter. */
    float SpeakerGap = 25.f;
    /** Nor does the whole yard. */
    float AnyoneGap = 5.f;
    /** A remark about something a second ago is worse than none. */
    float StaleAfter = 1.f;
    float GreetWithinCm = 380.f;
    /** Walk this far off and coming back is a new arrival. */
    float LeftBeyondCm = 1200.f;
    /** A greeting is not repeated for this long however often the player comes and goes. */
    float GreetAgain = 240.f;
    /** Near somebody this long with nothing said: they may make a remark. */
    float RemarkAfter = 45.f;
};

class TNWKAUDIO_API FTNWKBarkScheduler
{
public:
    using FAllowed = TFunctionRef<bool(const FTNWKBarkLine&)>;
    using FPlay = TFunctionRef<bool(const FTNWKBarkLine&)>;

    explicit FTNWKBarkScheduler(int32 Seed = 1903);

    /** Barks made only of lines already in the script. */
    static TArray<FTNWKBarkLine> BuiltInLines();

    void SetLines(const TArray<FTNWKBarkLine>& InLines);
    int32 GetLineCount() const { return Lines.Num(); }

    /** Something happened that Speaker could remark on. Said within a second or not at all. */
    void Request(FName Speaker, FName Event);

    /** Where a resident is from the player, a few times a second. Turns into greetings and remarks. */
    void SetDistance(FName Resident, float DistanceCm, float DeltaSeconds);
    void Forget(FName Resident);

    /** Allowed says whether a line may play now (story, loaded). Play tries to say it and returns whether it could. */
    void Tick(float DeltaSeconds, FAllowed Allowed, FPlay Play);

    double GetTime() const { return Now; }
    int32 GetPendingCount() const { return Pending.Num(); }

    void WriteMemory(FTNWKTalkMemory& Out) const;
    void ReadMemory(const FTNWKTalkMemory& In);

    FTNWKBarkTuning Tuning;

private:
    struct FPending
    {
        FName Speaker;
        FName Event;
        double At = 0.0;
    };
    struct FSaid
    {
        double At = 0.0;
        int32 Times = 0;
    };
    struct FNearby
    {
        FName Who;
        double GreetedAt = -1.0e9;
        float QuietFor = 0.f;
        bool bNear = false;
    };

    int32 Choose(FName Speaker, FName Event, FAllowed Allowed);

    TArray<FTNWKBarkLine> Lines;
    TMap<TPair<FName, FName>, TArray<int32>> BySpeakerAndEvent;
    TMap<FName, FSaid> Said;
    TMap<FName, double> SpokeAt;
    TArray<FPending> Pending;
    TArray<FNearby> Nearby;
    FRandomStream Random;
    double Now = 0.0;
    double AnyoneAt = -1.0e9;
};
