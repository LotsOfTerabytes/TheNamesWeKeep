// Chapter Five: C5_01 to C5_05, one function per mission. How to write one: docs/MISSION_SCRIPTING.md. Lines come from
// docs/DIALOGUE_DRAFT.md by ID; stages, choices and dates come from the records (world-state/data). TEMP staging; captions,
// objectives and answers written here are new text for the writers.

#include "Opening/TNWKOpeningDirector.h"

#include "Atmosphere/TNWKAtmosphereTypes.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "Opening/TNWKArt.h"
#include "Opening/TNWKGreybox.h"
#include "Opening/TNWKOpeningBlaze.h"
#include "Opening/TNWKOpeningFight.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Opening/TNWKOpeningSound.h"
#include "Opening/TNWKOpeningValley.h"
#include "Opening/TNWKSolid.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Script/TNWKMissionDirector.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

#define LOCTEXT_NAMESPACE "TNWKOpeningC5"

using TNWKGreybox::EShape;

void ATNWKOpeningDirector::ChapterFiveMissions(TArray<FStoryMission>& Out)
{
    FStoryMission& MC5_01 = Out.AddDefaulted_GetRef();
    MC5_01.Id = TEXT("C5_01");
    MC5_01.Build = &ATNWKOpeningDirector::BuildC5_01;
    MC5_01.Title = LOCTEXT("C5_01Title", "The Road Rosa Kept");
    MC5_01.When = LOCTEXT("C5_01When", "Rosa's escape route");
    MC5_01.Giver = TEXT("rosa");
    MC5_01.Ready = LOCTEXT("C5_01Ready", "I'm ready.");
    MC5_01.DayLine = LOCTEXT("C5_01Day", "The Road Rosa Kept");
    MC5_01.Choices = { { TEXT("c5_01.told_rosa"), TEXT("return") } };

    FStoryMission& MC5_02 = Out.AddDefaulted_GetRef();
    MC5_02.Id = TEXT("C5_02");
    MC5_02.Build = &ATNWKOpeningDirector::BuildC5_02;
    MC5_02.Title = LOCTEXT("C5_02Title", "People Before Furniture");
    MC5_02.When = LOCTEXT("C5_02When", "Mercy to Lark Siding, first snow");
    MC5_02.Giver = TEXT("rosa");
    MC5_02.Ready = LOCTEXT("C5_02Ready", "I'm ready.");
    MC5_02.DayLine = LOCTEXT("C5_02Day", "People Before Furniture");
    MC5_02.Choices = { { TEXT("c5_02.cargo"), TEXT("convoy") } };

    FStoryMission& MC5_03 = Out.AddDefaulted_GetRef();
    MC5_03.Id = TEXT("C5_03");
    MC5_03.Build = &ATNWKOpeningDirector::BuildC5_03;
    MC5_03.Title = LOCTEXT("C5_03Title", "In Someone Else's Custody");
    MC5_03.When = LOCTEXT("C5_03When", "Riggs Station freight shed");
    MC5_03.Giver = TEXT("nell");
    MC5_03.Ready = LOCTEXT("C5_03Ready", "I'm ready.");
    MC5_03.DayLine = LOCTEXT("C5_03Day", "In Someone Else's Custody");

    FStoryMission& MC5_04 = Out.AddDefaulted_GetRef();
    MC5_04.Id = TEXT("C5_04");
    MC5_04.Build = &ATNWKOpeningDirector::BuildC5_04;
    MC5_04.Title = LOCTEXT("C5_04Title", "The Doors at Black Creek");
    MC5_04.When = LOCTEXT("C5_04When", "The records archive near the old site");
    MC5_04.Giver = TEXT("rosa");
    MC5_04.Ready = LOCTEXT("C5_04Ready", "I'm ready.");
    MC5_04.DayLine = LOCTEXT("C5_04Day", "The Doors at Black Creek");

    FStoryMission& MC5_05 = Out.AddDefaulted_GetRef();
    MC5_05.Id = TEXT("C5_05");
    MC5_05.Build = &ATNWKOpeningDirector::BuildC5_05;
    MC5_05.Title = LOCTEXT("C5_05Title", "A Horse That Is Ready");
    MC5_05.When = LOCTEXT("C5_05When", "Outside the archive at dawn");
    MC5_05.DayLine = LOCTEXT("C5_05Day", "A Horse That Is Ready");

}

void ATNWKOpeningDirector::BuildSetsC5() {}
void ATNWKOpeningDirector::DressC5() {}

void ATNWKOpeningDirector::BuildC5_01(FName Stage) { BuildUnstaged(TEXT("C5_01"), Stage); }
void ATNWKOpeningDirector::BuildC5_02(FName Stage) { BuildUnstaged(TEXT("C5_02"), Stage); }
void ATNWKOpeningDirector::BuildC5_03(FName Stage) { BuildUnstaged(TEXT("C5_03"), Stage); }
void ATNWKOpeningDirector::BuildC5_04(FName Stage) { BuildUnstaged(TEXT("C5_04"), Stage); }
void ATNWKOpeningDirector::BuildC5_05(FName Stage) { BuildUnstaged(TEXT("C5_05"), Stage); }

#undef LOCTEXT_NAMESPACE
