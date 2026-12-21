// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).
// Port of world-state/test/helpers.js. Keep in step with it: the parity fixture is generated from helpers.js.

#include "WorldState/StoryCampaign.h"

#if !UE_BUILD_SHIPPING

#include "Algo/Sort.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryWorld.h"

namespace StoryCampaignPrivate
{
	static FStoryCoreValue Str(const TCHAR* S) { return FStoryCoreValue::MakeString(S); }

	static const TMap<FName, FStoryCoreValue>& DefaultChoices()
	{
		static const TMap<FName, FStoryCoreValue> Defaults = {
			{ FName(TEXT("c1_01.wage_packets")), Str(TEXT("returned")) },
			{ FName(TEXT("c1_02.wagon_lent")), FStoryCoreValue::MakeBool(true) },
			{ FName(TEXT("c1_02.farewell")), Str(TEXT("honoured")) },
			{ FName(TEXT("c1_03.dane_answer")), Str(TEXT("limited_truth")) },
			{ FName(TEXT("c2_05.manner")), Str(TEXT("plain")) },
			{ FName(TEXT("c3_02.amos_stance")), Str(TEXT("accept_vote")) },
			{ FName(TEXT("c3_03.contribution")), Str(TEXT("returned")) },
			{ FName(TEXT("c3_03.priority")), Str(TEXT("people")) },
			{ FName(TEXT("c4_05.protect")), Str(TEXT("courier")) },
			{ FName(TEXT("c5_01.told_rosa")), Str(TEXT("honest")) },
			{ FName(TEXT("c5_02.cargo")), Str(TEXT("max")) },
			{ FName(TEXT("c6_01.manner")), Str(TEXT("plain")) }
		};
		return Defaults;
	}

	static const TMap<FName, FName>& DefaultApproaches()
	{
		static const TMap<FName, FName> Defaults = {
			{ FName(TEXT("P02")), FName(TEXT("intimidate")) },
			{ FName(TEXT("C1_01")), FName(TEXT("switchback")) },
			{ FName(TEXT("C2_04")), FName(TEXT("social")) },
			{ FName(TEXT("C4_02")), FName(TEXT("quiet")) },
			{ FName(TEXT("E03")), FName(TEXT("persuade")) }
		};
		return Defaults;
	}

	static bool Ok(const FStoryCallResult& R, const FString& What, FString& OutError)
	{
		if (!R.bOk)
		{
			OutError = FString::Printf(TEXT("%s: %s"), *What, *R.Error);
		}
		return R.bOk;
	}
}

TArray<FName> FStoryCampaign::PlayOrder(const FStoryContent& C)
{
	TArray<FName> Topo;
	TSet<FName> Seen;
	TFunction<void(FName)> Visit = [&](FName Id)
	{
		if (Seen.Contains(Id))
		{
			return;
		}
		Seen.Add(Id);
		if (const FStoryMissionDef* M = C.FindMission(Id))
		{
			for (const FName P : M->Prerequisites)
			{
				Visit(P);
			}
		}
		Topo.Add(Id);
	};
	for (const FStoryMissionDef& M : C.Missions)
	{
		if (M.bRequired)
		{
			Visit(M.Id);
		}
	}
	TMap<FName, int32> TopoIndex;
	for (int32 I = 0; I < Topo.Num(); ++I)
	{
		TopoIndex.Add(Topo[I], I);
	}
	TArray<FName> Order = Topo;
	Algo::Sort(Order, [&C, &TopoIndex](FName A, FName B)
	{
		const int32 Ea = C.EarliestStart(A);
		const int32 Eb = C.EarliestStart(B);
		if (Ea != Eb)
		{
			return Ea < Eb;
		}
		return TopoIndex.FindChecked(A) < TopoIndex.FindChecked(B);
	});
	return Order;
}

FStoryCampaignProfile FStoryCampaign::Generous()
{
	FStoryCampaignProfile P;
	P.Name = TEXT("generous");
	for (const TCHAR* Arc : { TEXT("A_ROSA_1"), TEXT("A_ROSA_2"), TEXT("A_PRICE_1"), TEXT("A_PRICE_2"), TEXT("A_TOM_1"), TEXT("A_TOM_2"),
		TEXT("A_SILAS_1"), TEXT("A_SILAS_2"), TEXT("A_BERTHA_1"), TEXT("A_BERTHA_2"), TEXT("A_SUBS_1"), TEXT("A_SUBS_2"),
		TEXT("A_GUARD_1"), TEXT("A_GUARD_2"), TEXT("A_GRAVES_1"), TEXT("A_GRAVES_2") })
	{
		P.Arcs.Add(FName(Arc));
	}
	return P;
}

FStoryCampaignProfile FStoryCampaign::Middling()
{
	FStoryCampaignProfile P;
	P.Name = TEXT("middling");
	P.Arcs = { FName(TEXT("A_SUBS_1")), FName(TEXT("A_SUBS_2")) };
	P.Choices.Add(FName(TEXT("c3_03.contribution")), FStoryCoreValue::MakeString(TEXT("withheld")));
	return P;
}

FStoryCampaignProfile FStoryCampaign::Careless()
{
	using namespace StoryCampaignPrivate;
	FStoryCampaignProfile P;
	P.Name = TEXT("careless");
	P.Choices = {
		{ FName(TEXT("c1_01.wage_packets")), Str(TEXT("kept")) },
		{ FName(TEXT("c1_02.wagon_lent")), FStoryCoreValue::MakeBool(false) },
		{ FName(TEXT("c1_02.farewell")), Str(TEXT("pressured")) },
		{ FName(TEXT("c1_03.dane_answer")), Str(TEXT("lie")) },
		{ FName(TEXT("c2_05.manner")), Str(TEXT("hedging")) },
		{ FName(TEXT("c3_02.amos_stance")), Str(TEXT("take_control")) },
		{ FName(TEXT("c3_03.contribution")), Str(TEXT("withheld")) },
		{ FName(TEXT("c3_03.priority")), Str(TEXT("cargo")) },
		{ FName(TEXT("c4_05.protect")), Str(TEXT("press")) },
		{ FName(TEXT("c5_01.told_rosa")), Str(TEXT("delayed")) },
		{ FName(TEXT("c6_01.manner")), Str(TEXT("excuses")) }
	};
	P.Approaches = {
		{ FName(TEXT("C2_04")), FName(TEXT("burglary")) },
		{ FName(TEXT("C4_02")), FName(TEXT("armed")) },
		{ FName(TEXT("E03")), FName(TEXT("confront")) }
	};
	P.AdvanceDaysBefore.Add(FName(TEXT("C1_04")), 30);
	return P;
}

bool FStoryCampaign::ProfileByName(const FString& Name, FStoryCampaignProfile& Out)
{
	if (Name == TEXT("generous")) { Out = Generous(); return true; }
	if (Name == TEXT("middling")) { Out = Middling(); return true; }
	if (Name == TEXT("careless")) { Out = Careless(); return true; }
	if (Name == TEXT("qa.c4_04.low_fund"))
	{
		Out = Careless();
		Out.Name = Name;
		FStoryFundSpec Supplies;
		Supplies.Kind = FName(TEXT("supplies"));
		Supplies.Amount = -25;
		Out.FundBefore.Add(FName(TEXT("C4_04")), Supplies);
		return true;
	}
	return false;
}

bool FStoryCampaign::PlayOne(FStoryWorld& W, FName MissionId, const FStoryCampaignProfile& Profile, FString& OutError)
{
	using namespace StoryCampaignPrivate;
	const FStoryMissionDef* M = W.Content().FindMission(MissionId);
	if (!M)
	{
		OutError = FString::Printf(TEXT("unknown mission %s"), *MissionId.ToString());
		return false;
	}
	const FString Id = MissionId.ToString();
	if (!Ok(W.StartMission(MissionId), Id + TEXT(" start"), OutError)) { return false; }
	if (!Ok(W.EnterZone(M->Zone), Id + TEXT(" enterZone"), OutError)) { return false; }
	if (M->Approaches.Num() > 0)
	{
		const FName* Override = Profile.Approaches.Find(MissionId);
		const FName* Default = DefaultApproaches().Find(MissionId);
		const FName Approach = Override ? *Override : Default ? *Default : M->Approaches[0].Id;
		if (!Ok(W.ChooseApproach(Approach), Id + TEXT(" approach"), OutError)) { return false; }
	}
	for (const FStoryStage& St : M->Stages)
	{
		if (!Ok(W.ReachStage(St.Id), Id + TEXT(" stage ") + St.Id.ToString(), OutError)) { return false; }
	}
	for (const FStoryChoiceDef& Ch : M->Choices)
	{
		const FStoryCoreValue* Override = Profile.Choices.Find(Ch.Id);
		const FStoryCoreValue* Default = DefaultChoices().Find(Ch.Id);
		FStoryCoreValue V = Override ? *Override : Default ? *Default : FStoryCoreValue();
		if (Ch.bMulti)
		{
			if (!V.IsSet() || (V.Type == EStoryCoreValueType::String && V.String == TEXT("max")))
			{
				// ch.options.slice(0, w.flag(ch.maxFromFlag))
				const FStoryCoreValue Max = W.Flag(Ch.MaxFromFlag);
				int32 Count = Ch.Options.Num();
				if (Max.Type == EStoryCoreValueType::Number)
				{
					Count = FMath::Clamp(static_cast<int32>(Max.Number), 0, Ch.Options.Num());
				}
				TArray<FString> Items;
				for (int32 I = 0; I < Count; ++I)
				{
					Items.Add(Ch.Options[I].ToJsString());
				}
				V = FStoryCoreValue::MakeList(Items);
			}
		}
		else if (!V.IsSet())
		{
			V = Ch.Options[0];
		}
		if (!Ok(W.Choose(Ch.Id, V), Id + TEXT(" choose ") + Ch.Id.ToString(), OutError)) { return false; }
	}
	return Ok(W.CompleteMission(), Id + TEXT(" complete"), OutError);
}

bool FStoryCampaign::Run(FStoryWorld& W, const FStoryCampaignProfile& Profile, TFunctionRef<void(FName)> BeforeMission, FString& OutError)
{
	static const FName Mercy(TEXT("mercy"));
	for (const FName Id : PlayOrder(W.Content()))
	{
		BeforeMission(Id);
		if (const int32* Days = Profile.AdvanceDaysBefore.Find(Id))
		{
			const FStoryCallResult R = W.AdvanceDays(*Days);
			if (!R.bOk)
			{
				OutError = FString::Printf(TEXT("advanceDays before %s: %s"), *Id.ToString(), *R.Error);
				return false;
			}
		}
		if (const FStoryFundSpec* Fund = Profile.FundBefore.Find(Id))
		{
			const FStoryCallResult R = W.AddFund(*Fund, FName(TEXT("qa_fixture")));
			if (!R.bOk)
			{
				OutError = FString::Printf(TEXT("addFund before %s: %s"), *Id.ToString(), *R.Error);
				return false;
			}
		}
		if (Id == Profile.StopBefore)
		{
			break;
		}
		if (!PlayOne(W, Id, Profile, OutError))
		{
			return false;
		}
		if (W.State().FreeRoam != EStoryFreeRoam::Closed)
		{
			W.EnterZone(Mercy);
		}
		bool bAgain = true;
		while (bAgain)
		{
			bAgain = false;
			for (const FName Arc : Profile.Arcs)
			{
				if (W.Status(Arc) != EStoryMissionStatus::Complete && W.WhyNotStart(Arc).Num() == 0)
				{
					if (!PlayOne(W, Arc, Profile, OutError))
					{
						return false;
					}
					W.EnterZone(Mercy);
					bAgain = true;
				}
			}
		}
		if (Id == Profile.StopAfter)
		{
			break;
		}
	}
	return true;
}

#endif // !UE_BUILD_SHIPPING
