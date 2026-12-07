#include "Bots/SCBotStatsLibrary.h"

#include "Bots/SCBotPartDefinition.h"

#define LOCTEXT_NAMESPACE "SCBotStats"

ESCWeightClass USCBotStatsLibrary::WeightClassForMass(float MassKg)
{
	if (MassKg <= LightLimitKg)
	{
		return ESCWeightClass::Light;
	}
	if (MassKg <= MiddleLimitKg)
	{
		return ESCWeightClass::Middle;
	}
	if (MassKg <= HeavyLimitKg)
	{
		return ESCWeightClass::Heavy;
	}
	return ESCWeightClass::Overweight;
}

float USCBotStatsLibrary::SolveTopSpeed(float DrivePowerWatts, float MassKg, float RollingResistance, float DragArea)
{
	if (DrivePowerWatts <= 0.f || MassKg <= 0.f)
	{
		return 0.f;
	}

	// Power needed to hold speed v: rolling resistance grows with v, air drag with v cubed.
	auto PowerNeeded = [=](double V)
	{
		return RollingResistance * MassKg * Gravity * V + 0.5 * AirDensity * DragArea * V * V * V;
	};

	double Low = 0.0;
	double High = 1.0;
	// Grow the bracket until it holds the answer (capped well above any bot's speed).
	while (PowerNeeded(High) < DrivePowerWatts && High < 200.0)
	{
		High *= 2.0;
	}
	for (int32 Iteration = 0; Iteration < 60; ++Iteration)
	{
		const double Mid = 0.5 * (Low + High);
		(PowerNeeded(Mid) < DrivePowerWatts ? Low : High) = Mid;
	}
	return static_cast<float>(0.5 * (Low + High));
}

FSCBotStats USCBotStatsLibrary::ComputeStats(const FSCBotLoadout& Loadout, float DrivePowerFraction, float WeaponPowerFraction)
{
	FSCBotStats Stats;
	DrivePowerFraction = FMath::Max(0.f, DrivePowerFraction);
	WeaponPowerFraction = FMath::Max(0.f, WeaponPowerFraction);

	for (const TPair<ESCPartSlot, TObjectPtr<USCBotPartDefinition>>& Pair : Loadout.Parts)
	{
		if (const USCBotPartDefinition* Part = Pair.Value.Get())
		{
			Stats.TotalMassKg += Part->MassKg;
			Stats.PowerDrawWatts += Part->PowerDrawWatts;
			Stats.ArmorRating += Part->ArmorRating;
			Stats.Durability += Part->Durability;
		}
	}
	Stats.WeightClass = WeightClassForMass(Stats.TotalMassKg);

	const USCBotPartDefinition* Chassis = Loadout.GetPart(ESCPartSlot::Chassis);
	const USCBotPartDefinition* Drive = Loadout.GetPart(ESCPartSlot::Locomotion);
	const USCBotPartDefinition* Weapon = Loadout.GetPart(ESCPartSlot::Weapon);
	const USCBotPartDefinition* Power = Loadout.GetPart(ESCPartSlot::PowerCore);

	Stats.bHasRequiredParts = Chassis && Drive && Weapon && Power;
	if (!Chassis) { Stats.Warnings.Add(LOCTEXT("NoChassis", "Add a chassis: everything bolts onto it.")); }
	if (!Drive) { Stats.Warnings.Add(LOCTEXT("NoDrive", "Add wheels, treads or legs so the bot can move.")); }
	if (!Weapon) { Stats.Warnings.Add(LOCTEXT("NoWeapon", "Add a weapon.")); }
	if (!Power) { Stats.Warnings.Add(LOCTEXT("NoPower", "Add a power core: nothing runs without one.")); }

	if (Chassis && Chassis->MaxPayloadKg > 0.f && Stats.TotalMassKg > Chassis->MaxPayloadKg)
	{
		Stats.bOverPayload = true;
		Stats.Warnings.Add(FText::Format(LOCTEXT("OverPayload", "Too heavy for this chassis: {0} kg on a frame built for {1} kg."),
			FText::AsNumber(FMath::RoundToInt(Stats.TotalMassKg)), FText::AsNumber(FMath::RoundToInt(Chassis->MaxPayloadKg))));
	}
	if (Stats.WeightClass == ESCWeightClass::Overweight)
	{
		Stats.Warnings.Add(LOCTEXT("Overweight", "Over the heavyweight limit (113 kg). Shed weight to compete."));
	}

	if (Drive)
	{
		const float DragArea = Chassis ? Chassis->DragArea : 0.1f;
		Stats.TopSpeedMps = SolveTopSpeed(Drive->PowerDrawWatts * DrivePowerFraction, Stats.TotalMassKg, Drive->RollingResistance, DragArea);

		// Wheels can only push as hard as their grip allows: F = mu * m * g.
		const float MotorForce = Drive->DriveForceN * DrivePowerFraction;
		const float GripForce = Drive->Traction * Stats.TotalMassKg * Gravity;
		Stats.AccelerationMps2 = Stats.TotalMassKg > 0.f ? FMath::Min(MotorForce, GripForce) / Stats.TotalMassKg : 0.f;
	}

	if (Weapon)
	{
		Stats.WeaponDamage = Weapon->WeaponDamage * FMath::Min(WeaponPowerFraction, 1.25f);
	}

	if (Power && Stats.PowerDrawWatts > 0.f)
	{
		Stats.RuntimeMinutes = Power->CapacityWh / Stats.PowerDrawWatts * 60.f;
		if (Stats.RuntimeMinutes < 3.f)
		{
			Stats.Warnings.Add(LOCTEXT("ShortRuntime", "The power core runs flat before a 3-minute match ends."));
		}
	}

	return Stats;
}

#undef LOCTEXT_NAMESPACE
