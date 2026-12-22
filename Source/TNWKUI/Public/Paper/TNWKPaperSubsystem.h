// The Names We Keep: unofficial fan concept. Opens and closes the paper (US-UI-03): the notebook or ledger, the survey map,
// the fund book, documents and the slate. One call to open, one struct to fill, one callback when it is put away.
//
//   Paper->GetMap().Frames.Add(...);                      // once per level: where the world lies on the sheet
//   Paper->Tick a few times a second: UpdatePlayer(Location, Yaw);
//   Paper->Open(Story, ETNWKPaperTab::Map, FSimpleDelegate::CreateLambda([]() { unpause }));

#pragma once

#include "CoreMinimal.h"
#include "Paper/TNWKNotebook.h"
#include "Paper/TNWKSurveyMap.h"
#include "TNWKGameInstanceSubsystem.h"
#include "TNWKPaperSubsystem.generated.h"

class FTNWKScreenHost;
struct FTNWKCoverVisuals;
enum class ETNWKTextSize : uint8;

enum class ETNWKPaperTab : uint8
{
    Notebook,
    Map,
    FundBook,
    Documents,
    Count
};

DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnPlaceReached, const FTNWKMapPlace& /*Place*/);
DECLARE_DELEGATE_OneParam(FTNWKOnReadAloud, FName /*Document*/);

UCLASS()
class TNWKUI_API UTNWKPaperSubsystem final : public UTNWKGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    /** Over the cover screens and subtitles, with the menus. */
    static constexpr int32 PaperZOrder = 1100;

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    /** Opens the paper at a tab, replacing any paper already open. The caller pauses play and unpauses in OnClosed. */
    void Open(const FTNWKPaperStory& Story, ETNWKPaperTab Tab, FSimpleDelegate OnClosed);
    /** One document on its own, such as Meridian's notice in P02. False for an unknown document. */
    bool OpenDocument(FName Document, FSimpleDelegate OnClosed);
    /** "Read the slate": the counts, close up. False when nothing is chalked on it. */
    bool OpenSlate(const FTNWKSlateCounts& Counts, FSimpleDelegate OnClosed);
    /** Puts the paper away and calls OnClosed. */
    void Close();
    bool IsOpen() const;

    /** The map for this playthrough: frames, marks and pin. */
    FTNWKSurveyMapModel& GetMap() { return *Map; }
    const FTNWKSurveyMapModel& GetMap() const { return *Map; }

    /** Moves the player on the map. Call a few times a second in play; it is cheap and does nothing off the sheet. */
    void UpdatePlayer(const FVector& WorldLocation, float WorldYaw);

    /** A place reached for the first time. The prompt subsystem's Notify can say so. */
    FTNWKOnPlaceReached OnPlaceReached;
    /** Bound: documents offer "Read aloud". Unbound: they don't. */
    FTNWKOnReadAloud OnReadAloud;
    /** The pin moved or a place was marked: time to keep GetMap().GetMarks() with the save. */
    FSimpleMulticastDelegate OnMarksChanged;

    void SetTextSize(ETNWKTextSize Size);
    /** The keys that open the map and the notebook in play: the same ones put them away. */
    void SetPageKeys(const TArray<FKey>& ForMap, const TArray<FKey>& ForNotebook);
    /** Call every frame while open, paused or not. */
    void KeepFocus() const;

private:
    void Show(const TSharedRef<class SWidget>& Widget, FSimpleDelegate OnClosed);

    TSharedPtr<FTNWKCoverVisuals> Visuals;
    TSharedPtr<FTNWKSurveyMapModel> Map;
    TSharedPtr<FTNWKScreenHost> Host;
    FSimpleDelegate Closed;
    TArray<FKey> MapKeys = { EKeys::M };
    TArray<FKey> NotebookKeys = { EKeys::J, EKeys::Gamepad_Special_Left };
};
