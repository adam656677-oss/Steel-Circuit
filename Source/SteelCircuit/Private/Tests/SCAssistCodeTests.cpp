#include "Coding/SCAssistCode.h"
#include "Coding/SCAssistRuntime.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#define SC_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace SCAssistCodeTests
{
	using B = FSCAssistBlock;

	/** on match_start: repeat Count: spin_up_weapon(), wait(Seconds) */
	FSCAssistProgram PulseProgram(int32 Count, float Seconds)
	{
		FSCAssistProgram P;
		P.Blocks = {
			B::MakeEvent(ESCAssistEvent::MatchStart),
			B::MakeRepeat(Count),
			B::MakeAction(ESCAssistAction::SpinUpWeapon),
			B::MakeAction(ESCAssistAction::Wait, Seconds),
			B::MakeEnd()
		};
		return P;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCAssistGenerateTest, "SteelCircuit.Coding.GenerateHawk", SC_TEST_FLAGS)
bool FSCAssistGenerateTest::RunTest(const FString& Parameters)
{
	const FSCGeneratedCode Code = FSCAssistCode::Generate(FSCAssistCode::MakeHawkProgram());
	const FString Expected =
		TEXT("on impact_detected:\n")
		TEXT("    if impact_force > 30:\n")
		TEXT("        brace()\n")
		TEXT("\n")
		TEXT("on proximity_to_edge:\n")
		TEXT("    auto_brake()\n")
		TEXT("    evade_edge()\n")
		TEXT("\n")
		TEXT("on heat_critical:\n")
		TEXT("    if heat >= 90:\n")
		TEXT("        emergency_vent()\n")
		TEXT("    else:\n")
		TEXT("        wait(0.5)\n")
		TEXT("        emergency_vent()\n");
	TestEqual(TEXT("Hawk's program as code"), Code.Text, Expected);
	TestEqual(TEXT("Every block has a line entry"), Code.BlockToLine.Num(), FSCAssistCode::MakeHawkProgram().Blocks.Num());
	TestEqual(TEXT("brace() is line 3"), Code.BlockToLine[2], 3);
	TestEqual(TEXT("End blocks have no line"), Code.BlockToLine[3], 0);
	TestEqual(TEXT("else: is line 12"), Code.BlockToLine[10], 12);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCAssistRoundTripTest, "SteelCircuit.Coding.RoundTrip", SC_TEST_FLAGS)
bool FSCAssistRoundTripTest::RunTest(const FString& Parameters)
{
	using SCAssistCodeTests::B;

	// An empty If body and nested containers exercise "pass" and indentation.
	FSCAssistProgram Nested;
	Nested.Blocks = {
		B::MakeEvent(ESCAssistEvent::EnemyClose),
		B::MakeIf(ESCAssistSensor::EnemyDistance, ESCCompareOp::Less, 1.5f),
		B::MakeElse(),
		B::MakeRepeat(2),
		B::MakeIf(ESCAssistSensor::Battery, ESCCompareOp::NotEqual, 0.f),
		B::MakeAction(ESCAssistAction::SpinUpWeapon),
		B::MakeEnd(),
		B::MakeAction(ESCAssistAction::Wait, 0.25f),
		B::MakeEnd(),
		B::MakeEnd(),
		B::MakeEvent(ESCAssistEvent::BatteryLow)
	};

	for (const FSCAssistProgram& Program : { FSCAssistCode::MakeHawkProgram(), SCAssistCodeTests::PulseProgram(3, 1.f), Nested })
	{
		const FString Text = FSCAssistCode::Generate(Program).Text;
		FSCAssistProgram Parsed;
		FSCAssistError Error;
		const bool bParsed = FSCAssistCode::Parse(Text, Parsed, Error);
		TestTrue(FString::Printf(TEXT("Parses its own code: %s"), *Error.Message.ToString()), bParsed);
		TestTrue(TEXT("Blocks -> code -> blocks gives the same program"), Parsed == Program);
	}

	const FString Pass = FSCAssistCode::Generate(Nested).Text;
	TestTrue(TEXT("Empty if body gets pass"), Pass.Contains(TEXT("    if enemy_distance < 1.5:\n        pass\n    else:")));
	TestTrue(TEXT("Empty handler gets pass"), Pass.EndsWith(TEXT("on battery_low:\n    pass\n")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCAssistParseErrorsTest, "SteelCircuit.Coding.ParseErrors", SC_TEST_FLAGS)
bool FSCAssistParseErrorsTest::RunTest(const FString& Parameters)
{
	struct FCase
	{
		const TCHAR* Name;
		const TCHAR* Code;
		int32 Line;
	};
	const FCase Cases[] = {
		{ TEXT("Missing indent"), TEXT("on heat_critical:\nemergency_vent()\n"), 2 },
		{ TEXT("Unknown event"), TEXT("on lava:\n    brace()\n"), 1 },
		{ TEXT("Code outside a handler"), TEXT("brace()\n"), 1 },
		{ TEXT("Missing colon"), TEXT("on heat_critical:\n    if heat > 80\n        emergency_vent()\n"), 2 },
		{ TEXT("Duplicate handler"), TEXT("on heat_critical:\n    brace()\non heat_critical:\n    brace()\n"), 3 },
	};

	for (const FCase& Case : Cases)
	{
		FSCAssistProgram Parsed;
		FSCAssistError Error;
		const bool bParsed = FSCAssistCode::Parse(Case.Code, Parsed, Error);
		TestFalse(FString::Printf(TEXT("%s: rejected"), Case.Name), bParsed);
		TestEqual(FString::Printf(TEXT("%s: points at the right line"), Case.Name), Error.Line, Case.Line);
		TestTrue(FString::Printf(TEXT("%s: message names the line"), Case.Name),
			Error.Message.ToString().StartsWith(FString::Printf(TEXT("Line %d:"), Case.Line)));
	}

	// Comments and blank lines are fine.
	FSCAssistProgram Parsed;
	FSCAssistError Error;
	TestTrue(TEXT("Comments are ignored"), FSCAssistCode::Parse(TEXT("# cool down\non heat_critical:\n\n    emergency_vent()  # dump it\n"), Parsed, Error));
	TestEqual(TEXT("Two blocks"), Parsed.Blocks.Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCAssistAnalyzeTest, "SteelCircuit.Coding.Analyze", SC_TEST_FLAGS)
bool FSCAssistAnalyzeTest::RunTest(const FString& Parameters)
{
	using SCAssistCodeTests::B;

	TestTrue(TEXT("Hawk's program is valid"), FSCAssistCode::Analyze(FSCAssistCode::MakeHawkProgram()).IsValid());
	TestTrue(TEXT("An empty program is valid"), FSCAssistCode::Analyze(FSCAssistCode::MakeEmptyProgram()).IsValid());

	auto ErrorBlock = [](TArray<FSCAssistBlock> Blocks)
	{
		FSCAssistProgram P;
		P.Blocks = MoveTemp(Blocks);
		const FSCAssistStructure S = FSCAssistCode::Analyze(P);
		return S.Error.IsSet() ? S.Error->BlockIndex : -2;
	};

	TestEqual(TEXT("Action before any event"), ErrorBlock({ B::MakeAction(ESCAssistAction::Brace) }), 0);
	TestEqual(TEXT("Unclosed if"), ErrorBlock({ B::MakeEvent(ESCAssistEvent::ImpactDetected), B::MakeIf(ESCAssistSensor::ImpactForce, ESCCompareOp::Greater, 30.f) }), 1);
	TestEqual(TEXT("Else without if"), ErrorBlock({ B::MakeEvent(ESCAssistEvent::ImpactDetected), B::MakeElse(), B::MakeEnd() }), 1);
	TestEqual(TEXT("Stray end"), ErrorBlock({ B::MakeEvent(ESCAssistEvent::ImpactDetected), B::MakeEnd() }), 1);
	TestEqual(TEXT("Duplicate handler"), ErrorBlock({ B::MakeEvent(ESCAssistEvent::MatchStart), B::MakeEvent(ESCAssistEvent::MatchStart) }), 1);
	TestEqual(TEXT("Repeat count out of range"), ErrorBlock({ B::MakeEvent(ESCAssistEvent::MatchStart), B::MakeRepeat(FSCAssistCode::MaxRepeat + 1), B::MakeEnd() }), 1);
	TestEqual(TEXT("Wait too long"), ErrorBlock({ B::MakeEvent(ESCAssistEvent::MatchStart), B::MakeAction(ESCAssistAction::Wait, FSCAssistCode::MaxWaitSeconds + 1.f) }), 1);

	FSCAssistProgram Hawk = FSCAssistCode::MakeHawkProgram();
	const FSCAssistStructure S = FSCAssistCode::Analyze(Hawk);
	TestEqual(TEXT("If matches its Else"), S.Match[8], 10);
	TestEqual(TEXT("Else matches its End"), S.Match[10], 13);
	TestEqual(TEXT("End points back to the Else it closes"), S.Match[13], 10);
	TestEqual(TEXT("Heat handler runs to the end"), S.HandlerEnd[7], Hawk.Blocks.Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCAssistRuntimeTest, "SteelCircuit.Coding.Runtime", SC_TEST_FLAGS)
bool FSCAssistRuntimeTest::RunTest(const FString& Parameters)
{
	const FSCAssistProgram Hawk = FSCAssistCode::MakeHawkProgram();
	FSCAssistSensors Sensors;

	// If true: vent at once.
	Sensors.Heat = 95.f;
	TArray<FSCAssistOutput> Out = FSCAssistRuntime::Simulate(Hawk, ESCAssistEvent::HeatCritical, Sensors, 3.f);
	TestEqual(TEXT("Hot: one action"), Out.Num(), 1);
	if (Out.Num() == 1)
	{
		TestTrue(TEXT("Hot: emergency vent"), Out[0].Action == ESCAssistAction::EmergencyVent);
		TestEqual(TEXT("Hot: right away"), Out[0].Time, 0.f, 0.001f);
		TestEqual(TEXT("Hot: from the if branch"), Out[0].BlockIndex, 9);
	}

	// Else: wait half a second, then vent.
	Sensors.Heat = 70.f;
	TArray<int32> Trace;
	Out = FSCAssistRuntime::Simulate(Hawk, ESCAssistEvent::HeatCritical, Sensors, 3.f, &Trace);
	TestEqual(TEXT("Warm: one action"), Out.Num(), 1);
	if (Out.Num() == 1)
	{
		TestEqual(TEXT("Warm: after the wait"), Out[0].Time, 0.5f, 0.06f);
		TestEqual(TEXT("Warm: from the else branch"), Out[0].BlockIndex, 12);
	}
	TestFalse(TEXT("Warm: the if branch's action never ran"), Trace.Contains(9));
	TestTrue(TEXT("Warm: the wait ran"), Trace.Contains(11));

	// Small bump: no brace.
	Sensors.ImpactForce = 20.f;
	TestEqual(TEXT("Small bump: nothing"), FSCAssistRuntime::Simulate(Hawk, ESCAssistEvent::ImpactDetected, Sensors, 1.f).Num(), 0);
	Sensors.ImpactForce = 45.f;
	TestEqual(TEXT("Big hit: brace"), FSCAssistRuntime::Simulate(Hawk, ESCAssistEvent::ImpactDetected, Sensors, 1.f).Num(), 1);

	// No handler: nothing.
	TestEqual(TEXT("No handler for battery_low"), FSCAssistRuntime::Simulate(Hawk, ESCAssistEvent::BatteryLow, Sensors, 1.f).Num(), 0);

	// Repeat with waits: three pulses a second apart.
	Out = FSCAssistRuntime::Simulate(SCAssistCodeTests::PulseProgram(3, 1.f), ESCAssistEvent::MatchStart, Sensors, 5.f);
	TestEqual(TEXT("Three pulses"), Out.Num(), 3);
	for (int32 i = 0; i < Out.Num(); ++i)
	{
		TestEqual(FString::Printf(TEXT("Pulse %d time"), i), Out[i].Time, float(i), 0.11f);
	}

	// Stops when the simulated time runs out.
	Out = FSCAssistRuntime::Simulate(SCAssistCodeTests::PulseProgram(10, 1.f), ESCAssistEvent::MatchStart, Sensors, 2.5f);
	TestEqual(TEXT("Only the pulses inside 2.5 s"), Out.Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCAssistRunawayTest, "SteelCircuit.Coding.RunawayGuard", SC_TEST_FLAGS)
bool FSCAssistRunawayTest::RunTest(const FString& Parameters)
{
	using SCAssistCodeTests::B;

	// 20 x 20 x 20 braces with no wait: far over the step budget.
	FSCAssistProgram P;
	P.Blocks = {
		B::MakeEvent(ESCAssistEvent::MatchStart),
		B::MakeRepeat(20), B::MakeRepeat(20), B::MakeRepeat(20),
		B::MakeAction(ESCAssistAction::Brace),
		B::MakeEnd(), B::MakeEnd(), B::MakeEnd()
	};

	FSCAssistRuntime Runtime;
	TestTrue(TEXT("Program is valid"), Runtime.Load(P));
	TArray<FSCAssistOutput> Out;
	Runtime.Fire(ESCAssistEvent::MatchStart, FSCAssistSensors(), Out);
	TestFalse(TEXT("Runaway handler was stopped"), Runtime.IsRunning());
	TestFalse(TEXT("And the player is told why"), Runtime.GetRuntimeError().IsEmpty());
	TestTrue(TEXT("It stopped early"), Out.Num() < 20 * 20 * 20);

	// Invalid programs don't load.
	FSCAssistProgram Broken;
	Broken.Blocks = { B::MakeAction(ESCAssistAction::Brace) };
	TestFalse(TEXT("Invalid program refuses to load"), Runtime.Load(Broken));
	return true;
}

#endif
