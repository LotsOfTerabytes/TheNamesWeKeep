#include "Prompts/TNWKPromptTypes.h"

float FTNWKHoldPolicy::EffectiveSeconds(float AuthoredSeconds, float PlayerSeconds)
{
    const float Authored = AuthoredSeconds > 0.0f ? AuthoredSeconds : DefaultSeconds;
    const float Player = FMath::Clamp(PlayerSeconds, MinSeconds, MaxSeconds);
    return FMath::Clamp(Authored * Player / DefaultSeconds, MinSeconds, MaxSeconds);
}

bool FTNWKHoldTracker::Update(bool bDown, float DeltaSeconds, float EffectiveSeconds, bool bToggle)
{
    const bool bPressed = bDown && !bWasDown;
    bWasDown = bDown;

    if (bSpent)
    {
        Progress = 0.0f;
        if (bDown) { return false; }
        bSpent = false;
        return false;
    }
    if (bToggle)
    {
        if (bPressed) { bRunning = !bRunning; }
    }
    else
    {
        bRunning = bDown;
    }
    if (!bRunning)
    {
        Progress = 0.0f;
        return false;
    }
    Progress = FMath::Min(1.0f, Progress + DeltaSeconds / FMath::Max(EffectiveSeconds, UE_KINDA_SMALL_NUMBER));
    if (Progress < 1.0f - UE_KINDA_SMALL_NUMBER)
    {
        return false;
    }
    Progress = 1.0f;
    bRunning = false;
    bSpent = true;
    return true;
}

void FTNWKHoldTracker::Reset()
{
    *this = FTNWKHoldTracker();
}

bool FTNWKSymbolSwitch::Set(bool bInController)
{
    Travel = 0.0f;
    const bool bChanged = bController != bInController;
    bController = bInController;
    return bChanged;
}

bool FTNWKSymbolSwitch::OnKeyOrButton(const FKey& Key)
{
    return Set(Key.IsGamepadKey());
}

bool FTNWKSymbolSwitch::OnStick(float Value)
{
    return FMath::Abs(Value) >= StickThreshold && Set(true);
}

bool FTNWKSymbolSwitch::OnMouseTravel(float Pixels)
{
    if (!bController)
    {
        return false;
    }
    Travel += FMath::Abs(Pixels);
    return Travel >= MouseTravelPx && Set(false);
}

namespace TNWKPrompts
{
    void Arrange(TArray<FTNWKPromptEntry>& Prompts, ETNWKHudMode Mode, ETNWKPromptRole AllowedRole)
    {
        if (Mode == ETNWKHudMode::Nothing)
        {
            Prompts.Reset();
            return;
        }
        Prompts.RemoveAll([Mode, AllowedRole](const FTNWKPromptEntry& Each)
        {
            return Each.Verb.IsEmpty() || (Mode == ETNWKHudMode::OnlyRole && Each.Role != AllowedRole);
        });
        Prompts.StableSort([](const FTNWKPromptEntry& A, const FTNWKPromptEntry& B) { return A.Role < B.Role; });
        const int32 Most = Mode == ETNWKHudMode::OnlyRole ? 1 : MaxVisible;
        if (Prompts.Num() > Most)
        {
            Prompts.SetNum(Most);
        }
    }

    static bool IsProperNoun(const FString& Word)
    {
        static const TCHAR* const Names[] =
        {
            TEXT("Mercy"), TEXT("Amos"), TEXT("Nell"), TEXT("Bea"), TEXT("Rosa"), TEXT("Tom"), TEXT("Silas"), TEXT("Nathan"),
            TEXT("June"), TEXT("Archie"), TEXT("Bertha"), TEXT("Pike"), TEXT("Dane"), TEXT("Harker"), TEXT("Haddon"), TEXT("Haddons"),
            TEXT("Price"), TEXT("Prices"), TEXT("Lindqvist"), TEXT("Lindqvists"), TEXT("Meridian"), TEXT("Riggs"), TEXT("Lark"), TEXT("Siding"),
            TEXT("Black"), TEXT("Creek"), TEXT("Sixmile"), TEXT("Cut"), TEXT("Hollow"), TEXT("Pass"), TEXT("Strawberry"), TEXT("Blackwater")
        };
        for (const TCHAR* Name : Names)
        {
            if (Word.Equals(Name, ESearchCase::CaseSensitive)) { return true; }
        }
        return false;
    }

    TArray<FString> LintVerb(const FString& Verb)
    {
        TArray<FString> Problems;
        if (Verb.TrimStartAndEnd().IsEmpty())
        {
            Problems.Add(TEXT("The verb is empty."));
            return Problems;
        }
        if (Verb.Len() > MaxVerbLength)
        {
            Problems.Add(FString::Printf(TEXT("\"%s\" is %d characters; %d is the most."), *Verb, Verb.Len(), MaxVerbLength));
        }

        // Words, without possessives or punctuation.
        TArray<FString> Words;
        FString Word;
        for (int32 Index = 0; Index <= Verb.Len(); ++Index)
        {
            const TCHAR Letter = Index < Verb.Len() ? Verb[Index] : TEXT(' ');
            if (FChar::IsAlpha(Letter)) { Word.AppendChar(Letter); continue; }
            if (Word.Len() > 1 || (Word.Len() == 1 && Words.Num() == 0)) { Words.Add(Word); }
            Word.Reset();
        }

        static const TCHAR* const Moral[] =
        {
            TEXT("honour"), TEXT("honor"), TEXT("good"), TEXT("evil"), TEXT("redeem"), TEXT("forgive"), TEXT("atone"), TEXT("deserve"),
            TEXT("sin"), TEXT("righteous")
        };
        bool bCapitals = false;
        for (int32 Index = 0; Index < Words.Num(); ++Index)
        {
            const FString& Each = Words[Index];
            // "Press E" and "Interact" are instructions about the controls. "Clean the press" is a verb about a machine.
            if (Each.Equals(TEXT("Press"), ESearchCase::CaseSensitive) || Each.Equals(TEXT("Interact"), ESearchCase::IgnoreCase))
            {
                Problems.Add(FString::Printf(TEXT("\"%s\" names a control, not an action."), *Each));
            }
            for (const TCHAR* Denied : Moral)
            {
                if (Each.Equals(Denied, ESearchCase::IgnoreCase)) { Problems.Add(FString::Printf(TEXT("\"%s\" judges the player."), *Each)); }
            }
            const bool bAllCapitals = Each.Len() > 1 && Each.Equals(Each.ToUpper(), ESearchCase::CaseSensitive);
            bCapitals |= bAllCapitals || (Index > 0 && FChar::IsUpper(Each[0]) && !IsProperNoun(Each));
        }
        if (bCapitals)
        {
            Problems.Add(FString::Printf(TEXT("\"%s\" is not in sentence case."), *Verb));
        }
        return Problems;
    }
}
