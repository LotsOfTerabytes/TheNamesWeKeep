// Chapter Four: C4_01 to C4_05, one function per mission. How to write one: docs/MISSION_SCRIPTING.md. Lines come from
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

#define LOCTEXT_NAMESPACE "TNWKOpeningC4"

using TNWKGreybox::EShape;

void ATNWKOpeningDirector::ChapterFourMissions(TArray<FStoryMission>& Out)
{
    FStoryMission& MC4_01 = Out.AddDefaulted_GetRef();
    MC4_01.Id = TEXT("C4_01");
    MC4_01.Build = &ATNWKOpeningDirector::BuildC4_01;
    MC4_01.Title = LOCTEXT("C4_01Title", "Money Already Owed");
    MC4_01.When = LOCTEXT("C4_01When", "The reading room and the shut company store");
    MC4_01.Giver = TEXT("bea");
    MC4_01.Ready = LOCTEXT("C4_01Ready", "I'm ready.");
    MC4_01.DayLine = LOCTEXT("C4_01Day", "Money Already Owed");

    FStoryMission& MC4_02 = Out.AddDefaulted_GetRef();
    MC4_02.Id = TEXT("C4_02");
    MC4_02.Build = &ATNWKOpeningDirector::BuildC4_02;
    MC4_02.Title = LOCTEXT("C4_02Title", "Signals and Switches");
    MC4_02.When = LOCTEXT("C4_02When", "The railway corridor at dawn");
    MC4_02.Giver = TEXT("silas");
    MC4_02.Ready = LOCTEXT("C4_02Ready", "I'm ready.");
    MC4_02.DayLine = LOCTEXT("C4_02Day", "Signals and Switches");

    FStoryMission& MC4_03 = Out.AddDefaulted_GetRef();
    MC4_03.Id = TEXT("C4_03");
    MC4_03.Build = &ATNWKOpeningDirector::BuildC4_03;
    MC4_03.Title = LOCTEXT("C4_03Title", "The Last Payroll");
    MC4_03.When = LOCTEXT("C4_03When", "The payroll train");
    MC4_03.Giver = TEXT("bea");
    MC4_03.Ready = LOCTEXT("C4_03Ready", "I'm ready.");
    MC4_03.DayLine = LOCTEXT("C4_03Day", "The Last Payroll");

    FStoryMission& MC4_04 = Out.AddDefaulted_GetRef();
    MC4_04.Id = TEXT("C4_04");
    MC4_04.Build = &ATNWKOpeningDirector::BuildC4_04;
    MC4_04.Title = LOCTEXT("C4_04Title", "What Came Back");
    MC4_04.When = LOCTEXT("C4_04When", "The yard, the trough and the reading room");
    MC4_04.DayLine = LOCTEXT("C4_04Day", "What Came Back");

    FStoryMission& MC4_05 = Out.AddDefaulted_GetRef();
    MC4_05.Id = TEXT("C4_05");
    MC4_05.Build = &ATNWKOpeningDirector::BuildC4_05;
    MC4_05.Title = LOCTEXT("C4_05Title", "One Copy Goes East");
    MC4_05.When = LOCTEXT("C4_05When", "The press room and the courier road");
    MC4_05.Giver = TEXT("nell");
    MC4_05.Ready = LOCTEXT("C4_05Ready", "I'm ready.");
    MC4_05.DayLine = LOCTEXT("C4_05Day", "One Copy Goes East");
    MC4_05.Choices = { { TEXT("c4_05.protect"), TEXT("protect") } };

}

void ATNWKOpeningDirector::BuildSetsC4() {}
void ATNWKOpeningDirector::DressC4() {}

void ATNWKOpeningDirector::BuildC4_01(FName Stage) { BuildUnstaged(TEXT("C4_01"), Stage); }
void ATNWKOpeningDirector::BuildC4_02(FName Stage) { BuildUnstaged(TEXT("C4_02"), Stage); }
void ATNWKOpeningDirector::BuildC4_03(FName Stage) { BuildUnstaged(TEXT("C4_03"), Stage); }
void ATNWKOpeningDirector::BuildC4_04(FName Stage) { BuildUnstaged(TEXT("C4_04"), Stage); }
void ATNWKOpeningDirector::BuildC4_05(FName Stage) { BuildUnstaged(TEXT("C4_05"), Stage); }

#undef LOCTEXT_NAMESPACE
