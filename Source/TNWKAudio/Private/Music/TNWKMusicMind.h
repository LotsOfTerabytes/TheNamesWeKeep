// The Names We Keep: unofficial fan concept. Decides what the score should be doing (US-AUD-05). No world, no audio
// device and no engine objects, so the tests can run an hour of riding in a moment.
#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Music/TNWKMusicTypes.h"
#include "Music/TNWKScorePlayer.h"

class FTNWKMusicMind
{
public:
    explicit FTNWKMusicMind(int32 Seed = 1903);

    /** The state for a moment in the game. The same context always gives the same answer. Rows win over the built-in ones. */
    static ETNWKMusicState Resolve(const FTNWKMusicContext& Context, TConstArrayView<FTNWKMissionMusicRow> Rows = TConstArrayView<FTNWKMissionMusicRow>());

    /** The piece and parts for a state. Pace is 0 walk, 1 trot, 2 canter and up. */
    static void Cue(ETNWKMusicState State, const FTNWKMusicContext& Context, int32 Pace, TNWKScore::EPiece& OutPiece, uint8& OutStems);

    /** The authored states in code, for lint and tests. */
    static TConstArrayView<FTNWKMissionMusicRow> BuiltInRows();

    void SetRows(const TArray<FTNWKMissionMusicRow>& InRows) { Rows = InRows; }

    /** DuckDb is 0 when nobody is talking. A sung line silences the score while it lasts. */
    void SetSpeech(float DuckDb, bool bHoldsPhrases, bool bSung);
    void SetVolume(float Volume) { Command.Volume = Volume; }
    /** Named reasons to be silent: a scene's `MusicSilence` window. Nests by name. */
    void SetHold(FName Reason, bool bHold);
    /** An authored death (D-CH-13): silent within 2 s, for at least 30 s, and until the story has moved on. */
    void MarkDeath();

    void Tick(float DeltaSeconds, const FTNWKMusicContext& Context);

    const FTNWKScoreCommand& GetCommand() const { return Command; }
    ETNWKMusicState GetState() const { return State; }
    bool IsSounding() const { return bSounding; }
    float GetRestLeft() const { return RestLeft; }
    int32 GetPace() const { return Pace; }

private:
    void Start();
    /** CutSeconds 0 leaves at the bar line. */
    void Leave(float CutSeconds, float Rest);
    float UsualRest();
    void UpdatePace(float DeltaSeconds, const FTNWKMusicContext& Context);

    FRandomStream Random;
    TArray<FTNWKMissionMusicRow> Rows;
    TArray<FName, TInlineAllocator<4>> Holds;
    FTNWKScoreCommand Command;

    ETNWKMusicState State = ETNWKMusicState::Silence;
    ETNWKMusicState Candidate = ETNWKMusicState::Silence;
    float CandidateFor = 0.f;
    TNWKScore::EPiece Piece = TNWKScore::EPiece::None;
    uint8 Stems = 0;

    bool bSounding = false;
    bool bInMission = false;
    float LeftInPiece = 0.f;
    float Heard = 0.f;
    float RestLeft = 6.f;

    int32 Pace = 0;
    float PaceHeldFor = 100.f;

    float SpeechDuck = 0.f;
    bool bSpeechHolds = false;
    bool bSung = false;
    float SinceSpeech = 100.f;

    bool bWasCovered = false;
    ETNWKMusicState StateBeforeCover = ETNWKMusicState::Silence;

    float DeathLeft = 0.f;
    bool bDeath = false;
    bool bDeathStageKnown = false;
    FName DeathMission;
    FName DeathStage;
};
