// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01).

#include "Script/TNWKStoryMissionRuntime.h"
#include "WorldState/StoryJournalState.h"

namespace
{
	const FName RefusedCode(TEXT("refused"));

	FTNWKRuntimeResult ToResult(const FStoryCallResult& Call)
	{
		return Call.bOk ? FTNWKRuntimeResult::Ok() : FTNWKRuntimeResult::Error(RefusedCode, Call.Error);
	}

	FStoryCoreValue ToCoreValue(const FTNWKChoiceValue& Value)
	{
		switch (Value.Type)
		{
		case ETNWKChoiceValueType::Bool: return FStoryCoreValue::MakeBool(Value.bBool);
		case ETNWKChoiceValueType::List: return FStoryCoreValue::MakeList(Value.List);
		default: return FStoryCoreValue::MakeString(Value.String);
		}
	}
}

FTNWKStoryMissionRuntime::FTNWKStoryMissionRuntime(FStoryJournalState& InState)
	: State(InState)
{
}

FStoryCallResult FTNWKStoryMissionRuntime::Write(TFunctionRef<FStoryCallResult(FStoryWorld&)> Call)
{
	ensureMsgf(FTNWKMissionWriteScope::IsActive(), TEXT("Story write outside the mission director (D-WS-02)."));
	FStoryCallResult Result;
	State.Mutate([&Result, &Call](FStoryWorld& World) { Result = Call(World); });
	return Result;
}

FTNWKRuntimeResult FTNWKStoryMissionRuntime::StartMission(FName MissionId)
{
	return ToResult(Write([MissionId](FStoryWorld& World) { return World.StartMission(MissionId); }));
}

FTNWKRuntimeResult FTNWKStoryMissionRuntime::ReachStage(FName StageId)
{
	return ToResult(Write([StageId](FStoryWorld& World) { return World.ReachStage(StageId); }));
}

FTNWKRuntimeResult FTNWKStoryMissionRuntime::Choose(FName Flag, const FTNWKChoiceValue& Value)
{
	return ToResult(Write([Flag, &Value](FStoryWorld& World) { return World.Choose(Flag, ToCoreValue(Value)); }));
}

FTNWKRuntimeResult FTNWKStoryMissionRuntime::ChooseApproach(FName ApproachId)
{
	return ToResult(Write([ApproachId](FStoryWorld& World) { return World.ChooseApproach(ApproachId); }));
}

FTNWKRuntimeResult FTNWKStoryMissionRuntime::CompleteMission()
{
	return ToResult(Write([](FStoryWorld& World) { return World.CompleteMission(); }));
}

FTNWKRestartResult FTNWKStoryMissionRuntime::FailMission(FName Reason)
{
	const FStoryCallResult Call = Write([Reason](FStoryWorld& World) { return World.FailMission(Reason.ToString()); });
	FTNWKRestartResult Out;
	Out.Result = ToResult(Call);
	Out.Mission = Call.Mission;
	Out.RestartStage = Call.RestartStage;
	return Out;
}

FTNWKRuntimeResult FTNWKStoryMissionRuntime::AbandonMission()
{
	return ToResult(Write([](FStoryWorld& World) { return World.AbandonMission(); }));
}

FTNWKConductResult FTNWKStoryMissionRuntime::RecordConduct(const FTNWKConductReport& Report)
{
	FStoryConductInput Input;
	Input.Act = Report.Act;
	Input.VictimId = Report.VictimId;
	Input.VictimClass = Report.VictimClass;
	Input.Zone = Report.Zone;
	Input.Witnesses = Report.Witnesses;
	Input.Identified = Report.Identified;
	const FStoryCallResult Call = Write([&Input](FStoryWorld& World) { return World.RecordConduct(Input); });

	FTNWKConductResult Out;
	Out.Result = ToResult(Call);
	Out.bFail = Call.bConductFail;
	Out.Restart = Call.Restart;
	Out.ConductId = Call.ConductId.IsNone() ? FString() : Call.ConductId.ToString();
	Out.Severity = Call.Assess.Severity;
	return Out;
}
