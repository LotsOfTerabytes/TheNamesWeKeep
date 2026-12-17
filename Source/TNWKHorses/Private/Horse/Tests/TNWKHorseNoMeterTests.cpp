#include "Horse/TNWKHorse.h"
#include "Horse/TNWKHorseRiderComponent.h"
#include "Horse/TNWKHorseTypes.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "UObject/Class.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"

namespace TNWKHorseNoMeterTests
{
    constexpr EAutomationTestFlags Flags =
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

    const TCHAR* const ModulePackage = TEXT("/Script/TNWKHorses");

    /** Words that name behaviour state D-CH-10 keeps off every screen, sound, rumble and light bar. */
    const TCHAR* const HiddenWords[] = { TEXT("Bond"), TEXT("Trust"), TEXT("Health"), TEXT("Stamina"), TEXT("Fear"), TEXT("Condition") };

    bool NamesHiddenState(const FString& Name)
    {
        for (const TCHAR* Word : HiddenWords)
        {
            if (Name.Contains(Word, ESearchCase::IgnoreCase))
            {
                return true;
            }
        }
        return false;
    }

    /** True if the property is, or contains, a struct that carries hidden state. */
    bool CarriesHiddenStruct(const FProperty* Property)
    {
        if (const FStructProperty* Struct = CastField<FStructProperty>(Property))
        {
            return Struct->Struct == FTNWKHorseCondition::StaticStruct() || Struct->Struct == FTNWKHorseRecord::StaticStruct();
        }
        if (const FArrayProperty* Array = CastField<FArrayProperty>(Property))
        {
            return CarriesHiddenStruct(Array->Inner);
        }
        if (const FSetProperty* Set = CastField<FSetProperty>(Property))
        {
            return CarriesHiddenStruct(Set->ElementProp);
        }
        if (const FMapProperty* Map = CastField<FMapProperty>(Property))
        {
            return CarriesHiddenStruct(Map->KeyProp) || CarriesHiddenStruct(Map->ValueProp);
        }
        return false;
    }

    bool IsInModule(const UObject* Object)
    {
        return Object && Object->GetPackage()->GetName() == ModulePackage;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKHorseNoConditionMeterTest, "TNWK.Horses.NoConditionMeter", TNWKHorseNoMeterTests::Flags)

bool FTNWKHorseNoConditionMeterTest::RunTest(const FString& Parameters)
{
    using namespace TNWKHorseNoMeterTests;
    int32 TypesScanned = 0;
    int32 FunctionsScanned = 0;

    // No Blueprint-visible property, in any horse struct or class, names or carries hidden state.
    auto ScanProperties = [this](const UStruct* Type)
    {
        for (TFieldIterator<FProperty> It(Type, EFieldIteratorFlags::ExcludeSuper); It; ++It)
        {
            const FProperty* Property = *It;
            if (!Property->HasAnyPropertyFlags(CPF_BlueprintVisible | CPF_BlueprintAssignable))
            {
                continue;
            }
            if (NamesHiddenState(Property->GetName()) || CarriesHiddenStruct(Property))
            {
                AddError(FString::Printf(TEXT("%s.%s exposes bond, health or stamina to Blueprint (D-CH-10)."),
                    *Type->GetName(), *Property->GetName()));
            }
        }
    };
    for (TObjectIterator<UScriptStruct> It; It; ++It)
    {
        if (IsInModule(*It))
        {
            ScanProperties(*It);
            ++TypesScanned;
        }
    }
    for (TObjectIterator<UClass> It; It; ++It)
    {
        if (IsInModule(*It))
        {
            ScanProperties(*It);
            ++TypesScanned;
        }
    }

    // No Blueprint function, event or delegate is named for hidden state or passes it.
    const EFunctionFlags Exposed = FUNC_BlueprintCallable | FUNC_BlueprintPure | FUNC_BlueprintEvent | FUNC_Delegate | FUNC_MulticastDelegate;
    for (TObjectIterator<UFunction> It; It; ++It)
    {
        const UFunction* Function = *It;
        if (!IsInModule(Function) || !Function->HasAnyFunctionFlags(Exposed))
        {
            continue;
        }
        ++FunctionsScanned;
        if (NamesHiddenState(Function->GetName()))
        {
            AddError(FString::Printf(TEXT("%s is a Blueprint function named for hidden state (D-CH-10)."), *Function->GetPathName()));
        }
        for (TFieldIterator<FProperty> Param(Function); Param; ++Param)
        {
            if (NamesHiddenState(Param->GetName()) || CarriesHiddenStruct(*Param))
            {
                AddError(FString::Printf(TEXT("%s passes %s to Blueprint (D-CH-10)."), *Function->GetPathName(), *Param->GetName()));
            }
        }
    }

    // The scan is not vacuous: it saw the module, and the hidden state does exist where C++ keeps it.
    TestTrue(TEXT("The scan visited the horse types"), TypesScanned >= 10);
    TestTrue(TEXT("The scan visited Blueprint functions"), FunctionsScanned >= 10);
    const FProperty* Bond = FTNWKHorseCondition::StaticStruct()->FindPropertyByName(TEXT("Bond"));
    if (TestNotNull(TEXT("Bond exists in the record's condition"), Bond))
    {
        TestFalse(TEXT("Bond is not Blueprint-visible"), Bond->HasAnyPropertyFlags(CPF_BlueprintVisible));
    }
    TestNull(TEXT("The appearance scenes and UIs read carries no condition"),
        FTNWKHorseAppearance::StaticStruct()->FindPropertyByName(TEXT("Condition")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKHorseActorIsAViewTest, "TNWK.Horses.ActorIsAView", TNWKHorseNoMeterTests::Flags)

bool FTNWKHorseActorIsAViewTest::RunTest(const FString& Parameters)
{
    // Horse identity and bond live in the world state, never in actors: every state field on the
    // horse and its rider component is Transient, and none is marked for actor serialisation.
    const UClass* Types[] = { ATNWKHorse::StaticClass(), UTNWKHorseRiderComponent::StaticClass() };
    for (const UClass* Type : Types)
    {
        for (TFieldIterator<FProperty> It(Type, EFieldIteratorFlags::ExcludeSuper); It; ++It)
        {
            const FProperty* Property = *It;
            TestFalse(FString::Printf(TEXT("%s.%s is not SaveGame"), *Type->GetName(), *Property->GetName()),
                Property->HasAnyPropertyFlags(CPF_SaveGame));
            const bool bDesignData = Property->HasAnyPropertyFlags(CPF_Edit | CPF_BlueprintAssignable | CPF_InstancedReference)
                || CastField<FObjectPropertyBase>(Property) != nullptr;
            if (!bDesignData)
            {
                TestTrue(FString::Printf(TEXT("%s.%s is Transient"), *Type->GetName(), *Property->GetName()),
                    Property->HasAnyPropertyFlags(CPF_Transient));
            }
        }
    }
    return true;
}
#endif
