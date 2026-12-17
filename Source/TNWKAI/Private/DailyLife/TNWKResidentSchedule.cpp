// The Names We Keep: an unofficial fan concept. Original work.

#include "DailyLife/TNWKResidentSchedule.h"

#include "DailyLife/TNWKScheduleResolver.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif


#define LOCTEXT_NAMESPACE "TNWKResidentSchedule"

bool UTNWKResidentSchedule::CheckData(TArray<FText>& OutProblems) const
{
    const int32 Before = OutProblems.Num();

    if (Data.ResidentId.IsNone())
    {
        OutProblems.Add(LOCTEXT("NoResident", "ResidentId is empty; use a person ID from world-state/data/world.json."));
    }
    if (Data.DefaultActivity.IsNone())
    {
        OutProblems.Add(LOCTEXT("NoDefault", "DefaultActivity is empty."));
    }
    if (Data.VariationFraction < 0.0f || Data.VariationFraction > TNWKMaxScheduleVariation)
    {
        OutProblems.Add(LOCTEXT("Variation", "VariationFraction must lie in [0, 0.2]."));
    }
    if (Data.Blocks.Num() > TNWKMaxScheduleBlocks)
    {
        OutProblems.Add(FText::Format(LOCTEXT("TooMany", "{0} blocks; at most {1}."), Data.Blocks.Num(), TNWKMaxScheduleBlocks));
    }

    for (int32 Index = 0; Index < Data.Blocks.Num(); ++Index)
    {
        const FTNWKScheduleBlock& Block = Data.Blocks[Index];
        if (Block.Activity.IsNone())
        {
            OutProblems.Add(FText::Format(LOCTEXT("NoActivity", "Block {0} has no activity."), Index));
        }
        if (Block.StartMinute < 0 || Block.StartMinute >= TNWKMinutesPerDay || Block.EndMinute < 0 || Block.EndMinute >= TNWKMinutesPerDay)
        {
            OutProblems.Add(FText::Format(LOCTEXT("Minutes", "Block {0} ({1}) has minutes outside [0, 1440)."), Index, FText::FromName(Block.Activity)));
        }
        if ((Block.SeasonMask & 0xF) == 0)
        {
            OutProblems.Add(FText::Format(LOCTEXT("Seasons", "Block {0} ({1}) applies in no season."), Index, FText::FromName(Block.Activity)));
        }
        if (Block.Interactables.Num() > 0 && Block.FallbackActivity.IsNone())
        {
            // US-AI-01 criterion 2: a resident whose slot is taken takes its fallback within 2 s.
            OutProblems.Add(FText::Format(LOCTEXT("Fallback", "Block {0} ({1}) names interactables but no fallback activity."), Index, FText::FromName(Block.Activity)));
        }
    }

    return OutProblems.Num() == Before;
}

#if WITH_EDITOR
EDataValidationResult UTNWKResidentSchedule::IsDataValid(FDataValidationContext& Context) const
{
    EDataValidationResult Result = Super::IsDataValid(Context);
    TArray<FText> Problems;
    if (!CheckData(Problems))
    {
        for (const FText& Problem : Problems)
        {
            Context.AddError(Problem);
        }
        Result = EDataValidationResult::Invalid;
    }
    return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
