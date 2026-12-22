// The Names We Keep: unofficial fan concept. Line database seen through the director's line source (US-AUD-02/03).
#include "Lines/TNWKLineDatabaseLineSource.h"

#include "Lines/TNWKLineDatabase.h"
#include "Lines/TNWKLineDbTypes.h"
#include "Lines/TNWKLineHash.h"
#include "Lines/TNWKLineStoryView.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"

namespace
{
    constexpr float SilentLineCharsPerSecond = 15.f;
    constexpr float SilentLineLeadSeconds = 0.5f;
    constexpr float SilentLineMinSeconds = 1.5f;
    /** The breath before the next speaker. */
    constexpr float VoiceTailSeconds = 0.12f;
}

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

    // A scratch voice, where one has been made (tools/generate-voices.js, then -run=TNWKImportVoices). Its length is the line's.
    const int32 Length = Source.SourceText.Len();
    const FString Voice = FString::Printf(TEXT("/Game/Audio/Voice/TEMP_%s"), *Source.LineId.ToString().ToLower());
    if (FPackageName::DoesPackageExist(Voice))
    {
        OutRecord.Sound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(Voice + TEXT(".") + FPackageName::GetShortName(Voice)));
        if (const USoundBase* Spoken = OutRecord.Sound.LoadSynchronous())
        {
            OutRecord.DurationSeconds = Spoken->GetDuration() + VoiceTailSeconds;
            for (const uint16 Mark : Source.PhraseMarks)
            {
                OutRecord.PhraseMarks.Add(OutRecord.DurationSeconds * FMath::Min<int32>(Mark, Length) / FMath::Max(1, Length));
            }
            return;
        }
        OutRecord.Sound.Reset();
    }

    // No audio. Give it a reading-time length (the subtitles' 15 characters a second), or the voice
    // backend would end every line the moment it starts. Phrase marks move from text offsets to seconds with it.
    if (Length > 0)
    {
        OutRecord.DurationSeconds = FMath::Max(SilentLineMinSeconds, SilentLineLeadSeconds + Length / SilentLineCharsPerSecond);
        for (const uint16 Mark : Source.PhraseMarks)
        {
            OutRecord.PhraseMarks.Add(OutRecord.DurationSeconds * FMath::Min<int32>(Mark, Length) / Length);
        }
    }
}
