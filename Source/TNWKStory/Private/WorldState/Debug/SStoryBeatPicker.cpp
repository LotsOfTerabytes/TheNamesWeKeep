// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-01 debug beat picker).

#include "WorldState/Debug/SStoryBeatPicker.h"

#if !UE_BUILD_SHIPPING

#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

void SStoryBeatPicker::Construct(const FArguments& InArgs)
{
	Subsystem = InArgs._Subsystem;
	const UTNWKStorySubsystem* Story = Subsystem.Get();
	const FStoryJournalState* State = Story ? Story->GetJournalState() : nullptr;

	const TSharedRef<SHorizontalBox> Profiles = SNew(SHorizontalBox);
	for (const TCHAR* Name : { TEXT("generous"), TEXT("middling"), TEXT("careless") })
	{
		Profiles->AddSlot().AutoWidth().Padding(2.0f)
		[
			SNew(SButton)
			.Text(FText::FromString(Name))
			.OnClicked(this, &SStoryBeatPicker::OnProfileClicked, FString(Name))
		];
	}

	const TSharedRef<SVerticalBox> Beats = SNew(SVerticalBox);
	if (State)
	{
		const FStoryContent& Content = State->World().Content();
		for (const FStoryBeat& Beat : FStoryJournalState::AllBeats(Content))
		{
			FString Label = Beat.ToString();
			if (const FStoryMissionDef* M = Content.FindMission(Beat.Mission))
			{
				Label += FString::Printf(TEXT("  %s"), *M->Title);
			}
			Beats->AddSlot().AutoHeight().Padding(1.0f)
			[
				SNew(SButton)
				.Text(FText::FromString(Label))
				.OnClicked(this, &SStoryBeatPicker::OnBeatClicked, Beat)
			];
		}
	}

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(4.0f)
		[
			Profiles
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4.0f)
		[
			SNew(STextBlock)
			.AutoWrapText(true)
			.Text(this, &SStoryBeatPicker::GetStatusText)
		]
		+ SVerticalBox::Slot().FillHeight(1.0f).Padding(4.0f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				Beats
			]
		]
	];
}

FReply SStoryBeatPicker::OnBeatClicked(FStoryBeat Beat)
{
	UTNWKStorySubsystem* Story = Subsystem.Get();
	if (!Story)
	{
		LastMessage = TEXT("The game instance has gone.");
		return FReply::Handled();
	}
	FString Error;
	LastMessage = Story->DebugSetBeat(Beat.Mission, Beat.Phase, Error)
		? FString::Printf(TEXT("Set %s with the %s profile."), *Beat.ToString(), *Story->DebugProfile)
		: FString::Printf(TEXT("Refused: %s"), *Error);
	return FReply::Handled();
}

FReply SStoryBeatPicker::OnProfileClicked(FString Profile)
{
	if (UTNWKStorySubsystem* Story = Subsystem.Get())
	{
		Story->DebugProfile = Profile;
		LastMessage = FString::Printf(TEXT("Profile %s; pick a beat to replay it."), *Profile);
	}
	return FReply::Handled();
}

FText SStoryBeatPicker::GetStatusText() const
{
	const UTNWKStorySubsystem* Story = Subsystem.Get();
	const IStoryState* State = Story ? Story->GetStoryState() : nullptr;
	if (!State)
	{
		return FText::FromString(TEXT("Story state unavailable."));
	}
	return FText::FromString(FString::Printf(TEXT("Now: %s, %s, chapter %s. Profile: %s.\n%s"),
		*State->CurrentBeat().ToString(), *FStoryDay::Format(State->StoryDate()), *State->Chapter().ToString(),
		*Story->DebugProfile, *LastMessage));
}

#endif // !UE_BUILD_SHIPPING
