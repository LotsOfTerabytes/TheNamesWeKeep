#pragma once

#include "Commandlets/Commandlet.h"
#include "TNWKLookCamCommandlet.generated.h"

/**
 * Compares look-cam captures with the colour script and writes the report (US-REN-05).
 *
 *     -run=TNWKLookCam [-Dir=Saved/LookCam] [-Page=docs/VISUAL_REQUIREMENTS.html] [-Built=P01,C4_04] [-Date=2026-12-21]
 *
 * Reads <Dir>/Laptop/<Mission>.png and <Dir>/High/<Mission>.png, writes <Dir>/report.html and adds the night to
 * <Dir>/history.csv. Returns 1 if a capture is black or unreadable, if one named in -Built is missing, or if the
 * page's colours have changed; a colour that misses its target is for art review and returns 0.
 */
UCLASS()
class UTNWKLookCamCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UTNWKLookCamCommandlet();
	virtual int32 Main(const FString& Params) override;
};
