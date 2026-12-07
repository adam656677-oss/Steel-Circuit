#include "Workshop/SCWorkshopTypes.h"

#include "Bots/SCBotPartDefinition.h"
#include "Bots/SCBotStatsLibrary.h"
#include "Circuit/SCCircuitSimulator.h"

#define LOCTEXT_NAMESPACE "SCWorkshop"

FVector FSCBotCosmetics::GetShape(ESCPartSlot Slot) const
{
	const FVector* Found = Shape.Find(Slot);
	return Found ? *Found : FVector::OneVector;
}

void FSCBotCosmetics::SetShape(ESCPartSlot Slot, const FVector& Scale)
{
	Shape.Add(Slot, FVector(
		FMath::Clamp(Scale.X, MinShape, MaxShape),
		FMath::Clamp(Scale.Y, MinShape, MaxShape),
		FMath::Clamp(Scale.Z, MinShape, MaxShape)));
}

bool FSCBuildBench::IsAvailable(const USCBotPartDefinition* Part, bool bNeonTrack)
{
	if (!Part)
	{
		return false;
	}
	switch (Part->League)
	{
	case ESCLeagueAvailability::SchoolOnly: return !bNeonTrack;
	case ESCLeagueAvailability::NeonOnly: return bNeonTrack;
	default: return true;
	}
}

TArray<USCBotPartDefinition*> FSCBuildBench::PartsForSlot(TConstArrayView<TObjectPtr<USCBotPartDefinition>> Catalog, ESCPartSlot Slot, bool bNeonTrack)
{
	TArray<USCBotPartDefinition*> Parts;
	for (USCBotPartDefinition* Part : Catalog)
	{
		if (Part && Part->Slot == Slot && IsAvailable(Part, bNeonTrack))
		{
			Parts.Add(Part);
		}
	}
	Parts.StableSort([](const USCBotPartDefinition& A, const USCBotPartDefinition& B) { return A.MassKg < B.MassKg; });
	return Parts;
}

FSCBotStats FSCBuildBench::ComputeStats(const FSCWorkshopBot& Bot)
{
	const FSCCircuitResult Wiring = USCCircuitSimulator::Simulate(Bot.Board);
	if (Wiring.bBattleReady)
	{
		return USCBotStatsLibrary::ComputeStats(Bot.Loadout, Wiring.DrivePowerFraction, Wiring.WeaponPowerFraction);
	}
	FSCBotStats Stats = USCBotStatsLibrary::ComputeStats(Bot.Loadout, 1.f, 1.f);
	Stats.Warnings.Add(LOCTEXT("NotWired", "The board isn't wired yet, so these numbers assume a clean circuit. Wiring decides how much of this you really get."));
	return Stats;
}

FSCBotStats FSCBuildBench::PreviewWith(const FSCWorkshopBot& Bot, USCBotPartDefinition* Part)
{
	if (!Part)
	{
		return ComputeStats(Bot);
	}
	FSCWorkshopBot Copy = Bot;
	Copy.Loadout.Parts.Add(Part->Slot, Part);
	return ComputeStats(Copy);
}

FText FSCBuildBench::SlotLabel(ESCPartSlot Slot)
{
	switch (Slot)
	{
	case ESCPartSlot::Chassis: return LOCTEXT("SlotChassis", "Chassis");
	case ESCPartSlot::Locomotion: return LOCTEXT("SlotLocomotion", "Drive");
	case ESCPartSlot::Armor: return LOCTEXT("SlotArmor", "Armor");
	case ESCPartSlot::Weapon: return LOCTEXT("SlotWeapon", "Weapon");
	case ESCPartSlot::PowerCore: return LOCTEXT("SlotPower", "Power core");
	case ESCPartSlot::Controller: return LOCTEXT("SlotController", "Controller");
	}
	return FText::GetEmpty();
}

#undef LOCTEXT_NAMESPACE
