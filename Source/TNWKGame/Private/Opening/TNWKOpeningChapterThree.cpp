// Chapter Three: C3_01 to C3_05, one function per mission. How to write one: docs/MISSION_SCRIPTING.md. Lines come from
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

#define LOCTEXT_NAMESPACE "TNWKOpeningC3"

using TNWKGreybox::EShape;

void ATNWKOpeningDirector::ChapterThreeMissions(TArray<FStoryMission>& Out)
{
    FStoryMission& MC3_01 = Out.AddDefaulted_GetRef();
    MC3_01.Id = TEXT("C3_01");
    MC3_01.Build = &ATNWKOpeningDirector::BuildC3_01;
    MC3_01.Title = LOCTEXT("C3_01Title", "Her Own Horse");
    MC3_01.When = LOCTEXT("C3_01When", "The road to a survivor's home");
    MC3_01.Giver = TEXT("rosa");
    MC3_01.Ready = LOCTEXT("C3_01Ready", "I'm ready.");
    MC3_01.DayLine = LOCTEXT("C3_01Day", "Her Own Horse");

    FStoryMission& MC3_02 = Out.AddDefaulted_GetRef();
    MC3_02.Id = TEXT("C3_02");
    MC3_02.Build = &ATNWKOpeningDirector::BuildC3_02;
    MC3_02.Title = LOCTEXT("C3_02Title", "The Vote");
    MC3_02.When = LOCTEXT("C3_02When", "The reading room");
    MC3_02.Giver = TEXT("bea");
    MC3_02.Ready = LOCTEXT("C3_02Ready", "I'm ready.");
    MC3_02.DayLine = LOCTEXT("C3_02Day", "The Vote");
    MC3_02.Choices = { { TEXT("c3_02.amos_stance"), TEXT("vote") } };

    FStoryMission& MC3_03 = Out.AddDefaulted_GetRef();
    MC3_03.Id = TEXT("C3_03");
    MC3_03.Build = &ATNWKOpeningDirector::BuildC3_03;
    MC3_03.Title = LOCTEXT("C3_03Title", "Westbound Freight");
    MC3_03.When = LOCTEXT("C3_03When", "The west road to Lark Siding");
    MC3_03.Giver = TEXT("tom");
    MC3_03.Ready = LOCTEXT("C3_03Ready", "I'm ready.");
    MC3_03.DayLine = LOCTEXT("C3_03Day", "Westbound Freight");
    MC3_03.Choices = { { TEXT("c3_03.contribution"), TEXT("arrive") }, { TEXT("c3_03.priority"), TEXT("arrive") } };

    FStoryMission& MC3_04 = Out.AddDefaulted_GetRef();
    MC3_04.Id = TEXT("C3_04");
    MC3_04.Build = &ATNWKOpeningDirector::BuildC3_04;
    MC3_04.Title = LOCTEXT("C3_04Title", "A Case With Two Names");
    MC3_04.When = LOCTEXT("C3_04When", "Pike's office and separate counsel");
    MC3_04.Giver = TEXT("nell");
    MC3_04.Ready = LOCTEXT("C3_04Ready", "I'm ready.");
    MC3_04.DayLine = LOCTEXT("C3_04Day", "A Case With Two Names");

    FStoryMission& MC3_05 = Out.AddDefaulted_GetRef();
    MC3_05.Id = TEXT("C3_05");
    MC3_05.Build = &ATNWKOpeningDirector::BuildC3_05;
    MC3_05.Title = LOCTEXT("C3_05Title", "A House With Windows");
    MC3_05.When = LOCTEXT("C3_05When", "The reading room");
    MC3_05.Giver = TEXT("rosa");
    MC3_05.Ready = LOCTEXT("C3_05Ready", "I'm ready.");
    MC3_05.DayLine = LOCTEXT("C3_05Day", "A House With Windows");

}

void ATNWKOpeningDirector::BuildSetsC3() {}
void ATNWKOpeningDirector::DressC3() {}

void ATNWKOpeningDirector::BuildC3_01(FName Stage) { BuildUnstaged(TEXT("C3_01"), Stage); }
void ATNWKOpeningDirector::BuildC3_02(FName Stage) { BuildUnstaged(TEXT("C3_02"), Stage); }
void ATNWKOpeningDirector::BuildC3_03(FName Stage) { BuildUnstaged(TEXT("C3_03"), Stage); }
void ATNWKOpeningDirector::BuildC3_04(FName Stage) { BuildUnstaged(TEXT("C3_04"), Stage); }
void ATNWKOpeningDirector::BuildC3_05(FName Stage) { BuildUnstaged(TEXT("C3_05"), Stage); }

#undef LOCTEXT_NAMESPACE
