#include "Bots/SCBotPartDefinition.h"
#include "Bots/SCBotStatsLibrary.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#define SC_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace SCBotStatsTests
{
	USCBotPartDefinition* MakePart(ESCPartSlot Slot, float MassKg, float PowerW = 0.f)
	{
		USCBotPartDefinition* Part = NewObject<USCBotPartDefinition>();
		Part->Slot = Slot;
		Part->MassKg = MassKg;
		Part->PowerDrawWatts = PowerW;
		return Part;
	}

	/** A 12 kg lightweight: chassis 5, wheels 3, weapon 3, battery 1. */
	FSCBotLoadout MakeLightweight()
	{
		USCBotPartDefinition* Chassis = MakePart(ESCPartSlot::Chassis, 5.f);
		Chassis->MaxPayloadKg = 13.f;
		Chassis->DragArea = 0.08f;

		USCBotPartDefinition* Wheels = MakePart(ESCPartSlot::Locomotion, 3.f, 300.f);
		Wheels->Locomotion = ESCLocomotion::Wheels;
		Wheels->DriveForceN = 200.f;
		Wheels->Traction = 0.9f;
		Wheels->RollingResistance = 0.03f;

		USCBotPartDefinition* Weapon = MakePart(ESCPartSlot::Weapon, 3.f, 200.f);
		Weapon->Weapon = ESCWeaponArchetype::Spinner;
		Weapon->WeaponDamage = 40.f;

		USCBotPartDefinition* Battery = MakePart(ESCPartSlot::PowerCore, 1.f);
		Battery->CapacityWh = 50.f;
		Battery->Voltage = 12.f;

		FSCBotLoadout Loadout;
		Loadout.Parts.Add(ESCPartSlot::Chassis, Chassis);
		Loadout.Parts.Add(ESCPartSlot::Locomotion, Wheels);
		Loadout.Parts.Add(ESCPartSlot::Weapon, Weapon);
		Loadout.Parts.Add(ESCPartSlot::PowerCore, Battery);
		return Loadout;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCBotStatsBasicsTest, "SteelCircuit.Bots.StatsFromParts", SC_TEST_FLAGS)
bool FSCBotStatsBasicsTest::RunTest(const FString& Parameters)
{
	const FSCBotStats Stats = USCBotStatsLibrary::ComputeStats(SCBotStatsTests::MakeLightweight());

	TestTrue(TEXT("Complete loadout"), Stats.bHasRequiredParts);
	TestEqual(TEXT("Mass is the sum of the parts"), Stats.TotalMassKg, 12.f, 0.001f);
	TestTrue(TEXT("12 kg is a lightweight"), Stats.WeightClass == ESCWeightClass::Light);
	TestEqual(TEXT("Power draw is the sum of the parts"), Stats.PowerDrawWatts, 500.f, 0.001f);
	// 50 Wh at 500 W lasts six minutes.
	TestEqual(TEXT("Runtime"), Stats.RuntimeMinutes, 6.f, 0.001f);
	// The motors push 200 N, but the wheels only grip 0.9 * 12 kg * 9.81 = 105.9 N, so grip sets the launch.
	TestEqual(TEXT("Acceleration is traction-limited"), Stats.AccelerationMps2, 0.9f * 9.81f, 0.01f);
	TestEqual(TEXT("Full power keeps full weapon damage"), Stats.WeaponDamage, 40.f, 0.001f);
	TestFalse(TEXT("Within payload"), Stats.bOverPayload);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCBotStatsTopSpeedTest, "SteelCircuit.Bots.TopSpeedBalancesPower", SC_TEST_FLAGS)
bool FSCBotStatsTopSpeedTest::RunTest(const FString& Parameters)
{
	const float Mass = 12.f, Crr = 0.03f, CdA = 0.08f, Power = 300.f;
	const float V = USCBotStatsLibrary::SolveTopSpeed(Power, Mass, Crr, CdA);
	const float PowerAtV = Crr * Mass * USCBotStatsLibrary::Gravity * V + 0.5f * USCBotStatsLibrary::AirDensity * CdA * V * V * V;

	TestEqual(TEXT("At top speed, drag and rolling resistance use exactly the drive power"), PowerAtV, Power, 0.1f);
	TestTrue(TEXT("Less power, less speed"), USCBotStatsLibrary::SolveTopSpeed(150.f, Mass, Crr, CdA) < V);
	TestTrue(TEXT("More mass, less speed"), USCBotStatsLibrary::SolveTopSpeed(Power, 24.f, Crr, CdA) < V);
	TestEqual(TEXT("No power, no speed"), USCBotStatsLibrary::SolveTopSpeed(0.f, Mass, Crr, CdA), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCBotStatsWiringTest, "SteelCircuit.Bots.WiringChangesPerformance", SC_TEST_FLAGS)
bool FSCBotStatsWiringTest::RunTest(const FString& Parameters)
{
	const FSCBotLoadout Loadout = SCBotStatsTests::MakeLightweight();
	const FSCBotStats Full = USCBotStatsLibrary::ComputeStats(Loadout, 1.f, 1.f);
	const FSCBotStats Starved = USCBotStatsLibrary::ComputeStats(Loadout, 0.25f, 0.5f);

	TestTrue(TEXT("Starved drive is slower"), Starved.TopSpeedMps < Full.TopSpeedMps);
	TestEqual(TEXT("Half weapon power, half damage"), Starved.WeaponDamage, 20.f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCBotStatsWarningsTest, "SteelCircuit.Bots.MissingAndOverweight", SC_TEST_FLAGS)
bool FSCBotStatsWarningsTest::RunTest(const FString& Parameters)
{
	FSCBotLoadout Loadout = SCBotStatsTests::MakeLightweight();
	Loadout.Parts.Remove(ESCPartSlot::PowerCore);
	const FSCBotStats Missing = USCBotStatsLibrary::ComputeStats(Loadout);
	TestFalse(TEXT("Missing power core is incomplete"), Missing.bHasRequiredParts);
	TestTrue(TEXT("A warning explains it"), Missing.Warnings.Num() > 0);

	Loadout.Parts.Add(ESCPartSlot::Armor, SCBotStatsTests::MakePart(ESCPartSlot::Armor, 10.f));
	const FSCBotStats Heavy = USCBotStatsLibrary::ComputeStats(Loadout);
	TestTrue(TEXT("Over the chassis payload"), Heavy.bOverPayload);
	TestTrue(TEXT("21 kg is a middleweight"), Heavy.WeightClass == ESCWeightClass::Middle);

	TestTrue(TEXT("Over 113.4 kg is overweight"), USCBotStatsLibrary::WeightClassForMass(120.f) == ESCWeightClass::Overweight);
	return true;
}

#undef SC_TEST_FLAGS

#endif
