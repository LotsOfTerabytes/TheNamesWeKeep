#include "Player/TNWKPlayerTypes.h"

DEFINE_LOG_CATEGORY(LogTNWKPlayer);

FTNWKCameraView FTNWKCameraView::Blend(const FTNWKCameraView& From, const FTNWKCameraView& To, float Alpha)
{
    const float A = FMath::Clamp(Alpha, 0.0f, 1.0f);
    FTNWKCameraView Out;
    Out.Location = FMath::Lerp(From.Location, To.Location, static_cast<double>(A));
    const FQuat Q = FQuat::Slerp(From.Rotation.Quaternion(), To.Rotation.Quaternion(), A);
    Out.Rotation = Q.Rotator();
    Out.Rotation.Roll = 0.0;
    Out.FieldOfView = FMath::Lerp(From.FieldOfView, To.FieldOfView, A);
    return Out;
}

void FTNWKCameraView::Difference(const FTNWKCameraView& A, const FTNWKCameraView& B, float& OutDistanceCm, float& OutAngleDeg)
{
    OutDistanceCm = static_cast<float>(FVector::Distance(A.Location, B.Location));
    OutAngleDeg = FMath::RadiansToDegrees(static_cast<float>(A.Rotation.Quaternion().AngularDistance(B.Rotation.Quaternion())));
}
