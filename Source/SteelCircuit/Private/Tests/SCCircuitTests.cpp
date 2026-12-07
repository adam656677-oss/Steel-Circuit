#include "Circuit/SCCircuitSimulator.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#define SC_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace SCCircuitTests
{
	/** Starter parts with the battery and fuse wired, plus the given load wiring. */
	FSCCircuitBoard BoardWith(TArray<FSCWire> LoadWires)
	{
		FSCCircuitBoard Board = USCCircuitSimulator::MakeUnwiredStarterBoard();
		Board.Wires.Add(FSCWire::Connect(TEXT("Battery"), ESCPin::Positive, TEXT("MainFuse"), ESCPin::Positive));
		Board.Wires.Append(MoveTemp(LoadWires));
		return Board;
	}

	TArray<FSCWire> ParallelLoad(FName Load)
	{
		return {
			FSCWire::Connect(TEXT("MainFuse"), ESCPin::Negative, Load, ESCPin::Positive),
			FSCWire::Connect(Load, ESCPin::Negative, TEXT("Battery"), ESCPin::Negative)
		};
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCCircuitStarterBoardTest, "SteelCircuit.Circuit.StarterBoard", SC_TEST_FLAGS)
bool FSCCircuitStarterBoardTest::RunTest(const FString& Parameters)
{
	const FSCCircuitResult Result = USCCircuitSimulator::Simulate(USCCircuitSimulator::MakeStarterBoard());

	TestTrue(TEXT("Correctly wired starter board is battle ready"), Result.bBattleReady);
	TestEqual(TEXT("No diagnostics"), Result.Diagnostics.Num(), 0);
	// 12 V through 0.06 ohm (battery + fuse) into 0.6 ohm of parallel motors.
	TestEqual(TEXT("Battery current"), Result.BatteryCurrentAmps, 18.182f, 0.01f);
	TestEqual(TEXT("Drive motors get (10.91/12)^2 of rated power"), Result.DrivePowerFraction, 0.8264f, 0.001f);
	TestEqual(TEXT("Weapon fraction matches"), Result.WeaponPowerFraction, 0.8264f, 0.001f);
	TestEqual(TEXT("Fuse headroom 30 A / 18.18 A"), Result.FuseHeadroom, 1.65f, 0.01f);

	const FSCComponentReading* Left = Result.FindReading(TEXT("LeftDrive"));
	TestTrue(TEXT("Left drive reading exists"), Left != nullptr);
	if (Left)
	{
		TestEqual(TEXT("Left drive voltage"), Left->VoltageAcross, 10.909f, 0.01f);
		TestEqual(TEXT("Left drive current"), Left->CurrentAmps, 5.455f, 0.01f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCCircuitSeriesTest, "SteelCircuit.Circuit.SeriesMotorsShareVoltage", SC_TEST_FLAGS)
bool FSCCircuitSeriesTest::RunTest(const FString& Parameters)
{
	TArray<FSCWire> Wires = {
		FSCWire::Connect(TEXT("MainFuse"), ESCPin::Negative, TEXT("LeftDrive"), ESCPin::Positive),
		FSCWire::Connect(TEXT("LeftDrive"), ESCPin::Negative, TEXT("RightDrive"), ESCPin::Positive),
		FSCWire::Connect(TEXT("RightDrive"), ESCPin::Negative, TEXT("Battery"), ESCPin::Negative)
	};
	Wires.Append(SCCircuitTests::ParallelLoad(TEXT("Weapon")));

	const FSCCircuitResult Result = USCCircuitSimulator::Simulate(SCCircuitTests::BoardWith(MoveTemp(Wires)));

	TestTrue(TEXT("Series wiring still runs"), Result.bBattleReady);
	TestTrue(TEXT("Series motors are flagged as undervolted"), Result.HasIssue(ESCCircuitIssue::Undervoltage));
	TestEqual(TEXT("Each series motor gets about half the voltage, so about a quarter of the power"), Result.DrivePowerFraction, 0.2246f, 0.002f);
	TestTrue(TEXT("The weapon on its own branch keeps near-full power"), Result.WeaponPowerFraction > 0.85f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCCircuitReversedTest, "SteelCircuit.Circuit.ReversedPolarity", SC_TEST_FLAGS)
bool FSCCircuitReversedTest::RunTest(const FString& Parameters)
{
	TArray<FSCWire> Wires = {
		// Left drive wired backwards.
		FSCWire::Connect(TEXT("MainFuse"), ESCPin::Negative, TEXT("LeftDrive"), ESCPin::Negative),
		FSCWire::Connect(TEXT("LeftDrive"), ESCPin::Positive, TEXT("Battery"), ESCPin::Negative)
	};
	Wires.Append(SCCircuitTests::ParallelLoad(TEXT("RightDrive")));
	Wires.Append(SCCircuitTests::ParallelLoad(TEXT("Weapon")));

	const FSCCircuitResult Result = USCCircuitSimulator::Simulate(SCCircuitTests::BoardWith(MoveTemp(Wires)));

	TestFalse(TEXT("A backwards motor blocks battle"), Result.bBattleReady);
	TestTrue(TEXT("Reversed polarity is named"), Result.HasIssue(ESCCircuitIssue::ReversedPolarity));
	const FSCComponentReading* Left = Result.FindReading(TEXT("LeftDrive"));
	TestTrue(TEXT("Left drive reads as reversed"), Left && Left->bReversed && Left->VoltageAcross < 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCCircuitShortTest, "SteelCircuit.Circuit.ShortBlowsFuse", SC_TEST_FLAGS)
bool FSCCircuitShortTest::RunTest(const FString& Parameters)
{
	FSCCircuitBoard Board = USCCircuitSimulator::MakeStarterBoard();
	// A stray wire straight from the fused bus back to the battery's negative.
	Board.Wires.Add(FSCWire::Connect(TEXT("MainFuse"), ESCPin::Negative, TEXT("Battery"), ESCPin::Negative));

	const FSCCircuitResult Result = USCCircuitSimulator::Simulate(Board);

	TestFalse(TEXT("A short blocks battle"), Result.bBattleReady);
	TestTrue(TEXT("Short circuit is named"), Result.HasIssue(ESCCircuitIssue::ShortCircuit));
	TestTrue(TEXT("The 200 A surge blows the 30 A fuse"), Result.HasIssue(ESCCircuitIssue::FuseBlown));
	const FSCComponentReading* Fuse = Result.FindReading(TEXT("MainFuse"));
	TestTrue(TEXT("Fuse reads as blown"), Fuse && Fuse->bBlown);
	TestEqual(TEXT("Nothing flows once the fuse is gone"), Result.BatteryCurrentAmps, 0.f, 0.001f);
	TestEqual(TEXT("Motors are dark"), Result.DrivePowerFraction, 0.f, 0.001f);
	TestFalse(TEXT("The blown fuse is the only explanation given, not one per motor"), Result.HasIssue(ESCCircuitIssue::OpenCircuit));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCCircuitOpenTest, "SteelCircuit.Circuit.OpenCircuit", SC_TEST_FLAGS)
bool FSCCircuitOpenTest::RunTest(const FString& Parameters)
{
	TArray<FSCWire> Wires = SCCircuitTests::ParallelLoad(TEXT("LeftDrive"));
	Wires.Append(SCCircuitTests::ParallelLoad(TEXT("Weapon")));
	// Right drive only has its + side connected.
	Wires.Add(FSCWire::Connect(TEXT("MainFuse"), ESCPin::Negative, TEXT("RightDrive"), ESCPin::Positive));

	const FSCCircuitResult Result = USCCircuitSimulator::Simulate(SCCircuitTests::BoardWith(MoveTemp(Wires)));

	TestFalse(TEXT("An unconnected motor blocks battle"), Result.bBattleReady);
	TestTrue(TEXT("Open circuit is named"), Result.HasIssue(ESCCircuitIssue::OpenCircuit));
	const FSCComponentReading* Right = Result.FindReading(TEXT("RightDrive"));
	TestTrue(TEXT("Right drive reads as not connected"), Right && !Right->bConnected);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCCircuitNoFuseTest, "SteelCircuit.Circuit.NoFuseIsAWarning", SC_TEST_FLAGS)
bool FSCCircuitNoFuseTest::RunTest(const FString& Parameters)
{
	FSCCircuitBoard Board;
	Board.Components.Add(FSCCircuitComponent::MakeBattery(TEXT("Battery"), 12.f, 0.05f));
	Board.Components.Add(FSCCircuitComponent::MakeLoad(TEXT("Drive"), ESCCircuitComponentType::DriveMotor, 2.f, 12.f));
	Board.Wires.Add(FSCWire::Connect(TEXT("Battery"), ESCPin::Positive, TEXT("Drive"), ESCPin::Positive));
	Board.Wires.Add(FSCWire::Connect(TEXT("Drive"), ESCPin::Negative, TEXT("Battery"), ESCPin::Negative));

	const FSCCircuitResult Result = USCCircuitSimulator::Simulate(Board);

	TestTrue(TEXT("Runs without a fuse"), Result.bBattleReady);
	TestTrue(TEXT("Missing fuse is flagged"), Result.HasIssue(ESCCircuitIssue::NoFuse));
	TestEqual(TEXT("No fuse means no headroom"), Result.FuseHeadroom, 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCCircuitNoBatteryTest, "SteelCircuit.Circuit.NoBattery", SC_TEST_FLAGS)
bool FSCCircuitNoBatteryTest::RunTest(const FString& Parameters)
{
	FSCCircuitBoard Board;
	Board.Components.Add(FSCCircuitComponent::MakeLoad(TEXT("Drive"), ESCCircuitComponentType::DriveMotor, 2.f, 12.f));

	const FSCCircuitResult Result = USCCircuitSimulator::Simulate(Board);

	TestFalse(TEXT("No battery, no battle"), Result.bBattleReady);
	TestTrue(TEXT("Missing battery is named"), Result.HasIssue(ESCCircuitIssue::NoBattery));
	return true;
}

#undef SC_TEST_FLAGS

#endif
