#include "Cover/TNWKCoverLayout.h"

#include "Fonts/SlateFontInfo.h"

namespace TNWKCoverLayout
{
    float LayoutScale(const FVector2f& PhysicalSize)
    {
        if (PhysicalSize.X <= 0.0f || PhysicalSize.Y <= 0.0f)
        {
            return 1.0f;
        }
        return FMath::Min(PhysicalSize.X / ReferenceWidth, PhysicalSize.Y / ReferenceHeight);
    }

    float TextScale(const FVector2f& PhysicalSize)
    {
        return FMath::Max(LayoutScale(PhysicalSize), TextScaleFloor);
    }

    float PlayerTextMultiplier(ETNWKTextRole Role, ETNWKTextSize Size)
    {
        switch (Role)
        {
        case ETNWKTextRole::Body:
            return Size == ETNWKTextSize::Percent150 ? 1.5f : Size == ETNWKTextSize::Percent125 ? 1.25f : 1.0f;
        case ETNWKTextRole::Small:
            return Size == ETNWKTextSize::Percent150 ? 1.5f : Size == ETNWKTextSize::Percent125 ? 1.2f : 1.0f;
        default:
            return 1.0f;
        }
    }

    float EffectiveTextPx(float ReferencePx, ETNWKTextRole Role, ETNWKTextSize Size, const FVector2f& PhysicalSize)
    {
        return ReferencePx * PlayerTextMultiplier(Role, Size) * TextScale(PhysicalSize);
    }

    float PxToSlateFontSize(float Px)
    {
        return Px * 72.0f / static_cast<float>(FontConstants::RenderDPI);
    }

    FMargin HudMargin(bool bWide)
    {
        return bWide ? FMargin(96.0f, 64.0f) : FMargin(48.0f, 32.0f);
    }

    FLinearColor Hex(const TCHAR* InHex, float Alpha)
    {
        FLinearColor Colour(FColor::FromHex(InHex));
        Colour.A = Alpha;
        return Colour;
    }
}
