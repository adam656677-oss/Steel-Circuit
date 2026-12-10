#pragma once

#include "Bots/SCBotTypes.h"
#include "CoreMinimal.h"

/** Where a hit lands, from the defender's point of view. Picks which parts take the damage. */
enum class ESCHitZone : uint8
{
	Front,
	Side,
	Rear,
	/** Overheads, flips landing, hammers. */
	Top
};

/** How much work the bot needs between fights (GDD section 11: damage carries over). */
enum class ESCRepairDepth : uint8
{
	None,
	Light,
	Heavy
};

struct STEELCIRCUIT_API FSCPartHealth
{
	bool bPresent = false;
	float Max = 0.f;
	float Current = 0.f;

	float Fraction() const { return Max > 0.f ? FMath::Clamp(Current / Max, 0.f, 1.f) : 0.f; }
	bool IsDisabled() const { return bPresent && Current <= 0.f; }
	bool IsWorking() const { return bPresent && Current > 0.f; }
};

/** What one hit did, for sparks, smoke and the HUD. */
struct STEELCIRCUIT_API FSCDamageReport
{
	float Total = 0.f;
	float PerPart[6] = { 0.f, 0.f, 0.f, 0.f, 0.f, 0.f };
	/** Parts this hit knocked out. */
	TArray<ESCPartSlot> NewlyDisabled;
	bool bKnockedOut = false;
};

/**
 * Per-part durability. Every hit is split over the parts the zone exposes, reduced by armor,
 * and each part that reaches zero stops working: the drive slows, the weapon goes offline,
 * the assist code loses its controller. Pure logic, so it is unit-tested.
 */
class STEELCIRCUIT_API FSCDamageModel
{
public:
	static constexpr int32 NumSlots = 6;

	/** Durability of a part with none set in its data: heavier parts are tougher. */
	static float DefaultDurability(float MassKg) { return 30.f + 12.f * MassKg; }

	/** Share of a hit each slot takes, in ESCPartSlot order. Rows sum to 1. */
	static const float* ZoneShares(ESCHitZone Zone);

	void Init(const FSCBotLoadout& Loadout);

	/** Applies a hit of Damage (before armor) to Zone. */
	FSCDamageReport ApplyHit(float Damage, ESCHitZone Zone);

	/** Damage straight into one part, armor ignored (Overcharge backfire into the power core). */
	FSCDamageReport ApplyDirect(ESCPartSlot Slot, float Damage);

	const FSCPartHealth& GetPart(ESCPartSlot Slot) const { return Parts[static_cast<int32>(Slot)]; }

	/** Brings a part back up to at least Fraction of its durability (the Arena Workshop). Clears a knockout the repair undoes. */
	void Repair(ESCPartSlot Slot, float Fraction);

	/** Every part to full. */
	void RepairAll();

	/** Damage multiplier from armor: 50 / (50 + chassis rating + plate rating while the plate holds). */
	float ArmorFactor() const;

	/** Drive force multiplier. Damaged locomotion is slower; a dead power core starves it. */
	float DriveMultiplier() const;
	bool IsWeaponOnline() const;
	bool IsAssistOnline() const;
	bool IsKnockedOut() const;

	/** 0 to 1 over all present parts. */
	float TotalFraction() const;
	ESCRepairDepth RepairNeeded() const;

private:
	void Damage(int32 SlotIndex, float Amount, FSCDamageReport& Report);
	void Finish(FSCDamageReport& Report);

	FSCPartHealth Parts[NumSlots];
	float ChassisArmor = 0.f;
	float PlateArmor = 0.f;
	bool bKnockedOut = false;
};
