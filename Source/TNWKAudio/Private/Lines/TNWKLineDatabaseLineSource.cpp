// The Names We Keep: unofficial fan concept. Line database seen through the director's line source (US-AUD-02/03).
#include "Lines/TNWKLineDatabaseLineSource.h"

#include "Lines/TNWKLineDatabase.h"
#include "Lines/TNWKLineDbTypes.h"
#include "Lines/TNWKLineHash.h"
#include "Lines/TNWKLineStoryView.h"

namespace TNWKLineSourcePrivate
{
    ETNWKLineDelivery ToDirectorDelivery(ETNWKScriptDelivery Delivery)
    {
        switch (Delivery)
        {
        case ETNWKScriptDelivery::Whispered: return ETNWKLineDelivery::Whispered;
        case ETNWKScriptDelivery::Muttered: return ETNWKLineDelivery::Muttered;
        case ETNWKScriptDelivery::Shouted: return ETNWKLineDelivery::Shouted;
        case ETNWKScriptDelivery::CalledOut: return ETNWKLineDelivery::CalledOut;
        case ETNWKScriptDelivery::ReadAloud: return ETNWKLineDelivery::ReadAloud;
        case ETNWKScriptDelivery::Sung: return ETNWKLineDelivery::Sung;
        case ETNWKScriptDelivery::Spoken:
        default: return ETNWKLineDelivery::Spoken;
        }
    }
}

FTNWKLineDatabaseLineSource::FTNWKLineDatabaseLineSource(const UTNWKLineDatabase* InDatabase, const ITNWKLineStoryView* InStory)
    : Database(InDatabase)
    , Story(InStory)
{
}

FTNWKLineDatabaseLineSource::~FTNWKLineDatabaseLineSource() = default;

void FTNWKLineDatabaseLineSource::SetStoryView(const ITNWKLineStoryView* InStory)
{
    Story = InStory;
}

void FTNWKLineDatabaseLineSource::ResetCache()
{
    Cache.Reset();
}

const FTNWKLineRecord* FTNWKLineDatabaseLineSource::FindLine(FName LineId) const
{
    const UTNWKLineDatabase* Db = Database.Get();
    if (Db == nullptr)
    {
        Cache.Reset();
        return nullptr;
    }
    if (Db->GetContentSerial() != CachedSerial)
    {
        Cache.Reset();
        CachedSerial = Db->GetContentSerial();
    }

    // Unavailable lines (condition false, failed, or no condition source) are not served, so the director skips them.
    const FTNWKLineDbRecord* Source = Db->ResolveAvailableLine(TNWKLineHash::Hash(LineId), Story);
    if (Source == nullptr)
    {
        return nullptr;
    }
    if (const TUniquePtr<FTNWKLineRecord>* Cached = Cache.Find(Source->IdHash))
    {
        return Cached->Get();
    }

    TUniquePtr<FTNWKLineRecord> Converted = MakeUnique<FTNWKLineRecord>();
    ConvertRecord(*Source, *Converted);
    const FTNWKLineRecord* Result = Converted.Get();
    Cache.Add(Source->IdHash, MoveTemp(Converted));
    return Result;
}

void FTNWKLineDatabaseLineSource::ConvertRecord(const FTNWKLineDbRecord& Source, FTNWKLineRecord& OutRecord)
{
    OutRecord = FTNWKLineRecord();
    OutRecord.LineId = Source.LineId;
    OutRecord.Speaker = Source.Speaker;
    OutRecord.TextKey = Source.TextKey.IsNone() ? Source.LineId : Source.TextKey;
    // Prototype text; localised text resolves from TextKey once the gather lands.
    OutRecord.Text = FText::FromString(Source.SourceText);
    OutRecord.Delivery = TNWKLineSourcePrivate::ToDirectorDelivery(Source.Delivery);
    OutRecord.Condition = Source.ConditionId;
}
