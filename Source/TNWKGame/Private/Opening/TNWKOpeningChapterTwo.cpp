// Chapter Two: C2_01 to C2_05, one function per mission. How to write one: docs/MISSION_SCRIPTING.md. Lines come from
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

#define LOCTEXT_NAMESPACE "TNWKOpeningC2"

using TNWKGreybox::EShape;

void ATNWKOpeningDirector::ChapterTwoMissions(TArray<FStoryMission>& Out)
{
    FStoryMission& MC2_01 = Out.AddDefaulted_GetRef();
    MC2_01.Id = TEXT("C2_01");
    MC2_01.Build = &ATNWKOpeningDirector::BuildC2_01;
    MC2_01.Title = LOCTEXT("C2_01Title", "Names in the Margin");
    MC2_01.When = LOCTEXT("C2_01When", "Former workers' homes");
    MC2_01.Giver = TEXT("nell");
    MC2_01.Ready = LOCTEXT("C2_01Ready", "I'm ready.");
    MC2_01.DayLine = LOCTEXT("C2_01Day", "Names in the Margin");

    FStoryMission& MC2_02 = Out.AddDefaulted_GetRef();
    MC2_02.Id = TEXT("C2_02");
    MC2_02.Build = &ATNWKOpeningDirector::BuildC2_02;
    MC2_02.Title = LOCTEXT("C2_02Title", "Paid in Full");
    MC2_02.When = LOCTEXT("C2_02When", "The Lindqvist claim");
    MC2_02.Giver = TEXT("tom");
    MC2_02.Ready = LOCTEXT("C2_02Ready", "I'm ready.");
    MC2_02.DayLine = LOCTEXT("C2_02Day", "Paid in Full");

    FStoryMission& MC2_03 = Out.AddDefaulted_GetRef();
    MC2_03.Id = TEXT("C2_03");
    MC2_03.Build = &ATNWKOpeningDirector::BuildC2_03;
    MC2_03.Title = LOCTEXT("C2_03Title", "A Borrowed Sunday");
    MC2_03.When = LOCTEXT("C2_03When", "The creek, the yard and the table");
    MC2_03.Giver = TEXT("nell");
    MC2_03.Ready = LOCTEXT("C2_03Ready", "I'm ready.");
    MC2_03.DayLine = LOCTEXT("C2_03Day", "A Borrowed Sunday");

    FStoryMission& MC2_04 = Out.AddDefaulted_GetRef();
    MC2_04.Id = TEXT("C2_04");
    MC2_04.Build = &ATNWKOpeningDirector::BuildC2_04;
    MC2_04.Title = LOCTEXT("C2_04Title", "The Clerk's Copy");
    MC2_04.When = LOCTEXT("C2_04When", "The clerk's rooms, or the records wagon road");
    MC2_04.Giver = TEXT("nell");
    MC2_04.Ready = LOCTEXT("C2_04Ready", "I'm ready.");
    MC2_04.DayLine = LOCTEXT("C2_04Day", "The Clerk's Copy");

    FStoryMission& MC2_05 = Out.AddDefaulted_GetRef();
    MC2_05.Id = TEXT("C2_05");
    MC2_05.Build = &ATNWKOpeningDirector::BuildC2_05;
    MC2_05.Title = LOCTEXT("C2_05Title", "The Name He Signed");
    MC2_05.When = LOCTEXT("C2_05When", "The repaired table");
    MC2_05.Giver = TEXT("nell");
    MC2_05.Ready = LOCTEXT("C2_05Ready", "I'm ready.");
    MC2_05.DayLine = LOCTEXT("C2_05Day", "The Name He Signed");
    MC2_05.Choices = { { TEXT("c2_05.manner"), TEXT("after") } };

}

void ATNWKOpeningDirector::BuildSetsC2() {}
void ATNWKOpeningDirector::DressC2() {}

void ATNWKOpeningDirector::BuildC2_01(FName Stage) { BuildUnstaged(TEXT("C2_01"), Stage); }
void ATNWKOpeningDirector::BuildC2_02(FName Stage) { BuildUnstaged(TEXT("C2_02"), Stage); }
void ATNWKOpeningDirector::BuildC2_03(FName Stage) { BuildUnstaged(TEXT("C2_03"), Stage); }
void ATNWKOpeningDirector::BuildC2_04(FName Stage) { BuildUnstaged(TEXT("C2_04"), Stage); }
void ATNWKOpeningDirector::BuildC2_05(FName Stage) { BuildUnstaged(TEXT("C2_05"), Stage); }

#undef LOCTEXT_NAMESPACE
