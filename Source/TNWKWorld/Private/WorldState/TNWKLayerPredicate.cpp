#include "WorldState/TNWKLayerPredicate.h"

bool FTNWKStaticLayerPredicateContext::TryGetFlag(FName Flag, FName& OutValue) const
{
    if (const FName* Found = Flags.Find(Flag))
    {
        OutValue = *Found;
        return true;
    }
    return false;
}

bool FTNWKStaticLayerPredicateContext::TryGetFact(FName Fact, FName& OutValue) const
{
    if (const FName* Found = Facts.Find(Fact))
    {
        OutValue = *Found;
        return true;
    }
    return false;
}

bool FTNWKLayerPredicateTerm::Evaluate(const ITNWKLayerPredicateContext& Story) const
{
    FName Current;
    switch (Op)
    {
    case ETNWKLayerPredicateOp::FlagEquals:
        return Story.TryGetFlag(Key, Current) && Current == Value;
    case ETNWKLayerPredicateOp::FlagNotEquals:
        return !(Story.TryGetFlag(Key, Current) && Current == Value);
    case ETNWKLayerPredicateOp::FactIs:
        return Story.TryGetFact(Key, Current) && (Value.IsNone() || Current == Value);
    case ETNWKLayerPredicateOp::FactIsNot:
        return !(Story.TryGetFact(Key, Current) && (Value.IsNone() || Current == Value));
    default:
        checkNoEntry();
        return false;
    }
}

FString FTNWKLayerPredicateTerm::Describe() const
{
    switch (Op)
    {
    case ETNWKLayerPredicateOp::FlagEquals:
        return FString::Printf(TEXT("%s = %s"), *Key.ToString(), *Value.ToString());
    case ETNWKLayerPredicateOp::FlagNotEquals:
        return FString::Printf(TEXT("%s != %s"), *Key.ToString(), *Value.ToString());
    case ETNWKLayerPredicateOp::FactIs:
        return Value.IsNone()
            ? FString::Printf(TEXT("fact %s"), *Key.ToString())
            : FString::Printf(TEXT("fact %s = %s"), *Key.ToString(), *Value.ToString());
    case ETNWKLayerPredicateOp::FactIsNot:
        return Value.IsNone()
            ? FString::Printf(TEXT("not fact %s"), *Key.ToString())
            : FString::Printf(TEXT("not fact %s = %s"), *Key.ToString(), *Value.ToString());
    default:
        return TEXT("<unknown term>");
    }
}

bool FTNWKLayerPredicate::Evaluate(const ITNWKLayerPredicateContext& Story) const
{
    for (const FTNWKLayerPredicateTerm& Term : AllOf)
    {
        if (!Term.Evaluate(Story))
        {
            return false;
        }
    }
    return true;
}

FString FTNWKLayerPredicate::Describe() const
{
    if (AllOf.IsEmpty())
    {
        return TEXT("always");
    }
    FString Text;
    for (int32 Index = 0; Index < AllOf.Num(); ++Index)
    {
        if (Index > 0)
        {
            Text += TEXT(" and ");
        }
        Text += AllOf[Index].Describe();
    }
    return Text;
}
