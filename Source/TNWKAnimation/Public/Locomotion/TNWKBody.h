// The Names We Keep: unofficial fan concept. Original work.
//
// A living body from plain facts (US-ANI-03): give it where the person is, what they are trying to do and what they hold,
// and it returns every joint. Feet are planted in the world and stay there until they step, so they cannot slide; stride
// and cadence follow the real speed; the trunk leans into starts, stops and turns; hands land on what they hold; and a
// person standing still still breathes, shifts their weight and looks about. No assets, no allocation, no randomness that
// is not seeded.

#pragma once

#include "Balance/TNWKBalance.h"
#include "CoreMinimal.h"
#include "Interaction/TNWKInteractionTypes.h"
#include "Locomotion/TNWKFigurePose.h"
#include "Locomotion/TNWKGroundProbe.h"
#include "Math/RandomStream.h"

enum class ETNWKBodyPose : uint8
{
    /** On their feet: standing, walking, running, carrying. */
    OnFoot,
    Sit,
    Ride
};

struct TNWKANIMATION_API FTNWKBodyInput
{
    double DeltaSeconds = 0.0;

    /** World position of the ground under the body, and the way it faces. */
    FVector Location = FVector::ZeroVector;
    double YawDegrees = 0.0;
    /** What the person is trying to do now (stick or keys times speed). It may be left at zero; with it the body starts to move in the same frame. */
    FVector WantedVelocity = FVector::ZeroVector;
    ETNWKBodyPose Pose = ETNWKBodyPose::OnFoot;
    /** Null walks on flat ground at Location's height. */
    const ITNWKGroundProbe* Ground = nullptr;

    /** This person's share of what they carry. */
    double LoadKg = 0.0;
    ETNWKSizeClass LoadSize = ETNWKSizeClass::Small;
    /** Hands that hold something, side 0 left and 1 right: the palm goes exactly here (world), and gestures leave it alone (DLG-07). */
    bool bHold[2] = { false, false };
    FVector HoldAt[2] = { FVector::ZeroVector, FVector::ZeroVector };

    /** Eyes on something (world). Heads turn only as far as necks do. */
    bool bLook = false;
    FVector LookAt = FVector::ZeroVector;

    bool bSpeaking = false;
    /** In a conversation and not speaking: small nods. */
    bool bListening = false;

    /** From FTNWKBalance; leave it alone when there is none. */
    FTNWKBalanceOutput Balance;
};

struct TNWKANIMATION_API FTNWKBodyOutput
{
    FTNWKFigurePose Pose;

    /** A foot came down this frame, for sound, dust and rumble: where, and how hard (0 to 1). */
    bool bFootDown[2] = { false, false };
    FVector FootAt[2] = { FVector::ZeroVector, FVector::ZeroVector };
    float FootWeight[2] = { 0.0f, 0.0f };

    /** Distance from each holding palm to its target (world cm); zero for a free hand. The HandHandleProbe of US-ANI-03. */
    double HandError[2] = { 0.0, 0.0 };
    /** Horizontal speed the body believes it has, cm/s. */
    double Speed = 0.0;
};

class TNWKANIMATION_API FTNWKBody
{
public:
    explicit FTNWKBody(const FTNWKFigureProportions& InBody = FTNWKFigureProportions(), int32 Seed = 0);

    /** Once per frame, after the person has moved. A jump of more than 1.5 m counts as being placed, not as walking. */
    const FTNWKBodyOutput& Tick(const FTNWKBodyInput& In);

    /** The person has been placed somewhere else: stand there at ease. */
    void Reset() { bStarted = false; }
    const FTNWKBodyOutput& GetOutput() const { return Out; }
    const FTNWKFigureProportions& GetProportions() const { return Body; }

    /** World position of a planted or swinging foot, for tests and footprints. */
    bool IsPlanted(int32 Side) const { return !Feet[Side].bSwing; }
    FVector GetFootWorld(int32 Side) const { return Feet[Side].Ground; }

private:
    struct FFoot
    {
        /** Contact point on the ground, world; the leg ends AnkleHeight above it. */
        FVector Ground = FVector::ZeroVector;
        double Yaw = 0.0;
        /** Heel raised (above zero) or toes raised (below), degrees. */
        double Heel = 0.0;
        /** Share of the stance or of the swing that has passed. */
        double Part = 0.0;
        /** Share of the swing per second. */
        double Rate = 0.0;
        bool bSwing = false;

        FVector From = FVector::ZeroVector;
        double FromYaw = 0.0;
        double FromHeel = 0.0;
        FVector FromNormal = FVector::UpVector;
        /** Where the swing is going; its height comes from the ground probe. */
        FVector Target = FVector::ZeroVector;
        FVector ProbedAt = FVector::ZeroVector;
        double ProbedZ = 0.0;
        FVector Normal = FVector::UpVector;
        /** Where the leg must end in the world this frame. */
        FVector End = FVector::ZeroVector;
    };

    struct FGait
    {
        double Run = 0.0;
        /** Two steps make one cycle. */
        double CyclesPerSecond = 1.0;
        double Stance = 0.6;
        double Travel = 60.0;
        double Front = 0.4;
        double HalfWidth = 9.0;
        double Lift = 8.0;
    };

    void Start(const FTNWKBodyInput& In);
    FGait MakeGait(const FTNWKBodyInput& In, double Speed) const;
    FVector NeutralFoot(const FTNWKBodyInput& In, int32 Side, double HalfWidth) const;
    void ProbeFoot(const FTNWKBodyInput& In, FFoot& Foot) const;
    void RaiseFoot(FFoot& Foot) const;
    double Cycle(const FFoot& Foot, const FGait& Gait) const;
    void TickFeet(const FTNWKBodyInput& In, const FGait& Gait, double Step);
    void SettleHips(const FTNWKBodyInput& In, const FGait& Gait, double Step);
    void TickMind(const FTNWKBodyInput& In, double Step);
    void PoseTrunk(const FTNWKBodyInput& In, const FGait& Gait, double Step, FTNWKFigurePose& Pose);
    void PoseArms(const FTNWKBodyInput& In, const FGait& Gait, double Step, FTNWKFigurePose& Pose);
    void PoseHead(const FTNWKBodyInput& In, double Step, FTNWKFigurePose& Pose);
    void PoseLegs(const FTNWKBodyInput& In, FTNWKFigurePose& Pose) const;
    /** Hip joint in figure space for the hips as they are now. */
    FVector HipAt(int32 Side) const;
    /** Leg end (figure space) of a foot on the ground with its heel raised around the ball. */
    FVector RaisedEnd(const FTNWKBodyInput& In, const FFoot& Foot, double HeelDegrees) const;
    /** The ground's slope under a foot, eased from the last step's to the next one's through a swing. */
    static FVector SlopeUnder(const FFoot& Foot);
    FVector ToFigure(const FTNWKBodyInput& In, const FVector& World) const;

    FTNWKFigureProportions Body;
    FRandomStream Random;
    FTNWKBodyOutput Out;

    FFoot Feet[2];
    FVector LastLocation = FVector::ZeroVector;
    FVector Velocity = FVector::ZeroVector;
    FVector Acceleration = FVector::ZeroVector;
    double LastYaw = 0.0;
    double TurnRate = 0.0;
    double StillSeconds = 0.0;
    /** Pushing the stick against a wall stops looking like a start after a moment. */
    double StalledSeconds = 0.0;
    /** The body's height, following the ground more smoothly than a capsule on a step does. */
    double FloorZ = 0.0;
    /** How far that leaves the body below the capsule, figure cm (negative above). */
    double Behind = 0.0;
    double Moving = 0.0;

    FTNWKSpring HipDrop;
    FTNWKSpring HipSide;
    FTNWKSpring HipAhead;
    FTNWKSpring LeanForward;
    FTNWKSpring LeanRight;
    FTNWKSpring ArmSwing;
    FTNWKSpring ArmsMoving;
    FTNWKSpring ArmsRunning;
    FTNWKSpring HeadYaw;
    FTNWKSpring HeadPitch;
    FTNWKSpring WeightShift;
    FTNWKSpring Impact;
    double Hold[2] = { 0.0, 0.0 };

    double BreathPhase = 0.0;
    double Effort = 0.0;
    double ShiftTarget = 0.0;
    double ShiftIn = 3.0;
    double GlanceIn = 2.0;
    double GlanceYaw = 0.0;
    double GlancePitch = 0.0;
    bool bGlancing = false;

    /** One gesture at a time while speaking: which hands, how high, how far through. */
    double GestureAge = 0.0;
    double GestureLength = 0.0;
    double GestureIn = 0.2;
    double GestureLift = 1.0;
    double GestureOpen = 0.0;
    int32 GestureHands = 0;
    double TalkPhase = 0.0;
    double Talk = 0.0;
    double NodAge = 10.0;
    double NodIn = 3.0;

    FTNWKFigurePose PoseFrom;
    double PoseBlend = 1.0;
    ETNWKBodyPose LastPose = ETNWKBodyPose::OnFoot;
    bool bWalking = false;
    bool bStarted = false;
};
