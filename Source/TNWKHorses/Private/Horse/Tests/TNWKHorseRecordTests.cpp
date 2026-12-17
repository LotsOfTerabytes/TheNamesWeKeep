#include "Horse/TNWKHorseEntityStore.h"
#include "Horse/TNWKHorseIdentity.h"
#include "Horse/TNWKHorseRecordCodec.h"
#include "Horse/TNWKHorseRegistrySubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"

namespace TNWKHorseRecordTests
{
    constexpr EAutomationTestFlags Flags =
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

    FTNWKTackPiece Piece(ETNWKTackSlot Slot, const TCHAR* Id, TArray<FName> Items = {})
    {
        FTNWKTackPiece Result;
        Result.Slot = Slot;
        Result.PieceId = FName(Id);
        Result.CarriedItems = MoveTemp(Items);
        return Result;
    }

    // New detail (pipeline section 8, awaiting the writers): proposed coats and tack, test data only.
    UTNWKHorseIdentity* MakeNell()
    {
        UTNWKHorseIdentity* Identity = NewObject<UTNWKHorseIdentity>(GetTransientPackage());
        Identity->HorseId = TNWKHorseIds::Nell();
        Identity->OwnerId = TEXT("nell");
        Identity->Coat.Base = ETNWKCoatColour::Chestnut;
        Identity->Markings.Face = ETNWKFaceMarking::Star;
        Identity->Markings.HindLeft = ETNWKLegMarking::Sock;
        Identity->StartingTack = {
            Piece(ETNWKTackSlot::Saddle, TEXT("tack.saddle.side_rigged")),
            Piece(ETNWKTackSlot::Bridle, TEXT("tack.bridle.plain")),
            Piece(ETNWKTackSlot::Saddlebags, TEXT("tack.saddlebags.paper_cut"), { TEXT("item.nell_papers") }),
            Piece(ETNWKTackSlot::DocumentRoll, TEXT("tack.document_roll.waxed_canvas"), { TEXT("item.nell_documents") }) };
        Identity->bPrincipalHorse = true;
        Identity->StartingBond = 0.4f;
        return Identity;
    }

    UTNWKHorseIdentity* MakeAmos()
    {
        UTNWKHorseIdentity* Identity = NewObject<UTNWKHorseIdentity>(GetTransientPackage());
        Identity->HorseId = TNWKHorseIds::Amos();
        Identity->OwnerId = TEXT("amos");
        Identity->Coat.Base = ETNWKCoatColour::Dun;
        Identity->StartingTack = {
            Piece(ETNWKTackSlot::Saddle, TEXT("tack.saddle.plain_worn")),
            Piece(ETNWKTackSlot::Bridle, TEXT("tack.bridle.worn")) };
        Identity->bPrincipalHorse = true;
        return Identity;
    }

    /** Game-instance subsystems are Within=GameInstance, so they need a game instance outer. */
    UTNWKHorseRegistrySubsystem* MakeRegistry()
    {
        UGameInstance* Instance = NewObject<UGameInstance>(GetTransientPackage());
        return NewObject<UTNWKHorseRegistrySubsystem>(Instance);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKHorseRecordRoundTripTest, "TNWK.Horses.RecordRoundTrip", TNWKHorseRecordTests::Flags)

bool FTNWKHorseRecordRoundTripTest::RunTest(const FString& Parameters)
{
    using namespace TNWKHorseRecordTests;
    UTNWKHorseIdentity* Nell = MakeNell();
    UTNWKHorseIdentity* Amos = MakeAmos();

    // Play: Nell's horse is ridden, its bond grows, the document roll gains a second item, it is stabled at Mercy.
    UTNWKHorseRegistrySubsystem* Before = MakeRegistry();
    TestTrue(TEXT("Nell's horse registers"), Before->RegisterIdentity(Nell));
    TestTrue(TEXT("Amos's horse registers"), Before->RegisterIdentity(Amos));
    FTNWKHorseCondition Condition;
    Condition.Bond = 0.62f;
    Condition.Health = 0.9f;
    Condition.Stamina = 0.8f;
    TestTrue(TEXT("Condition set"), Before->SetCondition(TNWKHorseIds::Nell(), Condition));
    TestTrue(TEXT("Tack changed"), Before->SetTackPiece(TNWKHorseIds::Nell(),
        Piece(ETNWKTackSlot::DocumentRoll, TEXT("tack.document_roll.waxed_canvas"), { TEXT("item.nell_documents"), TEXT("item.lindqvist_letter") })));
    FTNWKHorseRecord Placed = *Before->FindRecord(TNWKHorseIds::Nell());
    Placed.Whereabouts.ZoneId = TEXT("mercy");
    Placed.Whereabouts.PlaceId = TEXT("mercy.livery");
    Placed.Whereabouts.bStabled = true;
    Placed.Whereabouts.Location = FVector(12345.5, -678.25, 410.0);
    Placed.Whereabouts.YawDegrees = 92.5f;
    TestTrue(TEXT("Record placed"), Before->SetRecord(Placed));

    // Save into physical.entities alongside a non-horse entity, then through JSON text.
    FTNWKHorseMemoryEntityStore Saved;
    TSharedRef<FJsonObject> Ledger = MakeShared<FJsonObject>();
    Ledger->SetStringField(TEXT("kind"), TEXT("object"));
    Saved.WriteEntity(TEXT("object.mercy_ledger"), Ledger);
    TestEqual(TEXT("Both horses written"), Before->SaveTo(Saved), 2);
    const FString Text = Saved.ToJsonString();
    FTNWKHorseMemoryEntityStore Reloaded;
    TestTrue(TEXT("Entities parse back"), Reloaded.FromJsonString(Text));
    TestEqual(TEXT("Every entity survives the text"), Reloaded.Num(), 3);

    // Load into a fresh registry that only knows the starting identities.
    UTNWKHorseRegistrySubsystem* After = MakeRegistry();
    After->RegisterIdentity(Nell);
    After->RegisterIdentity(Amos);
    TArray<FString> Errors;
    TestEqual(TEXT("Two horses load; the ledger is ignored"), After->LoadFrom(Reloaded, &Errors), 2);
    TestEqual(TEXT("No load errors"), Errors.Num(), 0);

    const FTNWKHorseRecord* Loaded = After->FindRecord(TNWKHorseIds::Nell());
    if (!TestNotNull(TEXT("Nell's record loaded"), Loaded))
    {
        return false;
    }
    TestTrue(TEXT("Nell's record matches the pre-save state exactly (criterion 1)"), Loaded->Equals(Placed));
    FTNWKHorseAppearance LoadedLook;
    After->GetAppearance(TNWKHorseIds::Nell(), LoadedLook);
    TestTrue(TEXT("Coat, markings and every tack piece match for scenes"), LoadedLook == Placed.MakeAppearance());
    const FTNWKTackPiece* Roll = Loaded->FindTack(ETNWKTackSlot::DocumentRoll);
    TestTrue(TEXT("The document roll still carries both items in order"),
        Roll && Roll->CarriedItems.Num() == 2 && Roll->CarriedItems[1] == FName(TEXT("item.lindqvist_letter")));
    TestTrue(TEXT("Amos's horse is unchanged"), After->FindRecord(TNWKHorseIds::Amos())->Equals(Amos->MakeInitialRecord()));
    TestTrue(TEXT("Ownership survives"), After->GetHorsesOwnedBy(TEXT("nell")) == TArray<FName>{ TNWKHorseIds::Nell() });
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKHorseRecordRulesTest, "TNWK.Horses.RecordRules", TNWKHorseRecordTests::Flags)

bool FTNWKHorseRecordRulesTest::RunTest(const FString& Parameters)
{
    using namespace TNWKHorseRecordTests;

    // Ids follow the physical.entities key pattern.
    TestTrue(TEXT("horse.amos is valid"), TNWKHorseIds::IsValidHorseId(TNWKHorseIds::Amos()));
    TestTrue(TEXT("horse.rosa_draught_6 is valid"), TNWKHorseIds::IsValidHorseId(TNWKHorseIds::RosaDraught(6)));
    TestFalse(TEXT("Upper case is refused"), TNWKHorseIds::IsValidHorseId(TEXT("horse.Amos")));
    TestFalse(TEXT("Another kind's id is refused"), TNWKHorseIds::IsValidHorseId(TEXT("wagon.rosa_1")));
    TestFalse(TEXT("A bare prefix is refused"), TNWKHorseIds::IsValidHorseId(TEXT("horse.")));

    // The codec refuses what it cannot read safely.
    const FTNWKHorseRecord Nell = MakeNell()->MakeInitialRecord();
    FTNWKHorseRecord Out;
    FString Error;
    TSharedRef<FJsonObject> Newer = FTNWKHorseRecordCodec::ToJson(Nell);
    Newer->SetNumberField(TEXT("v"), FTNWKHorseRecordCodec::FormatVersion + 1);
    TestFalse(TEXT("A newer version is refused"), FTNWKHorseRecordCodec::FromJson(Nell.HorseId, *Newer, Out, Error));
    TSharedRef<FJsonObject> BadCoat = FTNWKHorseRecordCodec::ToJson(Nell);
    BadCoat->GetObjectField(TEXT("coat"))->SetStringField(TEXT("base"), TEXT("Tartan"));
    TestFalse(TEXT("An unknown coat is refused"), FTNWKHorseRecordCodec::FromJson(Nell.HorseId, *BadCoat, Out, Error));
    TSharedRef<FJsonObject> NotHorse = MakeShared<FJsonObject>();
    NotHorse->SetStringField(TEXT("kind"), TEXT("wagon"));
    TestFalse(TEXT("A wagon entity is not a horse"), FTNWKHorseRecordCodec::FromJson(Nell.HorseId, *NotHorse, Out, Error));
    FTNWKHorseMemoryEntityStore Broken;
    TestFalse(TEXT("Malformed text is refused"), Broken.FromJsonString(TEXT("{ \"horse.nell\": ")));
    TestEqual(TEXT("A refused parse leaves the store empty"), Broken.Num(), 0);

    // Values clamp, and principals' horses keep their bond floor (US-HOR-02).
    UTNWKHorseRegistrySubsystem* Registry = MakeRegistry();
    Registry->RegisterIdentity(MakeNell());
    FTNWKHorseCondition Neglected;
    Neglected.Bond = 0.0f;
    Neglected.Health = 1.5f;
    Neglected.Stamina = -1.0f;
    Registry->SetCondition(TNWKHorseIds::Nell(), Neglected);
    FTNWKHorseCondition Stored;
    Registry->GetCondition(TNWKHorseIds::Nell(), Stored);
    TestEqual(TEXT("Principal bond floor holds"), Stored.Bond, UTNWKHorseIdentity::PrincipalBondFloor);
    TestEqual(TEXT("Health clamps to 1"), Stored.Health, 1.0f);
    TestEqual(TEXT("Stamina clamps to 0"), Stored.Stamina, 0.0f);

    // Capacity: 32 named horses, over twice the 14 planned.
    UTNWKHorseRegistrySubsystem* Full = MakeRegistry();
    for (int32 Index = 0; Index < UTNWKHorseRegistrySubsystem::Capacity; ++Index)
    {
        FTNWKHorseRecord Record;
        Record.HorseId = FName(*FString::Printf(TEXT("horse.capacity_%d"), Index));
        TestTrue(TEXT("Records up to capacity are accepted"), Full->SetRecord(Record));
    }
    FTNWKHorseRecord Extra;
    Extra.HorseId = TEXT("horse.one_too_many");
    TestFalse(TEXT("The registry refuses a 33rd horse"), Full->SetRecord(Extra));

    // Slots hold one piece each, in a stable order.
    FTNWKHorseRecord Tacked;
    Tacked.SetTackPiece(Piece(ETNWKTackSlot::Saddlebags, TEXT("a")));
    Tacked.SetTackPiece(Piece(ETNWKTackSlot::Saddle, TEXT("b")));
    Tacked.SetTackPiece(Piece(ETNWKTackSlot::Saddlebags, TEXT("c")));
    TestEqual(TEXT("A slot holds one piece"), Tacked.Tack.Num(), 2);
    TestTrue(TEXT("Slots sort by slot order"), Tacked.Tack[0].Slot == ETNWKTackSlot::Saddle);
    TestTrue(TEXT("A refit replaces the piece"), Tacked.FindTack(ETNWKTackSlot::Saddlebags)->PieceId == FName(TEXT("c")));
    return true;
}
#endif
