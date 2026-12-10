#include "Combat/SCDamageModel.h"

#include "Bots/SCBotPartDefinition.h"

namespace
{
	constexpr int32 ChassisIndex = static_cast<int32>(ESCPartSlot::Chassis);
	constexpr int32 LocoIndex = static_cast<int32>(ESCPartSlot::Locomotion);
	constexpr int32 ArmorIndex = static_cast<int32>(ESCPartSlot::Armor);
	constexpr int32 WeaponIndex = static_cast<int32>(ESCPartSlot::Weapon);
	constexpr int32 PowerIndex = static_cast<int32>(ESCPartSlot::PowerCore);
	constexpr int32 ControllerIndex = static_cast<int32>(ESCPartSlot::Controller);

	// Chassis, Locomotion, Armor, Weapon, PowerCore, Controller
	constexpr float FrontShares[6] = { 0.25f, 0.10f, 0.40f, 0.25f, 0.00f, 0.00f };
	constexpr float SideShares[6] = { 0.25f, 0.35f, 0.30f, 0.05f, 0.05f, 0.00f };
	constexpr float RearShares[6] = { 0.25f, 0.30f, 0.15f, 0.00f, 0.20f, 0.10f };
	constexpr float TopShares[6] = { 0.20f, 0.05f, 0.30f, 0.10f, 0.20f, 0.15f };

	constexpr float ArmorScale = 50.f;
	constexpr float DisabledDrive = 0.15f;
	constexpr float DeadPowerDrive = 0.35f;
}

const float* FSCDamageModel::ZoneShares(ESCHitZone Zone)
{
	switch (Zone)
	{
	case ESCHitZone::Side: return SideShares;
	case ESCHitZone::Rear: return RearShares;
	case ESCHitZone::Top: return TopShares;
	default: return FrontShares;
	}
}

void FSCDamageModel::Init(const FSCBotLoadout& Loadout)
{
	*this = FSCDamageModel();
	for (int32 i = 0; i < NumSlots; ++i)
	{
		const USCBotPartDefinition* Part = Loadout.GetPart(static_cast<ESCPartSlot>(i));
		if (!Part)
		{
			continue;
		}
		FSCPartHealth& H = Parts[i];
		H.bPresent = true;
		H.Max = Part->Durability > 0.f ? Part->Durability : DefaultDurability(Part->MassKg);
		H.Current = H.Max;
	}
	const USCBotPartDefinition* Chassis = Loadout.GetPart(ESCPartSlot::Chassis);
	const USCBotPartDefinition* Plate = Loadout.GetPart(ESCPartSlot::Armor);
	ChassisArmor = Chassis ? Chassis->ArmorRating : 0.f;
	PlateArmor = Plate ? Plate->ArmorRating : 0.f;
}

float FSCDamageModel::ArmorFactor() const
{
	const float Plate = Parts[ArmorIndex].IsWorking() ? PlateArmor : 0.f;
	return ArmorScale / (ArmorScale + FMath::Max(0.f, ChassisArmor + Plate));
}

FSCDamageReport FSCDamageModel::ApplyHit(float Amount, ESCHitZone Zone)
{
	FSCDamageReport Report;
	if (bKnockedOut || Amount <= 0.f)
	{
		return Report;
	}
	const float Total = Amount * ArmorFactor();
	const float* Shares = ZoneShares(Zone);

	// Shares for missing or already-dead parts go into the chassis.
	float ToChassis = 0.f;
	for (int32 i = 0; i < NumSlots; ++i)
	{
		const float Share = Total * Shares[i];
		if (i == ChassisIndex || !Parts[i].IsWorking())
		{
			ToChassis += Share;
		}
		else
		{
			Damage(i, Share, Report);
		}
	}
	Damage(ChassisIndex, ToChassis, Report);
	Finish(Report);
	return Report;
}

FSCDamageReport FSCDamageModel::ApplyDirect(ESCPartSlot Slot, float Amount)
{
	FSCDamageReport Report;
	if (bKnockedOut || Amount <= 0.f)
	{
		return Report;
	}
	const int32 Index = static_cast<int32>(Slot);
	Damage(Parts[Index].IsWorking() ? Index : ChassisIndex, Amount, Report);
	Finish(Report);
	return Report;
}

void FSCDamageModel::Damage(int32 SlotIndex, float Amount, FSCDamageReport& Report)
{
	FSCPartHealth& H = Parts[SlotIndex];
	if (!H.bPresent || Amount <= 0.f)
	{
		return;
	}
	const bool bWasWorking = H.IsWorking();
	const float Dealt = FMath::Min(Amount, FMath::Max(0.f, H.Current));
	H.Current = FMath::Max(0.f, H.Current - Amount);
	Report.PerPart[SlotIndex] += Dealt;
	Report.Total += Dealt;
	if (bWasWorking && H.IsDisabled())
	{
		Report.NewlyDisabled.Add(static_cast<ESCPartSlot>(SlotIndex));
	}
}

void FSCDamageModel::Finish(FSCDamageReport& Report)
{
	if (!bKnockedOut && IsKnockedOut())
	{
		bKnockedOut = true;
		Report.bKnockedOut = true;
	}
}

void FSCDamageModel::Repair(ESCPartSlot Slot, float Fraction)
{
	FSCPartHealth& H = Parts[static_cast<int32>(Slot)];
	if (!H.bPresent)
	{
		return;
	}
	H.Current = FMath::Max(H.Current, H.Max * FMath::Clamp(Fraction, 0.f, 1.f));
	bKnockedOut = false;
	bKnockedOut = IsKnockedOut();
}

void FSCDamageModel::RepairAll()
{
	for (FSCPartHealth& H : Parts)
	{
		H.Current = H.Max;
	}
	bKnockedOut = false;
}

float FSCDamageModel::DriveMultiplier() const
{
	const FSCPartHealth& Loco = Parts[LocoIndex];
	float Mult = 1.f;
	if (Loco.bPresent)
	{
		Mult = Loco.IsWorking() ? 0.6f + 0.4f * Loco.Fraction() : DisabledDrive;
	}
	if (Parts[PowerIndex].IsDisabled())
	{
		Mult *= DeadPowerDrive;
	}
	return Mult;
}

bool FSCDamageModel::IsWeaponOnline() const
{
	return Parts[WeaponIndex].IsWorking() && !Parts[PowerIndex].IsDisabled();
}

bool FSCDamageModel::IsAssistOnline() const
{
	return Parts[ControllerIndex].IsWorking();
}

bool FSCDamageModel::IsKnockedOut() const
{
	if (bKnockedOut)
	{
		return true;
	}
	if (Parts[ChassisIndex].IsDisabled())
	{
		return true;
	}
	// Can't move and can't fight: the referee calls it.
	const bool bDriveDead = !Parts[LocoIndex].IsWorking();
	const bool bWeaponDead = !Parts[WeaponIndex].IsWorking();
	return Parts[LocoIndex].bPresent && Parts[WeaponIndex].bPresent && bDriveDead && bWeaponDead;
}

float FSCDamageModel::TotalFraction() const
{
	float Max = 0.f;
	float Cur = 0.f;
	for (const FSCPartHealth& H : Parts)
	{
		if (H.bPresent)
		{
			Max += H.Max;
			Cur += FMath::Max(0.f, H.Current);
		}
	}
	return Max > 0.f ? Cur / Max : 0.f;
}

ESCRepairDepth FSCDamageModel::RepairNeeded() const
{
	bool bAnyDisabled = false;
	bool bAnyDamage = false;
	for (const FSCPartHealth& H : Parts)
	{
		bAnyDisabled |= H.IsDisabled();
		bAnyDamage |= H.bPresent && H.Current < H.Max;
	}
	if (bAnyDisabled || TotalFraction() < 0.5f)
	{
		return ESCRepairDepth::Heavy;
	}
	return bAnyDamage ? ESCRepairDepth::Light : ESCRepairDepth::None;
}
