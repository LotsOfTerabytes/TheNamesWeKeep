// The epilogue, 1910: E01 to E04, one function per mission. How to write one: docs/MISSION_SCRIPTING.md. Lines come from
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

#define LOCTEXT_NAMESPACE "TNWKOpeningE"

using TNWKGreybox::EShape;

void ATNWKOpeningDirector::EpilogueMissions(TArray<FStoryMission>& Out)
{
    FStoryMission& ME01 = Out.AddDefaulted_GetRef();
    ME01.Id = TEXT("E01");
    ME01.Build = &ATNWKOpeningDirector::BuildE01;
    ME01.Title = LOCTEXT("E01Title", "Seven Years of Mail");
    ME01.When = LOCTEXT("E01When", "Mercy, or Lark Siding if Mercy was lost");
    ME01.DayLine = LOCTEXT("E01Day", "Seven Years of Mail");

    FStoryMission& ME02 = Out.AddDefaulted_GetRef();
    ME02.Id = TEXT("E02");
    ME02.Build = &ATNWKOpeningDirector::BuildE02;
    ME02.Title = LOCTEXT("E02Title", "The Whole Account");
    ME02.When = LOCTEXT("E02When", "Interviews, then the print shop");
    ME02.Giver = TEXT("rosa");
    ME02.Ready = LOCTEXT("E02Ready", "I'm ready.");
    ME02.DayLine = LOCTEXT("E02Day", "The Whole Account");

    FStoryMission& ME03 = Out.AddDefaulted_GetRef();
    ME03.Id = TEXT("E03");
    ME03.Build = &ATNWKOpeningDirector::BuildE03;
    ME03.Title = LOCTEXT("E03Title", "No Errand for the Dead");
    ME03.When = LOCTEXT("E03When", "A claimant's property and the open range");
    ME03.Giver = TEXT("silas");
    ME03.Ready = LOCTEXT("E03Ready", "I'm ready.");
    ME03.DayLine = LOCTEXT("E03Day", "No Errand for the Dead");

    FStoryMission& ME04 = Out.AddDefaulted_GetRef();
    ME04.Id = TEXT("E04");
    ME04.Build = &ATNWKOpeningDirector::BuildE04;
    ME04.Title = LOCTEXT("E04Title", "A Table for Everyone");
    ME04.When = LOCTEXT("E04When", "The finished public reading room");
    ME04.Giver = TEXT("tom");
    ME04.Ready = LOCTEXT("E04Ready", "I'm ready.");
    ME04.DayLine = LOCTEXT("E04Day", "A Table for Everyone");

}

void ATNWKOpeningDirector::BuildSetsE() {}
void ATNWKOpeningDirector::DressE() {}

void ATNWKOpeningDirector::BuildE01(FName Stage) { BuildUnstaged(TEXT("E01"), Stage); }
void ATNWKOpeningDirector::BuildE02(FName Stage) { BuildUnstaged(TEXT("E02"), Stage); }
void ATNWKOpeningDirector::BuildE03(FName Stage) { BuildUnstaged(TEXT("E03"), Stage); }
void ATNWKOpeningDirector::BuildE04(FName Stage) { BuildUnstaged(TEXT("E04"), Stage); }

void ATNWKOpeningDirector::ShowCredits() {}

#undef LOCTEXT_NAMESPACE
