#include "Arena/SCJudges.h"
#include "Arena/SCPitStop.h"
#include "Arena/SCReplay.h"
#include "Bots/SCBotPartDefinition.h"
#include "League/SCLeagueData.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

#define SC_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace SCLeagueTests
{
	FSCJudges Tallied(float Dmg0, float Dmg1, float Aggro0, float Aggro1, float Control0, float Control1)
	{
		FSCJudges J;
		J.AddDamage(0, Dmg0);
		J.AddDamage(1, Dmg1);
		// Aggression: one second per tick while attacking. Control: one second per tick while the other bot is pinned.
		FSCJudgeSample Attacking;
		Attacking.bAttacking = true;
		FSCJudgeSample Idle;
		for (int32 i = 0; i < FMath::RoundToInt(Aggro0); ++i)
		{
			J.Tick(1.f, Attacking, Idle);
		}
		for (int32 i = 0; i < FMath::RoundToInt(Aggro1); ++i)
		{
			J.Tick(1.f, Idle, Attacking);
		}
		FSCJudgeSample Centre;
		Centre.EdgeMetres = 3.f;
		FSCJudgeSample Pinned;
		Pinned.EdgeMetres = 0.5f;
		for (int32 i = 0; i < FMath::RoundToInt(Control0); ++i)
		{
			J.Tick(1.f, Centre, Pinned);
		}
		for (int32 i = 0; i < FMath::RoundToInt(Control1); ++i)
		{
			J.Tick(1.f, Pinned, Centre);
		}
		return J;
	}

	USCBotPartDefinition* Part(ESCPartSlot Slot, float Durability)
	{
		USCBotPartDefinition* P = NewObject<USCBotPartDefinition>();
		P->Slot = Slot;
		P->Durability = Durability;
		return P;
	}

	FSCDamageModel FreshBot()
	{
		FSCBotLoadout L;
		for (ESCPartSlot Slot : { ESCPartSlot::Chassis, ESCPartSlot::Locomotion, ESCPartSlot::Armor, ESCPartSlot::Weapon, ESCPartSlot::PowerCore, ESCPartSlot::Controller })
		{
			L.Parts.Add(Slot, Part(Slot, 100.f));
		}
		FSCDamageModel M;
		M.Init(L);
		return M;
	}

	FSCBotPose PoseAt(float X)
	{
		FSCBotPose P;
		P.Actor.SetLocation(FVector(X, 0.f, 0.f));
		return P;
	}
}

using namespace SCLeagueTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCJudgesUnanimousTest, "SteelCircuit.League.JudgesUnanimous", SC_TEST_FLAGS)
bool FSCJudgesUnanimousTest::RunTest(const FString& Parameters)
{
	// All damage to bot 0, everything else even: every judge gives it to bot 0.
	const FSCJudgesDecision D = Tallied(80.f, 20.f, 0.f, 0.f, 0.f, 0.f).Decide();
	TestEqual(TEXT("bot 0 wins"), D.Winner, 0);
	TestTrue(TEXT("unanimous"), D.bUnanimous);
	TestEqual(TEXT("damage split 8-2"), D.Cards[0].Points[0][0], 8);
	TestEqual(TEXT("aggression even when nobody attacked"), D.Cards[0].Points[1][1], 5);
	TestEqual(TEXT("judge 0 total: 8x3 + 5 + 5x2"), D.Cards[0].Total[0], 39);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCJudgesSplitTest, "SteelCircuit.League.JudgesSplit", SC_TEST_FLAGS)
bool FSCJudgesSplitTest::RunTest(const FString& Parameters)
{
	// Bot 0 did a bit more damage and held the ring; bot 1 was the aggressor. The judges' weights split it.
	const FSCJudgesDecision D = Tallied(60.f, 40.f, 0.f, 10.f, 10.f, 0.f).Decide();
	TestEqual(TEXT("engineer: bot 0"), D.Cards[0].Winner, 0);
	TestEqual(TEXT("builder likes aggression: bot 1"), D.Cards[1].Winner, 1);
	TestEqual(TEXT("referee: bot 0"), D.Cards[2].Winner, 0);
	TestEqual(TEXT("bot 0 wins 2-1"), D.Winner, 0);
	TestFalse(TEXT("not unanimous"), D.bUnanimous);
	TestEqual(TEXT("described as split"), D.Describe().ToString(), FString(TEXT("SPLIT DECISION")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCJudgesDrawTest, "SteelCircuit.League.JudgesDraw", SC_TEST_FLAGS)
bool FSCJudgesDrawTest::RunTest(const FString& Parameters)
{
	int32 A = 0, B = 0;
	FSCJudges::SplitTen(0.f, 0.f, A, B);
	TestTrue(TEXT("nothing to judge: 5-5"), A == 5 && B == 5);
	FSCJudges::SplitTen(3.f, 1.f, A, B);
	TestTrue(TEXT("3 to 1 rounds to 8-2"), A == 8 && B == 2);
	FSCJudges::SplitTen(-4.f, 2.f, A, B);
	TestTrue(TEXT("negative counts as zero"), A == 0 && B == 10);

	const FSCJudgesDecision D = Tallied(0.f, 0.f, 0.f, 0.f, 0.f, 0.f).Decide();
	TestEqual(TEXT("an even fight is a draw"), D.Winner, static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("described as a draw"), D.Describe().ToString(), FString(TEXT("DRAW")));

	// Close to the edge is not control unless the other bot is clearly closer.
	FSCJudges J;
	FSCJudgeSample S0, S1;
	S0.EdgeMetres = 2.f;
	S1.EdgeMetres = 2.f - FSCJudges::ControlMarginMetres * 0.5f;
	J.Tick(5.f, S0, S1);
	TestEqual(TEXT("inside the margin: no control"), J.GetTally(0, ESCJudgeCategory::Control), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCPitStopPlanTest, "SteelCircuit.League.PitStopPlan", SC_TEST_FLAGS)
bool FSCPitStopPlanTest::RunTest(const FString& Parameters)
{
	FSCDamageModel M = FreshBot();
	TestEqual(TEXT("an undamaged bot has no jobs"), FSCPitStop::PlanRepairs(M, 1).Num(), 0);

	M.ApplyDirect(ESCPartSlot::Chassis, 50.f);
	M.ApplyDirect(ESCPartSlot::Weapon, 1000.f);
	M.ApplyDirect(ESCPartSlot::Armor, 5.f);
	const TArray<FSCRepairTask> Tasks = FSCPitStop::PlanRepairs(M, 1);
	TestEqual(TEXT("weapon and chassis need work; a scratched plate doesn't"), Tasks.Num(), 2);
	if (Tasks.Num() != 2)
	{
		return false;
	}
	TestEqual(TEXT("the disabled part comes first"), Tasks[0].Slot, ESCPartSlot::Weapon);
	TestEqual(TEXT("disabled: heavy job"), Tasks[0].Depth, ESCRepairDepth::Heavy);
	TestFalse(TEXT("heavy jobs need a diagnosis"), Tasks[0].bDiagnosed);
	TestEqual(TEXT("three fixes to choose from"), Tasks[0].Fault.Fixes.Num(), 3);
	TestTrue(TEXT("the right fix is one of them"), Tasks[0].Fault.Fixes.IsValidIndex(Tasks[0].Fault.Correct));
	TestEqual(TEXT("half health: 6 + 7 seconds"), Tasks[1].WorkSeconds, 13.f);
	TestTrue(TEXT("light jobs are ready to go"), Tasks[1].bDiagnosed);

	// Same seed, same board.
	const TArray<FSCRepairTask> Again = FSCPitStop::PlanRepairs(M, 1);
	TestEqual(TEXT("seeded faults repeat"), Again[0].Fault.Correct, Tasks[0].Fault.Correct);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCPitStopWorkTest, "SteelCircuit.League.PitStopWork", SC_TEST_FLAGS)
bool FSCPitStopWorkTest::RunTest(const FString& Parameters)
{
	FSCDamageModel M = FreshBot();
	M.ApplyDirect(ESCPartSlot::Chassis, 50.f);
	M.ApplyDirect(ESCPartSlot::Weapon, 1000.f);

	FSCPitStop Pit;
	Pit.Start(M, 60.f, 3);
	TestFalse(TEXT("heavy job can't start undiagnosed"), Pit.StartWork(0));

	const int32 Right = Pit.GetTasks()[0].Fault.Correct;
	const int32 Wrong = (Right + 1) % 3;
	TestFalse(TEXT("wrong fix"), Pit.ChooseFix(0, Wrong));
	TestEqual(TEXT("wrong fix costs ten seconds"), Pit.GetTimeLeft(), 50.f);
	TestFalse(TEXT("the same wrong fix can't be picked twice"), Pit.ChooseFix(0, Wrong));
	TestEqual(TEXT("no double penalty"), Pit.GetTimeLeft(), 50.f);
	TestTrue(TEXT("right fix"), Pit.ChooseFix(0, Right));
	TestEqual(TEXT("work starts on the right fix"), Pit.GetWorkingTask(), 0);
	TestFalse(TEXT("one job on the bench at a time"), Pit.StartWork(1));

	TestTrue(TEXT("clock still running"), Pit.Tick(20.f));
	TestTrue(TEXT("heavy job done"), Pit.GetTasks()[0].bDone);
	TestTrue(TEXT("light job starts"), Pit.StartWork(1));
	Pit.Tick(13.f);
	TestTrue(TEXT("everything fixed"), Pit.AllDone());

	Pit.ApplyTo(M);
	TestEqual(TEXT("heavy repair: back to 85%"), M.GetPart(ESCPartSlot::Weapon).Fraction(), 0.85f, 0.001f);
	TestEqual(TEXT("light repair: like new"), M.GetPart(ESCPartSlot::Chassis).Fraction(), 1.f, 0.001f);
	TestTrue(TEXT("weapon back online"), M.IsWeaponOnline());

	// Out of time: the half-done job goes into the fight broken.
	FSCDamageModel Broken = FreshBot();
	Broken.ApplyDirect(ESCPartSlot::Chassis, 80.f);
	FSCPitStop Short;
	Short.Start(Broken, 5.f, 3);
	Short.StartWork(0);
	TestFalse(TEXT("time runs out"), Short.Tick(5.f));
	Short.ApplyTo(Broken);
	TestEqual(TEXT("unfinished: no repair"), Broken.GetPart(ESCPartSlot::Chassis).Fraction(), 0.2f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCReplayBufferTest, "SteelCircuit.League.ReplayBuffer", SC_TEST_FLAGS)
bool FSCReplayBufferTest::RunTest(const FString& Parameters)
{
	FSCReplayBuffer Buffer(2.f);
	TestTrue(TEXT("starts empty"), Buffer.IsEmpty());
	for (int32 i = 0; i <= 40; ++i)
	{
		const float T = i * 0.1f;
		Buffer.Record(T, PoseAt(T * 100.f), PoseAt(-T * 100.f));
	}
	TestTrue(TEXT("keeps about two seconds"), Buffer.GetDuration() <= 2.1f && Buffer.GetDuration() >= 1.9f);
	TestEqual(TEXT("ends at the last frame"), Buffer.GetEndTime(), 4.f, 0.001f);

	const FSCReplayFrame Mid = Buffer.Sample(3.05f);
	TestEqual(TEXT("interpolates between frames"), Mid.Bots[0].Actor.GetLocation().X, 305.0, 0.01);
	TestEqual(TEXT("both bots"), Mid.Bots[1].Actor.GetLocation().X, -305.0, 0.01);
	TestEqual(TEXT("clamps before the start"), Buffer.Sample(0.f).Bots[0].Actor.GetLocation().X, static_cast<double>(Buffer.GetStartTime() * 100.f), 0.01);
	TestEqual(TEXT("clamps after the end"), Buffer.Sample(99.f).Bots[0].Actor.GetLocation().X, 400.0, 0.01);

	const int32 Before = Buffer.Num();
	Buffer.Record(1.f, PoseAt(0.f), PoseAt(0.f));
	TestEqual(TEXT("ignores frames from the past"), Buffer.Num(), Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCLeagueDataTest, "SteelCircuit.League.Data", SC_TEST_FLAGS)
bool FSCLeagueDataTest::RunTest(const FString& Parameters)
{
	FSCLeagueData League;
	FString Error;
	if (!TestTrue(FString::Printf(TEXT("League.json loads (%s)"), *Error), FSCLeagueData::LoadDefault(League, Error)))
	{
		return false;
	}
	TestEqual(TEXT("eight venues"), League.Venues.Num(), 8);

	// Every match beat in the story has a series, at a venue of the right league.
	FString Csv;
	const FString CsvPath = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data"), TEXT("Campaign"), TEXT("StoryBeats.csv"));
	if (!TestTrue(TEXT("StoryBeats.csv loads"), FFileHelper::LoadFileToString(Csv, *CsvPath)))
	{
		return false;
	}
	TArray<FString> Lines;
	Csv.ParseIntoArrayLines(Lines);
	int32 MatchBeats = 0;
	for (const FString& Row : Lines)
	{
		const bool bSchool = Row.Contains(TEXT(",SchoolMatch,"));
		const bool bNeon = Row.Contains(TEXT(",PitFight,"));
		if (!bSchool && !bNeon)
		{
			continue;
		}
		++MatchBeats;
		FString Beat;
		Row.Split(TEXT(","), nullptr, &Beat, ESearchCase::CaseSensitive, ESearchDir::FromEnd);
		const FSCSeries* Series = League.FindSeriesForBeat(FName(*Beat.TrimStartAndEnd()));
		if (!TestNotNull(*FString::Printf(TEXT("series for beat %s"), *Beat), Series))
		{
			continue;
		}
		const FSCVenue* Venue = League.FindVenue(Series->Venue);
		if (TestNotNull(*FString::Printf(TEXT("venue for beat %s"), *Beat), Venue))
		{
			TestEqual(*FString::Printf(TEXT("beat %s plays in the right league"), *Beat), Venue->League, bSchool ? ESCLeague::School : ESCLeague::Neon);
		}
		for (const FName& Id : Series->Opponents)
		{
			const FSCOpponent* Foe = League.FindOpponent(Id);
			if (TestNotNull(*FString::Printf(TEXT("opponent %s"), *Id.ToString()), Foe))
			{
				TestEqual(*FString::Printf(TEXT("%s has a full bot"), *Id.ToString()), Foe->Parts.Num(), 6);
				const FSCTeam* Team = League.FindTeam(Foe->Team);
				TestTrue(*FString::Printf(TEXT("%s's team is in the venue's league"), *Id.ToString()), Team && Venue && Team->League == Venue->League);
			}
		}
	}
	TestEqual(TEXT("one series per match beat"), League.Series.Num(), MatchBeats);

	// The parser rejects data that points at nothing.
	FSCLeagueData Bad;
	FString BadError;
	TestFalse(TEXT("unknown venue rejected"), FSCLeagueData::Parse(
		TEXT("{\"venues\":[],\"teams\":[],\"opponents\":[],\"series\":[{\"beat\":\"X\",\"title\":\"X\",\"venue\":\"Nowhere\",\"opponents\":[\"A\"]}]}"), Bad, BadError));
	TestFalse(TEXT("with a reason"), BadError.IsEmpty());
	return true;
}

#endif
