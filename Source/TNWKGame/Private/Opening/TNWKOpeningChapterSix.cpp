// Chapter Six: C6_01 to C6_05, one function per mission. How to write one: docs/MISSION_SCRIPTING.md. Lines come from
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

#define LOCTEXT_NAMESPACE "TNWKOpeningC6"

using TNWKGreybox::EShape;

void ATNWKOpeningDirector::ChapterSixMissions(TArray<FStoryMission>& Out)
{
    FStoryMission& MC6_01 = Out.AddDefaulted_GetRef();
    MC6_01.Id = TEXT("C6_01");
    MC6_01.Build = &ATNWKOpeningDirector::BuildC6_01;
    MC6_01.Title = LOCTEXT("C6_01Title", "Put My Name There");
    MC6_01.When = LOCTEXT("C6_01When", "The courtroom");
    MC6_01.DayLine = LOCTEXT("C6_01Day", "Put My Name There");
    MC6_01.Choices = { { TEXT("c6_01.manner"), TEXT("the_door") } };

    FStoryMission& MC6_02 = Out.AddDefaulted_GetRef();
    MC6_02.Id = TEXT("C6_02");
    MC6_02.Build = &ATNWKOpeningDirector::BuildC6_02;
    MC6_02.Title = LOCTEXT("C6_02Title", "The Price of a Place");
    MC6_02.When = LOCTEXT("C6_02When", "The asset receiver's office");
    MC6_02.DayLine = LOCTEXT("C6_02Day", "The Price of a Place");

    FStoryMission& MC6_03 = Out.AddDefaulted_GetRef();
    MC6_03.Id = TEXT("C6_03");
    MC6_03.Build = &ATNWKOpeningDirector::BuildC6_03;
    MC6_03.Title = LOCTEXT("C6_03Title", "A Sentence Is Not an Answer");
    MC6_03.When = LOCTEXT("C6_03When", "Court and jail");
    MC6_03.DayLine = LOCTEXT("C6_03Day", "A Sentence Is Not an Answer");

    FStoryMission& MC6_04 = Out.AddDefaulted_GetRef();
    MC6_04.Id = TEXT("C6_04");
    MC6_04.Build = &ATNWKOpeningDirector::BuildC6_04;
    MC6_04.Title = LOCTEXT("C6_04Title", "The Things He Can Give Back");
    MC6_04.When = LOCTEXT("C6_04When", "The cell, over months");
    MC6_04.DayLine = LOCTEXT("C6_04Day", "The Things He Can Give Back");

    FStoryMission& MC6_05 = Out.AddDefaulted_GetRef();
    MC6_05.Id = TEXT("C6_05");
    MC6_05.Build = &ATNWKOpeningDirector::BuildC6_05;
    MC6_05.Title = LOCTEXT("C6_05Title", "There Is Still a Train");
    MC6_05.When = LOCTEXT("C6_05When", "The visit");
    MC6_05.DayLine = LOCTEXT("C6_05Day", "There Is Still a Train");

}

void ATNWKOpeningDirector::BuildSetsC6() {}
void ATNWKOpeningDirector::DressC6() {}

void ATNWKOpeningDirector::BuildC6_01(FName Stage) { BuildUnstaged(TEXT("C6_01"), Stage); }
void ATNWKOpeningDirector::BuildC6_02(FName Stage) { BuildUnstaged(TEXT("C6_02"), Stage); }
void ATNWKOpeningDirector::BuildC6_03(FName Stage) { BuildUnstaged(TEXT("C6_03"), Stage); }
void ATNWKOpeningDirector::BuildC6_04(FName Stage) { BuildUnstaged(TEXT("C6_04"), Stage); }
void ATNWKOpeningDirector::BuildC6_05(FName Stage) { BuildUnstaged(TEXT("C6_05"), Stage); }

#undef LOCTEXT_NAMESPACE
