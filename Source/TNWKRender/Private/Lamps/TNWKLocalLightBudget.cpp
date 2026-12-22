#include "Lamps/TNWKLocalLightBudget.h"

#include "TNWKPresetSubsystem.h"

FTNWKLightLimits FTNWKLightLimits::For(ETNWKPreset Preset)
{
	switch (Preset)
	{
	case ETNWKPreset::Lowest: return { 2, 24 };
	case ETNWKPreset::High: return { 12, 120 };
	default: return { 4, 48 };
	}
}

void FTNWKLocalLightBudget::Share(TArrayView<FTNWKLightRequest*> Requests, const FTNWKLightLimits& Limits, double Now)
{
	const auto Rank = [](const FTNWKLightRequest& Request, bool bIncumbent)
	{
		return (Request.bFire ? 2.0e6 : 0.0) + (Request.bHero ? 1.0e6 : 0.0) + FMath::Min(static_cast<double>(Request.ScreenSize), 1.0e3) * (bIncumbent ? 1.25 : 1.0);
	};

	Order.Reset(Requests.Num());
	for (int32 Index = 0; Index < Requests.Num(); ++Index)
	{
		Order.Add(Index);
	}
	Order.Sort([&](int32 A, int32 B)
	{
		const double RankA = Rank(*Requests[A], Requests[A]->bDrawn);
		const double RankB = Rank(*Requests[B], Requests[B]->bDrawn);
		return RankA != RankB ? RankA > RankB : A < B;
	});
	for (int32 Place = 0; Place < Order.Num(); ++Place)
	{
		Requests[Order[Place]]->bDrawn = Place < Limits.Total;
	}

	// Shadows, among the drawn. A shadow gained in the last half second holds its slot whatever its rank.
	const auto ShadowRank = [&](const FTNWKLightRequest& Request)
	{
		const bool bHeld = Request.bShadowed && Now - Request.ShadowChangedAt < ShadowHoldSeconds;
		return Rank(Request, Request.bShadowed) + (bHeld ? 1.0e7 : 0.0);
	};
	Order.Sort([&](int32 A, int32 B)
	{
		const double RankA = ShadowRank(*Requests[A]);
		const double RankB = ShadowRank(*Requests[B]);
		return RankA != RankB ? RankA > RankB : A < B;
	});
	int32 Given = 0;
	for (const int32 Index : Order)
	{
		FTNWKLightRequest& Request = *Requests[Index];
		bool bShadow = Request.bDrawn && Request.bWantsShadow && Given < Limits.Shadowed;
		if (bShadow && !Request.bShadowed && Now - Request.ShadowChangedAt < ShadowHoldSeconds)
		{
			bShadow = false; // It lost its shadow a moment ago.
		}
		if (bShadow != Request.bShadowed)
		{
			Request.bShadowed = bShadow;
			Request.ShadowChangedAt = Now;
		}
		Given += bShadow ? 1 : 0;
	}
}
