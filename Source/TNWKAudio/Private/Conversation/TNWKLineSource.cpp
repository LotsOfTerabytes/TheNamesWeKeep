// The Names We Keep: unofficial fan concept.
#include "Conversation/TNWKLineSource.h"

void FTNWKLineTable::Reserve(int32 Count)
{
    Lines.Reserve(Count);
}

void FTNWKLineTable::Add(const FTNWKLineRecord& Line)
{
    if (!Line.LineId.IsNone())
    {
        Lines.Add(Line.LineId, Line);
    }
}

void FTNWKLineTable::Remove(FName LineId)
{
    Lines.Remove(LineId);
}

void FTNWKLineTable::Reset()
{
    Lines.Reset();
}

const FTNWKLineRecord* FTNWKLineTable::FindLine(FName LineId) const
{
    return Lines.Find(LineId);
}
