// The Names We Keep: unofficial fan concept. Mission scripting toolkit tests (US-GPL-01).
// Fakes for the director's services. FFakeStory follows world-state/src/world.js for the calls the director
// makes: start (with arc expiry and the missionStart checkpoint), stage, choose, approach, complete,
// fail (truncate to the latest checkpoint), abandon and conduct (protected victims fail, nothing recorded).

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Script/TNWKMissionServices.h"
#include "Script/TNWKMissionTypes.h"

namespace TNWKMissionTests
{
	struct FFakeEvent
	{
		FString Type;
		FName Mission;
		FName Stage;
		bool bCheckpoint = false;
		FName Flag;
		FTNWKChoiceValue Value;
		FName Arc;
	};

	class FFakeStory final : public ITNWKMissionRuntime, public ITNWKMissionStoryReader
	{
	public:
		TMap<FName, FTNWKMissionRecordView> Records;
		/** Arcs that expire when the keyed mission starts. */
		TMap<FName, TArray<FTNWKExpiringArcView>> ArcsBefore;
		/** Condition JSON that currently holds, and JSON that fails to compile. */
		TSet<FString> TrueConditions;
		TSet<FString> BadConditions;
		/** Every compiled condition, by ID; and how many compile calls were made. */
		mutable TArray<FString> Compiled;
		mutable int32 CompileCalls = 0;
		mutable int32 EvaluateCalls = 0;
		TArray<FFakeEvent> Journal;
		TArray<FString> Calls;
		TArray<FName> FailReasons;
		int32 Writes = 0;
		int32 UnguardedWrites = 0;

		void AddRecord(const FTNWKMissionRecordView& Record) { Records.Add(Record.Id, Record); }

		/** Test setup only: a mission completed before the test began. Not a write. */
		void SeedComplete(FName MissionId)
		{
			FFakeEvent& E = Journal.AddDefaulted_GetRef();
			E.Type = TEXT("MissionCompleted");
			E.Mission = MissionId;
		}

		FName Active() const
		{
			FName Result;
			for (const FFakeEvent& E : Journal)
			{
				if (E.Type == TEXT("MissionStarted"))
				{
					Result = E.Mission;
				}
				else if (E.Type == TEXT("MissionCompleted") && E.Mission == Result)
				{
					Result = NAME_None;
				}
			}
			return Result;
		}

		bool IsComplete(FName MissionId) const
		{
			return Journal.ContainsByPredicate([MissionId](const FFakeEvent& E) { return E.Type == TEXT("MissionCompleted") && E.Mission == MissionId; });
		}

		const FFakeEvent* FindFlag(FName Flag) const
		{
			return Journal.FindByPredicate([Flag](const FFakeEvent& E) { return E.Type == TEXT("ChoiceMade") && E.Flag == Flag; });
		}

		TArray<FName> StagesOf(FName MissionId) const
		{
			TArray<FName> Out;
			for (const FFakeEvent& E : Journal)
			{
				if (E.Type == TEXT("StageReached") && E.Mission == MissionId)
				{
					Out.Add(E.Stage);
				}
			}
			return Out;
		}

		int32 CountType(const TCHAR* Type) const
		{
			int32 N = 0;
			for (const FFakeEvent& E : Journal)
			{
				N += E.Type == Type ? 1 : 0;
			}
			return N;
		}

		// ---- ITNWKMissionRuntime ----

		virtual FTNWKRuntimeResult StartMission(FName MissionId) override
		{
			Note(TEXT("StartMission"));
			const TArray<FString> Why = WhyNotStart(MissionId);
			if (Why.Num() > 0)
			{
				return FTNWKRuntimeResult::Error(TEXT("CannotStart"), FString::Join(Why, TEXT("; ")));
			}
			for (const FTNWKExpiringArcView& Arc : GetExpiringArcs(MissionId))
			{
				FFakeEvent& E = Journal.AddDefaulted_GetRef();
				E.Type = TEXT("ArcExpired");
				E.Arc = Arc.ArcId;
			}
			FFakeEvent& Started = Journal.AddDefaulted_GetRef();
			Started.Type = TEXT("MissionStarted");
			Started.Mission = MissionId;
			FFakeEvent& Stage = Journal.AddDefaulted_GetRef();
			Stage.Type = TEXT("StageReached");
			Stage.Mission = MissionId;
			Stage.Stage = TNWKMissionNames::MissionStart;
			Stage.bCheckpoint = true;
			return FTNWKRuntimeResult::Ok();
		}

		virtual FTNWKRuntimeResult ReachStage(FName StageId) override
		{
			Note(TEXT("ReachStage"));
			const FName Mission = Active();
			if (Mission.IsNone())
			{
				return FTNWKRuntimeResult::Error(TEXT("NoMission"), TEXT("no mission is running"));
			}
			const FTNWKMissionRecordView& Record = Records[Mission];
			const int32 Index = Record.FindStageIndex(StageId);
			if (Index == INDEX_NONE)
			{
				return FTNWKRuntimeResult::Error(TEXT("UnknownStage"), FString::Printf(TEXT("%s has no stage '%s'"), *Mission.ToString(), *StageId.ToString()));
			}
			FFakeEvent& E = Journal.AddDefaulted_GetRef();
			E.Type = TEXT("StageReached");
			E.Mission = Mission;
			E.Stage = StageId;
			E.bCheckpoint = Record.Stages[Index].bCheckpoint;
			return FTNWKRuntimeResult::Ok();
		}

		virtual FTNWKRuntimeResult Choose(FName Flag, const FTNWKChoiceValue& Value) override
		{
			Note(TEXT("Choose"));
			return ChooseImpl(Flag, Value);
		}

		virtual FTNWKRuntimeResult ChooseApproach(FName ApproachId) override
		{
			Note(TEXT("ChooseApproach"));
			const FName Mission = Active();
			if (Mission.IsNone() || !Records[Mission].HasApproach(ApproachId))
			{
				return FTNWKRuntimeResult::Error(TEXT("NotAnOption"), TEXT("not an approach of the running mission"));
			}
			return ChooseImpl(FName(*TNWKMissionNames::ApproachFlag(Mission)), FTNWKChoiceValue::MakeString(ApproachId.ToString()));
		}

		virtual FTNWKRuntimeResult CompleteMission() override
		{
			Note(TEXT("CompleteMission"));
			const FName Mission = Active();
			if (Mission.IsNone())
			{
				return FTNWKRuntimeResult::Error(TEXT("NoMission"), TEXT("no mission is running"));
			}
			for (const FTNWKMissionChoiceRecord& Choice : Records[Mission].Choices)
			{
				if (FindFlag(Choice.Flag) == nullptr)
				{
					return FTNWKRuntimeResult::Error(TEXT("ChoiceMissing"), FString::Printf(TEXT("%s cannot complete before %s"), *Mission.ToString(), *Choice.Flag.ToString()));
				}
			}
			FFakeEvent& E = Journal.AddDefaulted_GetRef();
			E.Type = TEXT("MissionCompleted");
			E.Mission = Mission;
			return FTNWKRuntimeResult::Ok();
		}

		virtual FTNWKRestartResult FailMission(FName Reason) override
		{
			Note(TEXT("FailMission"));
			FailReasons.Add(Reason);
			FTNWKRestartResult Out;
			const FName Mission = Active();
			if (Mission.IsNone() || !Records[Mission].HasFailureCondition(Reason))
			{
				Out.Result = FTNWKRuntimeResult::Error(TEXT("BadReason"), TEXT("not a failure condition of the running mission"));
				return Out;
			}
			return Truncate(Mission);
		}

		virtual FTNWKRestartResult ReturnToCheckpoint() override
		{
			Note(TEXT("ReturnToCheckpoint"));
			return Truncate(Active());
		}

		FTNWKRestartResult Truncate(FName Mission)
		{
			FTNWKRestartResult Out;
			for (int32 i = Journal.Num() - 1; i >= 0; --i)
			{
				const FFakeEvent& E = Journal[i];
				if (E.Type == TEXT("StageReached") && E.Mission == Mission && E.bCheckpoint)
				{
					Out.Mission = Mission;
					Out.RestartStage = E.Stage;
					Journal.SetNum(i + 1);
					Out.Result = FTNWKRuntimeResult::Ok();
					return Out;
				}
			}
			Out.Result = FTNWKRuntimeResult::Error(TEXT("NoCheckpoint"), TEXT("no mission checkpoint to restart from"));
			return Out;
		}

		virtual FTNWKRuntimeResult AbandonMission() override
		{
			Note(TEXT("AbandonMission"));
			const FName Mission = Active();
			if (Mission.IsNone() || Records[Mission].bRequired)
			{
				return FTNWKRuntimeResult::Error(TEXT("CannotAbandon"), TEXT("required or not running"));
			}
			for (int32 i = Journal.Num() - 1; i >= 0; --i)
			{
				if (Journal[i].Type == TEXT("MissionStarted") && Journal[i].Mission == Mission)
				{
					Journal.SetNum(i);
					return FTNWKRuntimeResult::Ok();
				}
			}
			return FTNWKRuntimeResult::Error(TEXT("NoStart"), TEXT("no start recorded"));
		}

		virtual FTNWKConductResult RecordConduct(const FTNWKConductReport& Report) override
		{
			Note(TEXT("RecordConduct"));
			FTNWKConductResult Out;
			Out.Result = FTNWKRuntimeResult::Ok();
			static const FName Protected[] = { FName(TEXT("player")), FName(TEXT("principal")), FName(TEXT("resident")) };
			for (const FName& Class : Protected)
			{
				if (Report.VictimClass == Class)
				{
					Out.bFail = true;
					Out.Restart = Active().IsNone() ? FName(TEXT("lastSafe")) : FName(TEXT("checkpoint"));
					return Out;
				}
			}
			FFakeEvent& E = Journal.AddDefaulted_GetRef();
			E.Type = TEXT("ConductRecorded");
			E.Mission = Active();
			Out.ConductId = FString::Printf(TEXT("cd%d"), Journal.Num());
			return Out;
		}

		// ---- ITNWKMissionStoryReader ----

		virtual bool GetMissionRecord(FName MissionId, FTNWKMissionRecordView& OutRecord) const override
		{
			const FTNWKMissionRecordView* Found = Records.Find(MissionId);
			if (Found == nullptr)
			{
				return false;
			}
			OutRecord = *Found;
			return true;
		}

		virtual bool GetMissionState(FName MissionId, FTNWKMissionStateView& OutState) const override
		{
			if (!Records.Contains(MissionId))
			{
				return false;
			}
			OutState = FTNWKMissionStateView();
			OutState.Mission = MissionId;
			const FName Running = Active();
			if (IsComplete(MissionId))
			{
				OutState.Status = ETNWKMissionStatus::Complete;
			}
			else if (Running == MissionId)
			{
				OutState.Status = ETNWKMissionStatus::Active;
				for (const FFakeEvent& E : Journal)
				{
					if (E.Type == TEXT("StageReached") && E.Mission == MissionId)
					{
						OutState.Stage = E.Stage;
					}
				}
			}
			else
			{
				OutState.Status = ETNWKMissionStatus::Available;
			}
			for (const FFakeEvent& E : Journal)
			{
				if (E.Type == TEXT("ChoiceMade") && E.Mission == MissionId)
				{
					OutState.Outcomes.Emplace(E.Flag, E.Value);
				}
			}
			return true;
		}

		virtual TArray<FString> WhyNotStart(FName MissionId) const override
		{
			TArray<FString> Why;
			const FTNWKMissionRecordView* Record = Records.Find(MissionId);
			if (Record == nullptr)
			{
				Why.Add(FString::Printf(TEXT("unknown mission '%s'"), *MissionId.ToString()));
				return Why;
			}
			if (IsComplete(MissionId))
			{
				Why.Add(TEXT("already complete"));
			}
			const FName Running = Active();
			if (!Running.IsNone())
			{
				Why.Add(FString::Printf(TEXT("%s is still running"), *Running.ToString()));
			}
			for (const FName& Prerequisite : Record->Prerequisites)
			{
				if (!IsComplete(Prerequisite))
				{
					Why.Add(FString::Printf(TEXT("needs %s first"), *Prerequisite.ToString()));
				}
			}
			return Why;
		}

		virtual TArray<FTNWKExpiringArcView> GetExpiringArcs(FName BeforeMission) const override
		{
			TArray<FTNWKExpiringArcView> Out;
			if (const TArray<FTNWKExpiringArcView>* Arcs = ArcsBefore.Find(BeforeMission))
			{
				for (const FTNWKExpiringArcView& Arc : *Arcs)
				{
					const bool bExpired = Journal.ContainsByPredicate([&Arc](const FFakeEvent& E) { return E.Type == TEXT("ArcExpired") && E.Arc == Arc.ArcId; });
					if (!bExpired)
					{
						Out.Add(Arc);
					}
				}
			}
			return Out;
		}

		virtual FTNWKConditionId CompileCondition(const FString& ConditionJson, FString* OutError) const override
		{
			++CompileCalls;
			FTNWKConditionId Id;
			if (ConditionJson.IsEmpty() || BadConditions.Contains(ConditionJson))
			{
				if (OutError != nullptr)
				{
					*OutError = FString::Printf(TEXT("unknown name in %s"), *ConditionJson);
				}
				return Id;
			}
			// The same text compiles to the same handle, as IStoryState promises.
			Id.Index = Compiled.AddUnique(ConditionJson);
			return Id;
		}

		virtual bool EvaluateCondition(FTNWKConditionId Condition) const override
		{
			++EvaluateCalls;
			return Condition.IsValid() && Compiled.IsValidIndex(Condition.Index) && TrueConditions.Contains(Compiled[Condition.Index]);
		}

	private:
		void Note(const TCHAR* Call)
		{
			++Writes;
			if (!FTNWKMissionWriteScope::IsActive())
			{
				++UnguardedWrites;
			}
			Calls.Add(Call);
		}

		FTNWKRuntimeResult ChooseImpl(FName Flag, const FTNWKChoiceValue& Value)
		{
			const FName Mission = Active();
			if (Mission.IsNone())
			{
				return FTNWKRuntimeResult::Error(TEXT("NoMission"), TEXT("no mission is running"));
			}
			const bool bApproach = Flag == FName(*TNWKMissionNames::ApproachFlag(Mission));
			if (!bApproach && Records[Mission].FindChoice(Flag) == nullptr)
			{
				return FTNWKRuntimeResult::Error(TEXT("NotAChoice"), TEXT("not a choice of the running mission"));
			}
			if (FindFlag(Flag) != nullptr)
			{
				return FTNWKRuntimeResult::Error(TEXT("Irreversible"), TEXT("already chosen"));
			}
			FFakeEvent& E = Journal.AddDefaulted_GetRef();
			E.Type = TEXT("ChoiceMade");
			E.Mission = Mission;
			E.Flag = Flag;
			E.Value = Value;
			return FTNWKRuntimeResult::Ok();
		}
	};

	/** A cover that rises at once (or on RaiseNow when deferred) and ends when pending work is done. */
	class FFakeCover final : public ITNWKCoverService
	{
	public:
		bool bDefer = false;
		bool bCovered = false;
		int32 CoversBegun = 0;
		int32 CoversEnded = 0;
		TSet<FName> Pending;
		TArray<FName> Reasons;

		virtual FName BeginCover(FName Reason, TFunction<void()> OnCovered) override
		{
			++CoversBegun;
			Reasons.Add(Reason);
			bCovered = true;
			bEndRequested = false;
			if (bDefer)
			{
				Deferred = MoveTemp(OnCovered);
			}
			else if (OnCovered)
			{
				OnCovered();
			}
			return FName(*FString::Printf(TEXT("Cover.%d"), CoversBegun));
		}

		void RaiseNow()
		{
			TFunction<void()> Callback = MoveTemp(Deferred);
			Deferred = nullptr;
			if (Callback)
			{
				Callback();
			}
		}

		virtual bool IsCovered() const override { return bCovered; }
		virtual void AddPendingWork(FName WorkToken) override { Pending.Add(WorkToken); }

		virtual void CompleteWork(FName WorkToken) override
		{
			Pending.Remove(WorkToken);
			if (bEndRequested && Pending.Num() == 0)
			{
				End();
			}
		}

		virtual void EndCoverWhenReady(FName CoverToken) override
		{
			if (Pending.Num() == 0)
			{
				End();
			}
			else
			{
				bEndRequested = true;
			}
		}

	private:
		void End()
		{
			bCovered = false;
			bEndRequested = false;
			++CoversEnded;
		}

		bool bEndRequested = false;
		TFunction<void()> Deferred;
	};

	class FFakeWorld final : public ITNWKMissionWorldBridge
	{
	public:
		TSharedPtr<FFakeCover> Cover;
		TArray<FString> Log;
		TArray<FTNWKRestoreRequest> Restores;
		int32 RestoresInView = 0;
		int32 SetsActivatedInView = 0;
		int32 Spawns = 0;
		int32 Releases = 0;
		float ClockHour = 12.f;
		bool bClockLocked = false;

		virtual void ActivateMissionSet(FName SetId, TFunction<void()> OnDone) override
		{
			Log.Add(FString::Printf(TEXT("ActivateSet %s"), *SetId.ToString()));
			SetsActivatedInView += (Cover.IsValid() && !Cover->IsCovered()) ? 1 : 0;
			if (OnDone)
			{
				OnDone();
			}
		}

		virtual void ReleaseMissionSet(FName SetId) override { Log.Add(FString::Printf(TEXT("ReleaseSet %s"), *SetId.ToString())); }
		virtual void SpawnEncounter(const UTNWKEncounterAsset*, FName, FName StageId) override { ++Spawns; Log.Add(FString::Printf(TEXT("Spawn at %s"), *StageId.ToString())); }
		virtual void ReleaseEncounter(const UTNWKEncounterAsset*) override { ++Releases; Log.Add(TEXT("Release")); }
		virtual void CaptureSnapshot(FName, FName StageId, const TArray<FName>&) override { Log.Add(FString::Printf(TEXT("Snapshot %s"), *StageId.ToString())); }

		virtual void RestoreCheckpoint(const FTNWKRestoreRequest& Request, TFunction<void()> OnDone) override
		{
			Restores.Add(Request);
			RestoresInView += (Cover.IsValid() && !Cover->IsCovered()) ? 1 : 0;
			if (OnDone)
			{
				OnDone();
			}
		}

		virtual void LockClock(float Hour) override { bClockLocked = true; ClockHour = Hour; }
		virtual void UnlockClock() override { bClockLocked = false; }
		virtual float GetClockHour() const override { return ClockHour; }
	};
}

#endif // WITH_DEV_AUTOMATION_TESTS
