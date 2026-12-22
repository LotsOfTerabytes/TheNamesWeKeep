#include "ChangePolicy/TNWKWorldView.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

FTNWKWorldView FTNWKWorldView::Make(const FVector& InLocation, const FRotator& Rotation, double FovDegrees, double AspectRatio)
{
    constexpr double Margin = 1.05;
    constexpr double WideScreen = 16.0 / 9.0;
    const double Aspect = AspectRatio > 0.1 ? AspectRatio : WideScreen;

    FTNWKWorldView View;
    View.Location = InLocation;
    const FRotationMatrix Axes(Rotation);
    View.Forward = Axes.GetUnitAxis(EAxis::X);
    View.Right = Axes.GetUnitAxis(EAxis::Y);
    View.Up = Axes.GetUnitAxis(EAxis::Z);
    // Whether the engine holds the width or the height as the window changes shape, this covers the larger of the two.
    const double Tangent = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(FovDegrees, 5.0, 170.0) * 0.5)) * Margin;
    View.TanHalfHeight = Tangent / FMath::Min(Aspect, WideScreen);
    View.TanHalfWidth = FMath::Max(Tangent, View.TanHalfHeight * Aspect);
    return View;
}

bool FTNWKWorldView::CanSee(const FBox& Bounds, double MaxDistance) const
{
    if (!Bounds.IsValid || Bounds.ComputeSquaredDistanceToPoint(Location) > FMath::Square(MaxDistance))
    {
        return false;
    }
    const FVector Centre = Bounds.GetCenter() - Location;
    const FVector Extent = Bounds.GetExtent();
    // The box is outside when it lies wholly behind one plane; each plane passes through the camera.
    const auto IsOutside = [&Centre, &Extent](const FVector& InwardNormal)
    {
        const double Reach = FMath::Abs(InwardNormal.X) * Extent.X + FMath::Abs(InwardNormal.Y) * Extent.Y + FMath::Abs(InwardNormal.Z) * Extent.Z;
        return FVector::DotProduct(InwardNormal, Centre) + Reach < 0.0;
    };
    return !IsOutside(Forward)
        && !IsOutside(Forward * TanHalfWidth + Right) && !IsOutside(Forward * TanHalfWidth - Right)
        && !IsOutside(Forward * TanHalfHeight + Up) && !IsOutside(Forward * TanHalfHeight - Up);
}

void TNWKWorldViews::Gather(const UWorld& World, FTNWKWorldViews& OutViews, bool& bOutCut)
{
    OutViews.Reset();
    bOutCut = false;
    for (FConstPlayerControllerIterator It = World.GetPlayerControllerIterator(); It; ++It)
    {
        const APlayerController* Player = It->Get();
        const APlayerCameraManager* Camera = Player && Player->IsLocalController() ? Player->PlayerCameraManager.Get() : nullptr;
        if (!Camera)
        {
            continue;
        }
        FVector ViewLocation;
        FRotator ViewRotation;
        Player->GetPlayerViewPoint(ViewLocation, ViewRotation);
        int32 Width = 0;
        int32 Height = 0;
        Player->GetViewportSize(Width, Height);
        OutViews.Add(FTNWKWorldView::Make(ViewLocation, ViewRotation, Camera->GetFOVAngle(),
            Height > 0 ? static_cast<double>(Width) / Height : 0.0));
        bOutCut |= Camera->bGameCameraCutThisFrame != 0;
    }
}

bool TNWKWorldViews::AnyCanSee(TConstArrayView<FTNWKWorldView> Views, const FBox& Bounds)
{
    for (const FTNWKWorldView& View : Views)
    {
        if (View.CanSee(Bounds))
        {
            return true;
        }
    }
    return false;
}
