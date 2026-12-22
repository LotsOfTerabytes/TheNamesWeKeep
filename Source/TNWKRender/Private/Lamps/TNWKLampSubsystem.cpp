#include "Lamps/TNWKLampSubsystem.h"

#include "Atmosphere/TNWKAtmosphereDirector.h"
#include "Atmosphere/TNWKAtmosphereLog.h"
#include "Components/MeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Lamps/TNWKLampComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TNWKPresetSubsystem.h"

namespace TNWKLampTuning
{
	/** A wick catches and dies in about a second. */
	constexpr float FadeSeconds = 1.2f;
	/** Past this a flame's waver cannot be seen, so its light is left alone. */
	constexpr float WaverDistance = 1800.f;
	constexpr double DecisionSeconds = 0.1;
}

UTNWKLampComponent* UTNWKLampSubsystem::AddLamp(AActor* Owner, ETNWKLampKind Kind, const FVector& RelativeLocation, const FTNWKLampOptions& Options)
{
	if (!Owner || !Owner->GetRootComponent())
	{
		return nullptr;
	}
	if (TNWKLamps::IsFire(Kind))
	{
		UE_LOG(LogTNWKAtmosphere, Warning, TEXT("[REN.EmberRange] Refused a fire light on %s: only the Fire System makes those."), *Owner->GetPathName());
		return nullptr;
	}
	UTNWKLampComponent* Lamp = NewObject<UTNWKLampComponent>(Owner);
	Lamp->Kind = Kind;
	Lamp->bIndoors = Options.bIndoors;
	Lamp->bHero = Options.bHero;
	Lamp->bWantsShadow = Options.bWantsShadow;
	Lamp->SetupAttachment(Owner->GetRootComponent());
	Lamp->SetRelativeLocation(RelativeLocation);
	Lamp->SetGlass(Options.Glass);
	Lamp->RegisterComponent();
	Register(Lamp); // BeginPlay does this too, but only once the owner has begun play.
	return Lamp;
}

void UTNWKLampSubsystem::Register(UTNWKLampComponent* Lamp)
{
	if (!Lamp || Lamps.Contains(Lamp))
	{
		return;
	}
	if (TNWKLamps::IsFire(Lamp->Kind) || TNWKLamps::IsEmber(Lamp->GetValues().Colour))
	{
		UE_LOG(LogTNWKAtmosphere, Error, TEXT("[REN.EmberRange] %s is a lamp in the fire's colours; it stays dark."), *Lamp->GetPathName());
		Lamp->SetVisibility(false);
		return;
	}
	Lamp->ApplyPreset();
	// The same lamp keeps the same habits in every session.
	const FVector At = Lamp->GetComponentLocation();
	Lamp->Seed = FMath::Frac(FMath::Abs(static_cast<float>(FMath::Sin(At.X * 0.0129 + At.Y * 0.0782 + At.Z * 0.0377) * 437.58)));
	Lamp->Level = -1.f; // A lamp that has just appeared is already burning, or already out.
	Lamps.Add(Lamp);
	NextDecision = 0.0;
}

void UTNWKLampSubsystem::Unregister(UTNWKLampComponent* Lamp)
{
	Lamps.RemoveSwap(Lamp);
}

void UTNWKLampSubsystem::AddFireLight(UPointLightComponent* Light, bool bWantsShadow)
{
	if (!Light)
	{
		return;
	}
	FTNWKFireLight& Fire = Fires.AddDefaulted_GetRef();
	Fire.Light = Light;
	Fire.Request.bFire = true;
	Fire.Request.bWantsShadow = bWantsShadow;
	Fire.Request.bShadowed = Light->CastShadows != 0;
	NextDecision = 0.0;
}

void UTNWKLampSubsystem::CountLights(int32& OutDrawn, int32& OutShadowed) const
{
	OutDrawn = OutShadowed = 0;
	const auto Count = [&](const FTNWKLightRequest& Request, const UPointLightComponent& Light)
	{
		if (Request.bDrawn && Light.IsVisible() && Light.Intensity > 0.f)
		{
			++OutDrawn;
			OutShadowed += Request.bShadowed ? 1 : 0;
		}
	};
	for (const UTNWKLampComponent* Lamp : Lamps)
	{
		if (Lamp)
		{
			Count(Lamp->Request, *Lamp);
		}
	}
	for (const FTNWKFireLight& Fire : Fires)
	{
		if (const UPointLightComponent* Light = Fire.Light.Get())
		{
			Count(Fire.Request, *Light);
		}
	}
}

void UTNWKLampSubsystem::Decide(const UTNWKAtmosphereDirector& Sky, const FVector& Eye)
{
	const FTNWKAtmosphereState& State = Sky.GetState();
	Requests.Reset();
	const auto Ask = [&](FTNWKLightRequest& Request, const UPointLightComponent& Light)
	{
		const float Distance = static_cast<float>(FVector::Dist(Eye, Light.GetComponentLocation()));
		Request.ScreenSize = Light.AttenuationRadius / FMath::Max(Distance, 50.f);
		Requests.Add(&Request);
	};
	const auto Drop = [](FTNWKLightRequest& Request)
	{
		Request.bDrawn = false;
		Request.bShadowed = false;
	};

	for (UTNWKLampComponent* Lamp : Lamps)
	{
		if (!Lamp)
		{
			continue;
		}
		const FTNWKLampValues& Values = Lamp->GetValues();
		Lamp->bBurning = Lamp->Switch == ETNWKLampSwitch::Auto
			? TNWKLamps::IsBurning(Values.Hours, State.ClockMinutes, State.SunElevationDeg, State.CloudCover, Lamp->Seed)
			: Lamp->Switch == ETNWKLampSwitch::On;
		const AActor* Owner = Lamp->GetOwner();
		if (Values.Candela > 0.f && (Lamp->bBurning || Lamp->Level > 0.f) && !(Owner && Owner->IsHidden()))
		{
			Ask(Lamp->Request, *Lamp);
		}
		else
		{
			Drop(Lamp->Request);
		}
	}
	for (int32 Index = Fires.Num() - 1; Index >= 0; --Index)
	{
		if (!Fires[Index].Light.IsValid())
		{
			// The pointers already gathered are to lamps, which do not move.
			Fires.RemoveAtSwap(Index, EAllowShrinking::No);
		}
	}
	for (FTNWKFireLight& Fire : Fires)
	{
		const UPointLightComponent* Light = Fire.Light.Get();
		const AActor* Owner = Light->GetOwner();
		if (Light->IsVisible() && Light->Intensity > 0.f && !(Owner && Owner->IsHidden()))
		{
			Ask(Fire.Request, *Light);
		}
		else
		{
			Drop(Fire.Request);
		}
	}

	ETNWKPreset Preset = ETNWKPreset::Laptop;
	const UGameInstance* Game = GetWorld()->GetGameInstance();
	if (const UTNWKPresetSubsystem* Presets = Game ? Game->GetSubsystem<UTNWKPresetSubsystem>() : nullptr)
	{
		Preset = Presets->GetCurrentPreset();
	}
	Budget.Share(Requests, FTNWKLightLimits::For(Preset), Seconds);

	for (FTNWKFireLight& Fire : Fires)
	{
		Fire.Light->SetCastShadows(Fire.Request.bShadowed);
	}
}

void UTNWKLampSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Seconds += DeltaTime;
	const UTNWKAtmosphereDirector* Sky = Lamps.Num() + Fires.Num() > 0 ? GetWorld()->GetSubsystem<UTNWKAtmosphereDirector>() : nullptr;
	if (!Sky)
	{
		return;
	}

	FVector Eye = FVector::ZeroVector;
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		FRotator Facing;
		Player->GetPlayerViewPoint(Eye, Facing);
	}
	const bool bCut = SeenCut != Sky->GetCutCount();
	SeenCut = Sky->GetCutCount();
	if (bCut || Seconds >= NextDecision)
	{
		Decide(*Sky, Eye);
		NextDecision = Seconds + TNWKLampTuning::DecisionSeconds;
	}

	const float SunElevation = Sky->GetState().SunElevationDeg;
	for (UTNWKLampComponent* Lamp : Lamps)
	{
		if (!Lamp)
		{
			continue;
		}
		const float Target = Lamp->bBurning ? 1.f : 0.f;
		Lamp->Level = bCut || Lamp->Level < 0.f ? Target : FMath::FInterpConstantTo(Lamp->Level, Target, DeltaTime, 1.f / TNWKLampTuning::FadeSeconds);

		const FTNWKLampValues& Values = Lamp->GetValues();
		const float Glow = Values.GlassGlow * Lamp->Level;
		if (Lamp->GlassMaterial && Glow != Lamp->ShownGlow)
		{
			Lamp->GlassMaterial->SetScalarParameterValue(TEXT("Glow"), Glow);
			Lamp->ShownGlow = Glow;
		}

		if (Lamp->IsVisible() != Lamp->Request.bDrawn)
		{
			Lamp->SetVisibility(Lamp->Request.bDrawn);
		}
		if (!Lamp->Request.bDrawn)
		{
			continue;
		}
		Lamp->SetCastShadows(Lamp->Request.bShadowed);
		float Candela = Values.Candela * Lamp->Level * TNWKLamps::GetEyeMatch(Lamp->bIndoors, SunElevation);
		if (Values.Waver > 0.f && FVector::DistSquared(Eye, Lamp->GetComponentLocation()) < FMath::Square(TNWKLampTuning::WaverDistance))
		{
			Candela *= TNWKLamps::GetFlame(Values.Waver, Seconds, Lamp->Seed);
		}
		Lamp->SetIntensity(Candela);
	}
}

TStatId UTNWKLampSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTNWKLampSubsystem, STATGROUP_Tickables);
}

bool UTNWKLampSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorld GTNWKLampCount(TEXT("tnwk.lamps"), TEXT("Counts the lamps and fires being drawn and their shadows."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		if (const UTNWKLampSubsystem* Lamps = World ? World->GetSubsystem<UTNWKLampSubsystem>() : nullptr)
		{
			int32 Drawn = 0;
			int32 Shadowed = 0;
			Lamps->CountLights(Drawn, Shadowed);
			UE_LOG(LogTNWKAtmosphere, Display, TEXT("Local lights: %d drawn, %d with shadows."), Drawn, Shadowed);
		}
	}));
#endif
