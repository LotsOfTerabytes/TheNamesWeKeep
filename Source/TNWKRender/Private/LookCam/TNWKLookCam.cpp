#include "LookCam/TNWKLookCam.h"

#include "Atmosphere/TNWKAtmosphereState.h"

namespace TNWKLookCamReport
{
	const TCHAR* StateName(ETNWKLookState State)
	{
		switch (State)
		{
		case ETNWKLookState::Pass: return TEXT("Pass");
		case ETNWKLookState::Miss: return TEXT("Art review");
		case ETNWKLookState::Failed: return TEXT("Capture failed");
		default: return TEXT("No content yet");
		}
	}

	FString Hex(const FVector3f& Lab)
	{
		const FColor Colour = TNWKOKLab::ToLinear(Lab).GetClamped().ToFColorSRGB();
		return FString::Printf(TEXT("#%02x%02x%02x"), static_cast<uint32>(Colour.R), static_cast<uint32>(Colour.G), static_cast<uint32>(Colour.B));
	}

	/** Thirty nights as a line; the dashed line is the tolerance. */
	FString TrendLine(const TArray<float>& Trend)
	{
		if (Trend.Num() < 2)
		{
			return FString();
		}
		FString Points;
		for (int32 Index = 0; Index < Trend.Num(); ++Index)
		{
			Points += FString::Printf(TEXT("%.1f,%.1f "), 150.f * Index / (Trend.Num() - 1), 40.f - 200.f * FMath::Clamp(Trend[Index], 0.f, 0.2f));
		}
		return FString::Printf(TEXT("<svg viewBox=\"0 0 150 40\" role=\"img\" aria-label=\"Worst band over the last nights\">")
			TEXT("<path d=\"M0 20H150\" stroke-dasharray=\"3\"/><polyline points=\"%s\"/></svg>"), *Points);
	}
}

const TCHAR* TNWKLookCam::GetBandName(ETNWKLookBand Band)
{
	switch (Band)
	{
	case ETNWKLookBand::Sky: return TEXT("sky");
	case ETNWKLookBand::Key: return TEXT("key");
	default: return TEXT("ground");
	}
}

void TNWKLookCam::GetRows(ETNWKLookBand Band, int32 Height, int32& OutFirst, int32& OutLast)
{
	switch (Band)
	{
	case ETNWKLookBand::Sky:
		OutFirst = 0;
		OutLast = Height * 20 / 100;
		break;
	case ETNWKLookBand::Key:
		OutFirst = Height * 53 / 100;
		OutLast = Height * 63 / 100;
		break;
	default:
		OutFirst = Height * 60 / 100;
		OutLast = Height;
		break;
	}
}

bool TNWKLookCam::Measure(TConstArrayView64<FColor> Pixels, int32 Width, int32 Height, FTNWKLookMeasure& Out)
{
	Out = FTNWKLookMeasure();
	if (Width <= 0 || Height < 10 || Pixels.Num() != static_cast<int64>(Width) * Height)
	{
		return false;
	}
	for (int32 Band = 0; Band < TNWKLookBandCount; ++Band)
	{
		int32 First = 0;
		int32 Last = 0;
		GetRows(static_cast<ETNWKLookBand>(Band), Height, First, Last);
		FVector3d Sum = FVector3d::ZeroVector;
		for (int64 Index = static_cast<int64>(First) * Width; Index < static_cast<int64>(Last) * Width; ++Index)
		{
			const FLinearColor Linear = FLinearColor::FromSRGBColor(Pixels[Index]);
			Sum += FVector3d(TNWKOKLab::FromLinear(Linear));
			Out.Brightest = FMath::Max(Out.Brightest, Linear.GetLuminance());
		}
		Out.Lab[Band] = FVector3f(Sum / (static_cast<double>(Last - First) * Width));
	}
	return true;
}

void TNWKLookCam::Compare(const FTNWKLookMeasure& Laptop, const FTNWKLookMeasure* High, FTNWKLookResult& InOut)
{
	InOut.Laptop = Laptop;
	InOut.bHasHigh = High != nullptr;
	InOut.State = Laptop.IsBlack() || (High && High->IsBlack()) ? ETNWKLookState::Failed : ETNWKLookState::Pass;
	for (int32 Band = 0; Band < TNWKLookBandCount; ++Band)
	{
		InOut.ToTarget[Band] = InOut.Tile ? FVector3f::Dist(Laptop.Lab[Band], InOut.Tile->GetLab(static_cast<ETNWKLookBand>(Band))) : 0.f;
		InOut.HighToLaptop[Band] = High ? FVector3f::Dist(High->Lab[Band], Laptop.Lab[Band]) : 0.f;
		if (InOut.State == ETNWKLookState::Pass && (InOut.ToTarget[Band] > TargetTolerance || InOut.HighToLaptop[Band] > PresetTolerance))
		{
			InOut.State = ETNWKLookState::Miss;
		}
	}
}

float TNWKLookCam::MeasureContrast(TConstArrayView64<FColor> Pixels, int32 Width, int32 Height, const FIntRect& A, const FIntRect& B)
{
	if (Width <= 0 || Height <= 0 || Pixels.Num() != static_cast<int64>(Width) * Height)
	{
		return 0.f;
	}
	const auto Average = [&](const FIntRect& Rect)
	{
		if (Rect.Min.X < 0 || Rect.Min.Y < 0 || Rect.Max.X > Width || Rect.Max.Y > Height || Rect.Width() <= 0 || Rect.Height() <= 0)
		{
			return -1.0;
		}
		double Sum = 0.0;
		for (int32 Y = Rect.Min.Y; Y < Rect.Max.Y; ++Y)
		{
			for (int32 X = Rect.Min.X; X < Rect.Max.X; ++X)
			{
				const FLinearColor Linear = FLinearColor::FromSRGBColor(Pixels[static_cast<int64>(Y) * Width + X]);
				Sum += 0.2126 * Linear.R + 0.7152 * Linear.G + 0.0722 * Linear.B;
			}
		}
		return Sum / (static_cast<double>(Rect.Width()) * Rect.Height());
	};
	const double First = Average(A);
	const double Second = Average(B);
	return First < 0.0 || Second < 0.0 ? 0.f
		: static_cast<float>((FMath::Max(First, Second) + 0.05) / (FMath::Min(First, Second) + 0.05));
}

FString TNWKLookCam::BuildReport(TConstArrayView<FTNWKLookResult> Results, const FString& Date, TConstArrayView<FString> PageDifferences)
{
	int32 Counts[4] = {};
	for (const FTNWKLookResult& Result : Results)
	{
		++Counts[static_cast<int32>(Result.State)];
	}

	FString Html;
	Html.Reserve(64 * 1024);
	Html += TEXT("<!doctype html><html lang=\"en\"><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width\"><title>Look cams</title><style>")
		TEXT("body{font:16px/1.5 system-ui;margin:2rem auto;max-width:75rem;padding:0 1rem;color:#222;background:#faf9f6}h1{font-size:1.6rem}h2{font-size:1rem;margin:0}")
		TEXT("article{display:grid;grid-template-columns:5rem 9rem 1fr 1fr 14rem;gap:1rem;align-items:start;border-top:1px solid #ccc;padding:1rem 0}")
		TEXT(".tile{height:9rem;display:grid;grid-template-rows:2fr 4fr 4fr}img{width:100%;height:auto}table{border-collapse:collapse}td,th{text-align:left;padding:0 .6rem 0 0;font-weight:400}")
		TEXT(".over{font-weight:700}svg{width:150px;fill:none;stroke:#222}@media(max-width:60rem){article{grid-template-columns:1fr 1fr}}</style>");
	Html += FString::Printf(TEXT("<h1>Look cams, %s</h1><p>%d pass, %d for art review, %d failed, %d with no content yet. Distances are in OKLab: up to %.2f from the target, up to %.2f between High and Laptop.</p>"),
		*Date.Replace(TEXT("<"), TEXT("&lt;")), Counts[static_cast<int32>(ETNWKLookState::Pass)], Counts[static_cast<int32>(ETNWKLookState::Miss)],
		Counts[static_cast<int32>(ETNWKLookState::Failed)], Counts[static_cast<int32>(ETNWKLookState::NoContentYet)], TargetTolerance, PresetTolerance);
	if (!PageDifferences.IsEmpty())
	{
		Html += TEXT("<p class=\"over\">The colour script page and the table in TNWKColourScript.cpp differ:</p><ul>");
		for (const FString& Difference : PageDifferences)
		{
			Html += TEXT("<li>") + Difference.Replace(TEXT("<"), TEXT("&lt;")) + TEXT("</li>");
		}
		Html += TEXT("</ul>");
	}

	for (const FTNWKLookResult& Result : Results)
	{
		if (!Result.Tile)
		{
			continue;
		}
		const FTNWKColourScriptTile& Tile = *Result.Tile;
		Html += FString::Printf(TEXT("<article><div><h2>%s</h2>%s</div><div class=\"tile\" role=\"img\" aria-label=\"Colour script tile\">")
			TEXT("<i style=\"background:#%06x\"></i><i style=\"background:#%06x\"></i><i style=\"background:#%06x\"></i></div>"),
			Tile.MissionId, TNWKLookCamReport::StateName(Result.State), Tile.Hex[0], Tile.Hex[1], Tile.Hex[2]);
		const auto Image = [&Html, &Tile](const FString& Path, const TCHAR* Preset)
		{
			Html += Path.IsEmpty() ? FString(TEXT("<div></div>"))
				: FString::Printf(TEXT("<div><img loading=\"lazy\" src=\"%s\" alt=\"%s on %s\">%s</div>"), *Path, Tile.MissionId, Preset, Preset);
		};
		Image(Result.LaptopImage, TEXT("Laptop"));
		Image(Result.HighImage, TEXT("High"));
		Html += TEXT("<div>");
		if (Result.State == ETNWKLookState::Pass || Result.State == ETNWKLookState::Miss)
		{
			Html += TEXT("<table><tr><th>Band</th><th>Shot</th><th>Target</th><th>High</th></tr>");
			for (int32 Band = 0; Band < TNWKLookBandCount; ++Band)
			{
				Html += FString::Printf(TEXT("<tr><td>%s</td><td style=\"background:%s\">&nbsp;</td><td%s>%.3f</td>"),
					GetBandName(static_cast<ETNWKLookBand>(Band)), *TNWKLookCamReport::Hex(Result.Laptop.Lab[Band]),
					Result.ToTarget[Band] > TargetTolerance ? TEXT(" class=\"over\"") : TEXT(""), Result.ToTarget[Band]);
				Html += Result.bHasHigh ? FString::Printf(TEXT("<td%s>%.3f</td></tr>"),
					Result.HighToLaptop[Band] > PresetTolerance ? TEXT(" class=\"over\"") : TEXT(""), Result.HighToLaptop[Band]) : FString(TEXT("<td></td></tr>"));
			}
			Html += TEXT("</table>");
		}
		Html += TNWKLookCamReport::TrendLine(Result.Trend) + TEXT("</div></article>");
	}
	Html += TEXT("<p>The Names We Keep is an unofficial fan concept.</p></html>\n");
	return Html;
}
