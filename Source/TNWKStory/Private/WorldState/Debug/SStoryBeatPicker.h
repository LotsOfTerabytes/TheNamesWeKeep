// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-01 debug beat picker).
// Development and Test only: lists every beat in bible order and replays the chosen profile to it.

#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Input/Reply.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"
#include "WorldState/StoryState.h"

class UTNWKStorySubsystem;

class SStoryBeatPicker : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SStoryBeatPicker) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UTNWKStorySubsystem>, Subsystem)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FReply OnBeatClicked(FStoryBeat Beat);
	FReply OnProfileClicked(FString Profile);
	FText GetStatusText() const;

	TWeakObjectPtr<UTNWKStorySubsystem> Subsystem;
	FString LastMessage;
};

#endif // !UE_BUILD_SHIPPING
