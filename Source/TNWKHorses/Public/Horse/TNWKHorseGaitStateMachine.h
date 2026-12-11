#pragma once

// The gait state machine (HRS-02): pure logic with no world, so it is tested directly
// (TNWK.Horses.GaitTransitions) and shared by saddle horses and, later, draught teams.
//
// Rules:
// - Pace intent (0 to 1) is held, never tapped: trigger depth on a DualShock 4 or a held
//   key on keyboard (US-HOR-01 criterion 7). It picks a desired gait by threshold, with
//   hysteresis on the way down.
// - Moving gaits change one step at a time (walk, trot, canter, gallop) and only after
//   the current gait's minimum dwell. A horse never jumps from walk to gallop.
// - Zero pace from any moving gait enters Stop at once; Stop settles into Stand below
//   the stand speed, or picks back up into Walk if pace returns.
// - Back is entered only from Stand, at near-zero speed, with back intent and no pace.
// - Rear is entered from Stand, Stop, Walk, Trot or Back, runs its full duration, and
//   ends in Stand. It ignores input while it plays. Canter and gallop must slow first;
//   fear (US-HOR-02) requests the stop.
// - When gallop is not allowed (the horse is winded), a galloping horse drops to canter
//   immediately and pace is capped at canter.

#include "CoreMinimal.h"
#include "Horse/TNWKHorseGaitTypes.h"

struct TNWKHORSES_API FTNWKGaitInput
{
    /** 0 to 1. */
    float PaceIntent = 0.0f;
    bool bBackIntent = false;
    bool bRearRequested = false;
    bool bGallopAllowed = true;
    /** Signed speed along the horse's facing, metres per second. */
    float ForwardSpeedMetresPerSecond = 0.0f;
};

class TNWKHORSES_API FTNWKGaitStateMachine
{
public:
    FTNWKGaitStateMachine();
    explicit FTNWKGaitStateMachine(const FTNWKHorseGaitTable& InTable);

    void SetTable(const FTNWKHorseGaitTable& InTable);
    const FTNWKHorseGaitTable& GetTable() const { return Table; }

    /** Steps the machine and returns the gait after the step. */
    ETNWKHorseGait Advance(const FTNWKGaitInput& Input, float DeltaSeconds);

    /** Puts the machine in a gait directly, for spawning a horse already moving or restoring a scene. */
    void Reset(ETNWKHorseGait Gait = ETNWKHorseGait::Stand);

    ETNWKHorseGait GetGait() const { return Gait; }
    ETNWKHorseGait GetPreviousGait() const { return PreviousGait; }
    float GetTimeInGait() const { return TimeInGait; }

    /** True for Walk, Trot, Canter and Gallop. */
    static bool IsForwardGait(ETNWKHorseGait InGait);

    /**
     * The gait a pace intent asks for, given the current gait for hysteresis. Returns Stand
     * for no pace. Never returns Stop, Back or Rear.
     */
    ETNWKHorseGait DesiredGaitForPace(float PaceIntent, ETNWKHorseGait Current, bool bGallopAllowed) const;

private:
    void EnterGait(ETNWKHorseGait NewGait);
    static ETNWKHorseGait StepToward(ETNWKHorseGait Current, ETNWKHorseGait Desired);

    FTNWKHorseGaitTable Table;
    ETNWKHorseGait Gait = ETNWKHorseGait::Stand;
    ETNWKHorseGait PreviousGait = ETNWKHorseGait::Stand;
    float TimeInGait = 0.0f;
};
