#pragma once

#include "CoreMinimal.h"

class UWorld;

/** One camera's culling frustum, widened by 5%, for the never-in-view rule (D-WS-04). */
struct TNWKWORLD_API FTNWKWorldView
{
    /** Nothing changes in view nearer than this (WORLD_STREAMING_ARCHITECTURE.md §2). */
    static constexpr double NeverInViewDistance = 6000.0;

    FVector Location = FVector::ZeroVector;
    FVector Forward = FVector::ForwardVector;
    FVector Right = FVector::RightVector;
    FVector Up = FVector::UpVector;
    double TanHalfWidth = 1.0;
    double TanHalfHeight = 1.0;

    static FTNWKWorldView Make(const FVector& InLocation, const FRotator& Rotation, double FovDegrees, double AspectRatio);

    /** True if any of Bounds may be inside the frustum and nearer than MaxDistance. Errs toward true. */
    bool CanSee(const FBox& Bounds, double MaxDistance = NeverInViewDistance) const;
};

using FTNWKWorldViews = TArray<FTNWKWorldView, TInlineAllocator<4>>;

namespace TNWKWorldViews
{
    /** Every local player's current camera, scene cameras included. OutCut is set if one of them cut this frame. */
    TNWKWORLD_API void Gather(const UWorld& World, FTNWKWorldViews& OutViews, bool& bOutCut);
    TNWKWORLD_API bool AnyCanSee(TConstArrayView<FTNWKWorldView> Views, const FBox& Bounds);
}
