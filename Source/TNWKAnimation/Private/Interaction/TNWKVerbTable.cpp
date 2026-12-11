// The Names We Keep: unofficial fan concept. Original work.

#include "Interaction/TNWKVerbTable.h"

const FTNWKVerbRow* UTNWKVerbTable::FindVerb(FName VerbId) const
{
    if (VerbId.IsNone())
    {
        return nullptr;
    }
    if (!bCacheBuilt)
    {
        BuildCache();
    }
    const int32* Index = IndexById.Find(VerbId);
    return (Index && Verbs.IsValidIndex(*Index)) ? &Verbs[*Index] : nullptr;
}

bool UTNWKVerbTable::Validate(TArray<FTNWKValidationIssue>& OutIssues) const
{
    const FString AssetPath = GetPathName();
    bool bValid = true;
    TSet<FName> Seen;

    auto AddError = [&OutIssues, &AssetPath, &bValid](const TCHAR* Rule, FString Message, FString Fix)
    {
        FTNWKValidationIssue& Issue = OutIssues.AddDefaulted_GetRef();
        Issue.Severity = ETNWKValidationSeverity::Error;
        Issue.Rule = FName(Rule);
        Issue.AssetPath = AssetPath;
        Issue.Message = MoveTemp(Message);
        Issue.Fix = MoveTemp(Fix);
        bValid = false;
    };

    for (int32 Index = 0; Index < Verbs.Num(); ++Index)
    {
        const FTNWKVerbRow& Row = Verbs[Index];
        if (Row.VerbId.IsNone())
        {
            AddError(TEXT("VerbTable.IdMissing"),
                FString::Printf(TEXT("Verb row %d has no id."), Index),
                TEXT("Give the row a stable VerbId such as Carry."));
            continue;
        }
        bool bAlreadySeen = false;
        Seen.Add(Row.VerbId, &bAlreadySeen);
        if (bAlreadySeen)
        {
            AddError(TEXT("VerbTable.IdDuplicate"),
                FString::Printf(TEXT("Verb %s appears more than once."), *Row.VerbId.ToString()),
                TEXT("Keep one row per verb id."));
        }
        if (Row.PromptText.IsEmptyOrWhitespace())
        {
            AddError(TEXT("VerbTable.PromptMissing"),
                FString::Printf(TEXT("Verb %s has no prompt text."), *Row.VerbId.ToString()),
                TEXT("Set the plain verb from the interface spec, for example \"Lift the pins\"."));
        }
    }
    return bValid;
}

void UTNWKVerbTable::InvalidateCache() const
{
    bCacheBuilt = false;
    IndexById.Reset();
}

void UTNWKVerbTable::PostLoad()
{
    Super::PostLoad();
    InvalidateCache();
}

#if WITH_EDITOR
void UTNWKVerbTable::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
    Super::PostEditChangeProperty(PropertyChangedEvent);
    InvalidateCache();
}
#endif

void UTNWKVerbTable::BuildCache() const
{
    IndexById.Reset();
    IndexById.Reserve(Verbs.Num());
    for (int32 Index = 0; Index < Verbs.Num(); ++Index)
    {
        if (!Verbs[Index].VerbId.IsNone() && !IndexById.Contains(Verbs[Index].VerbId))
        {
            IndexById.Add(Verbs[Index].VerbId, Index);
        }
    }
    bCacheBuilt = true;
}
