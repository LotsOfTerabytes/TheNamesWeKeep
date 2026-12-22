#include "TNWKInputBindings.h"

#include "Misc/ConfigCacheIni.h"
#include "Misc/DefaultValueHelper.h"
#include "TNWKInputActionRegistry.h"

namespace TNWKInputBindingsPrivate
{
    constexpr int32 SaveVersion = 1;
    const TCHAR* const Section = TEXT("TNWK.InputBindings");

    FString MakeKeyName(const FTNWKInputBindingRow& Row, ETNWKInputFamily Family)
    {
        return FString::Printf(TEXT("Bind.%s.%s.%s"), FTNWKInputActionRegistry::GetContextId(Row.Context),
            FTNWKInputActionRegistry::GetInfo(Row.Action).Id, FTNWKInputActionRegistry::GetFamilyId(Family));
    }

    FString KeyToText(const FKey& Key)
    {
        return Key.IsValid() ? Key.ToString() : FString(TEXT("None"));
    }

    FKey TextToKey(const FString& Text, ETNWKInputFamily Family)
    {
        const FKey Key{ FName(*Text.TrimStartAndEnd()) };
        return FTNWKInputActionRegistry::IsBindableKey(Key, Family) ? Key : FKey();
    }

    FTNWKBindingRef MakeRef(int32 Row, ETNWKInputFamily Family, int32 Slot)
    {
        const FTNWKInputBindingRow& Info = FTNWKInputActionRegistry::GetRows()[Row];
        FTNWKBindingRef Ref;
        Ref.Context = Info.Context;
        Ref.Action = Info.Action;
        Ref.Family = Family;
        Ref.Slot = Slot;
        return Ref;
    }
}

FTNWKInputBindingSet::FTNWKInputBindingSet()
{
    ResetToDefaults();
}

void FTNWKInputBindingSet::ResetToDefaults()
{
    Rows.SetNum(FTNWKInputActionRegistry::GetRows().Num());
    ResetFamily(ETNWKInputFamily::KeyboardMouse);
    ResetFamily(ETNWKInputFamily::Gamepad);
}

void FTNWKInputBindingSet::ResetFamily(ETNWKInputFamily Family)
{
    const TConstArrayView<FTNWKInputBindingRow> Defaults = FTNWKInputActionRegistry::GetRows();
    const int32 F = static_cast<int32>(Family);
    for (int32 Row = 0; Row < Rows.Num(); ++Row)
    {
        for (int32 Slot = 0; Slot < TNWKInputSlotCount; ++Slot)
        {
            Rows[Row].Keys[F][Slot] = Defaults[Row].Defaults[F][Slot];
        }
    }
}

FKey FTNWKInputBindingSet::GetKey(const FTNWKBindingRef& Ref) const
{
    const int32 Row = FTNWKInputActionRegistry::FindRow(Ref.Context, Ref.Action);
    return Row != INDEX_NONE && Ref.Slot >= 0 && Ref.Slot < TNWKInputSlotCount ? GetRowKey(Row, Ref.Family, Ref.Slot) : FKey();
}

FKey FTNWKInputBindingSet::GetFirstKey(ETNWKInputContext Context, ETNWKInputAction Action, ETNWKInputFamily Family) const
{
    const int32 Row = FTNWKInputActionRegistry::FindRow(Context, Action);
    if (Row != INDEX_NONE)
    {
        for (int32 Slot = 0; Slot < TNWKInputSlotCount; ++Slot)
        {
            const FKey& Key = GetRowKey(Row, Family, Slot);
            if (Key.IsValid())
            {
                return Key;
            }
        }
    }
    return FKey();
}

const FKey& FTNWKInputBindingSet::GetRowKey(int32 Row, ETNWKInputFamily Family, int32 Slot) const
{
    return Rows[Row].Keys[static_cast<int32>(Family)][Slot];
}

ETNWKRebindResult FTNWKInputBindingSet::Rebind(const FTNWKBindingRef& Ref, const FKey& Key, ETNWKConflictPolicy Policy,
    TArray<FTNWKBindingRef>* OutConflicts)
{
    TArray<int32, TInlineAllocator<4>> TargetRows;
    const int32 Row = FTNWKInputActionRegistry::FindRow(Ref.Context, Ref.Action);
    if (Row != INDEX_NONE)
    {
        TargetRows.Add(Row);
    }
    return ApplyRebind(TargetRows, Ref.Family, Ref.Slot, Key, Policy, OutConflicts);
}

ETNWKRebindResult FTNWKInputBindingSet::RebindInGameplay(ETNWKInputAction Action, ETNWKInputFamily Family, int32 Slot, const FKey& Key,
    ETNWKConflictPolicy Policy, TArray<FTNWKBindingRef>* OutConflicts)
{
    TArray<int32, TInlineAllocator<4>> TargetRows;
    const TConstArrayView<FTNWKInputBindingRow> Table = FTNWKInputActionRegistry::GetRows();
    for (int32 Row = 0; Row < Table.Num(); ++Row)
    {
        if (Table[Row].Action == Action && Table[Row].Context != ETNWKInputContext::Menu)
        {
            TargetRows.Add(Row);
        }
    }
    return ApplyRebind(TargetRows, Family, Slot, Key, Policy, OutConflicts);
}

ETNWKRebindResult FTNWKInputBindingSet::ApplyRebind(TConstArrayView<int32> TargetRows, ETNWKInputFamily Family, int32 Slot, const FKey& Key,
    ETNWKConflictPolicy Policy, TArray<FTNWKBindingRef>* OutConflicts)
{
    static_assert(TNWKInputSlotCount == 2, "The slot swap below assumes two slots.");
    if (OutConflicts)
    {
        OutConflicts->Reset();
    }
    if (TargetRows.IsEmpty() || Slot < 0 || Slot >= TNWKInputSlotCount)
    {
        return ETNWKRebindResult::NotRemappable;
    }

    const TConstArrayView<FTNWKInputBindingRow> Table = FTNWKInputActionRegistry::GetRows();
    const int32 F = static_cast<int32>(Family);
    if (FTNWKInputActionRegistry::GetInfo(Table[TargetRows[0]].Action).bAnalog)
    {
        return ETNWKRebindResult::NotRemappable;
    }
    if (!FTNWKInputActionRegistry::IsBindableKey(Key, Family))
    {
        return ETNWKRebindResult::KeyNotAllowed;
    }

    struct FDisplaced
    {
        int32 Row = INDEX_NONE;
        int32 Slot = 0;
        FKey Replacement;
    };
    TArray<FDisplaced, TInlineAllocator<8>> Displaced;

    // Work on a copy, so a refused change leaves everything as it was.
    FTNWKInputBindingSet Candidate = *this;
    for (const int32 Target : TargetRows)
    {
        const FKey Old = Rows[Target].Keys[F][Slot];
        if (Rows[Target].Keys[F][1 - Slot] == Key)
        {
            Candidate.Rows[Target].Keys[F][1 - Slot] = Old;
        }
        Candidate.Rows[Target].Keys[F][Slot] = Key;

        for (int32 Row = 0; Row < Table.Num(); ++Row)
        {
            if (TargetRows.Contains(Row) || !FTNWKInputActionRegistry::CanBeActiveTogether(Table[Row].Context, Table[Target].Context))
            {
                continue;
            }
            for (int32 OtherSlot = 0; OtherSlot < TNWKInputSlotCount; ++OtherSlot)
            {
                const bool bKnown = Displaced.ContainsByPredicate([Row, OtherSlot](const FDisplaced& Entry)
                {
                    return Entry.Row == Row && Entry.Slot == OtherSlot;
                });
                if (Rows[Row].Keys[F][OtherSlot] == Key && !bKnown)
                {
                    FDisplaced& Entry = Displaced.AddDefaulted_GetRef();
                    Entry.Row = Row;
                    Entry.Slot = OtherSlot;
                    Entry.Replacement = Old;
                }
            }
        }
    }

    if (!Displaced.IsEmpty())
    {
        if (OutConflicts)
        {
            for (const FDisplaced& Entry : Displaced)
            {
                OutConflicts->Add(TNWKInputBindingsPrivate::MakeRef(Entry.Row, Family, Entry.Slot));
            }
        }
        if (Policy != ETNWKConflictPolicy::Swap)
        {
            return ETNWKRebindResult::Conflict;
        }
        for (const FDisplaced& Entry : Displaced)
        {
            // Escape and Options are Pause's own: the other action can't have one in exchange.
            if (FTNWKInputActionRegistry::IsReservedFrom(Table[Entry.Row].Context, Table[Entry.Row].Action, Entry.Replacement))
            {
                return ETNWKRebindResult::WouldUnbindRequired;
            }
            Candidate.Rows[Entry.Row].Keys[F][Entry.Slot] = Entry.Replacement;
        }
        // The key given up may itself clash where the displaced action also lives.
        for (const FDisplaced& Entry : Displaced)
        {
            if (Candidate.RowHasConflict(Entry.Row, Family, OutConflicts))
            {
                return ETNWKRebindResult::Conflict;
            }
            if (Candidate.IsRequiredRowUnbound(Entry.Row, Family))
            {
                return ETNWKRebindResult::WouldUnbindRequired;
            }
        }
    }

    if (FTNWKInputActionRegistry::IsReservedFrom(Table[TargetRows[0]].Context, Table[TargetRows[0]].Action, Key))
    {
        return ETNWKRebindResult::KeyNotAllowed;
    }
    Rows = MoveTemp(Candidate.Rows);
    return ETNWKRebindResult::Done;
}

ETNWKRebindResult FTNWKInputBindingSet::Clear(const FTNWKBindingRef& Ref)
{
    const int32 Row = FTNWKInputActionRegistry::FindRow(Ref.Context, Ref.Action);
    if (Row == INDEX_NONE || Ref.Slot < 0 || Ref.Slot >= TNWKInputSlotCount || FTNWKInputActionRegistry::GetInfo(Ref.Action).bAnalog)
    {
        return ETNWKRebindResult::NotRemappable;
    }
    FKey& Key = Rows[Row].Keys[static_cast<int32>(Ref.Family)][Ref.Slot];
    const FKey Old = Key;
    Key = FKey();
    if (IsRequiredRowUnbound(Row, Ref.Family))
    {
        Key = Old;
        return ETNWKRebindResult::WouldUnbindRequired;
    }
    return ETNWKRebindResult::Done;
}

bool FTNWKInputBindingSet::RowHasConflict(int32 Row, ETNWKInputFamily Family, TArray<FTNWKBindingRef>* OutConflicts) const
{
    const TConstArrayView<FTNWKInputBindingRow> Table = FTNWKInputActionRegistry::GetRows();
    const int32 F = static_cast<int32>(Family);
    bool bFound = false;
    for (int32 Other = 0; Other < Table.Num(); ++Other)
    {
        if (Other == Row || !FTNWKInputActionRegistry::CanBeActiveTogether(Table[Row].Context, Table[Other].Context))
        {
            continue;
        }
        for (int32 Slot = 0; Slot < TNWKInputSlotCount; ++Slot)
        {
            const FKey& Key = Rows[Other].Keys[F][Slot];
            if (Key.IsValid() && (Key == Rows[Row].Keys[F][0] || Key == Rows[Row].Keys[F][1]))
            {
                bFound = true;
                if (OutConflicts)
                {
                    OutConflicts->AddUnique(TNWKInputBindingsPrivate::MakeRef(Other, Family, Slot));
                }
            }
        }
    }
    return bFound;
}

bool FTNWKInputBindingSet::IsRequiredRowUnbound(int32 Row, ETNWKInputFamily Family) const
{
    const FTNWKInputBindingRow& Info = FTNWKInputActionRegistry::GetRows()[Row];
    const int32 F = static_cast<int32>(Family);
    return FTNWKInputActionRegistry::GetInfo(Info.Action).bRequired && Info.Defaults[F][0].IsValid()
        && !Rows[Row].Keys[F][0].IsValid() && !Rows[Row].Keys[F][1].IsValid();
}

bool FTNWKInputBindingSet::HasConflicts(ETNWKInputFamily Family) const
{
    for (int32 Row = 0; Row < Rows.Num(); ++Row)
    {
        if (RowHasConflict(Row, Family, nullptr))
        {
            return true;
        }
    }
    return false;
}

bool FTNWKInputBindingSet::IsDefault() const
{
    const TConstArrayView<FTNWKInputBindingRow> Table = FTNWKInputActionRegistry::GetRows();
    for (int32 Row = 0; Row < Rows.Num(); ++Row)
    {
        for (int32 F = 0; F < TNWKInputFamilyCount; ++F)
        {
            for (int32 Slot = 0; Slot < TNWKInputSlotCount; ++Slot)
            {
                if (Rows[Row].Keys[F][Slot] != Table[Row].Defaults[F][Slot])
                {
                    return false;
                }
            }
        }
    }
    return true;
}

void FTNWKInputBindingSet::Read(const FConfigFile& File)
{
    ResetToDefaults();

    FString Text;
    int32 Version = 0;
    if (!File.GetString(TNWKInputBindingsPrivate::Section, TEXT("Version"), Text) || !FDefaultValueHelper::ParseInt(*Text, Version) || Version < 1)
    {
        return;
    }

    const TConstArrayView<FTNWKInputBindingRow> Table = FTNWKInputActionRegistry::GetRows();
    for (const ETNWKInputFamily Family : { ETNWKInputFamily::KeyboardMouse, ETNWKInputFamily::Gamepad })
    {
        const int32 F = static_cast<int32>(Family);
        TArray<int32> Changed;
        for (int32 Row = 0; Row < Table.Num(); ++Row)
        {
            if (FTNWKInputActionRegistry::GetInfo(Table[Row].Action).bAnalog
                || !File.GetString(TNWKInputBindingsPrivate::Section, *TNWKInputBindingsPrivate::MakeKeyName(Table[Row], Family), Text))
            {
                continue;
            }
            TArray<FString> Parts;
            Text.ParseIntoArray(Parts, TEXT(","), false);
            for (int32 Slot = 0; Slot < TNWKInputSlotCount; ++Slot)
            {
                const FKey Saved = Parts.IsValidIndex(Slot) ? TNWKInputBindingsPrivate::TextToKey(Parts[Slot], Family) : FKey();
                Rows[Row].Keys[F][Slot] = FTNWKInputActionRegistry::IsReservedFrom(Table[Row].Context, Table[Row].Action, Saved) ? FKey() : Saved;
            }
            if (Rows[Row].Keys[F][0] == Rows[Row].Keys[F][1])
            {
                Rows[Row].Keys[F][1] = FKey();
            }
            Changed.Add(Row);
        }

        // A default added since the save may now clash with a key the player chose. The player's choice wins.
        for (const int32 Chosen : Changed)
        {
            for (int32 Row = 0; Row < Table.Num(); ++Row)
            {
                if (Changed.Contains(Row) || !FTNWKInputActionRegistry::CanBeActiveTogether(Table[Row].Context, Table[Chosen].Context))
                {
                    continue;
                }
                for (int32 Slot = 0; Slot < TNWKInputSlotCount; ++Slot)
                {
                    FKey& Key = Rows[Row].Keys[F][Slot];
                    if (Key.IsValid() && (Key == Rows[Chosen].Keys[F][0] || Key == Rows[Chosen].Keys[F][1]))
                    {
                        Key = FKey();
                    }
                }
            }
        }

        bool bUsable = !HasConflicts(Family);
        for (int32 Row = 0; Row < Table.Num() && bUsable; ++Row)
        {
            bUsable = !IsRequiredRowUnbound(Row, Family);
        }
        if (!bUsable)
        {
            UE_LOG(LogTNWKInput, Warning, TEXT("Saved %s bindings can't be used. That device is back to its default layout."),
                FTNWKInputActionRegistry::GetFamilyId(Family));
            ResetFamily(Family);
        }
    }
}

void FTNWKInputBindingSet::Write(FConfigFile& File) const
{
    File.Remove(TNWKInputBindingsPrivate::Section);
    File.SetString(TNWKInputBindingsPrivate::Section, TEXT("Version"), *LexToString(TNWKInputBindingsPrivate::SaveVersion));

    const TConstArrayView<FTNWKInputBindingRow> Table = FTNWKInputActionRegistry::GetRows();
    for (int32 Row = 0; Row < Rows.Num(); ++Row)
    {
        for (const ETNWKInputFamily Family : { ETNWKInputFamily::KeyboardMouse, ETNWKInputFamily::Gamepad })
        {
            const int32 F = static_cast<int32>(Family);
            const FKey (&Keys)[TNWKInputSlotCount] = Rows[Row].Keys[F];
            if (Keys[0] != Table[Row].Defaults[F][0] || Keys[1] != Table[Row].Defaults[F][1])
            {
                const FString Value = TNWKInputBindingsPrivate::KeyToText(Keys[0]) + TEXT(",") + TNWKInputBindingsPrivate::KeyToText(Keys[1]);
                File.SetString(TNWKInputBindingsPrivate::Section, *TNWKInputBindingsPrivate::MakeKeyName(Table[Row], Family), *Value);
            }
        }
    }
}
