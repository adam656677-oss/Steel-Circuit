#pragma once

#include "Bots/SCBotTypes.h"
#include "CoreMinimal.h"

/** The attack buttons (GDD section 11). Block and dash are held/tapped separately. */
enum class ESCAttackButton : uint8
{
	Light,
	Heavy,
	Special,
	Overcharge
};

/**
 * One attack. Frame counts are at 60 per second, the fighting-game convention, so Training Mode
 * can show real frame data: startup (until the first frame that can hit), active, recovery.
 */
struct STEELCIRCUIT_API FSCMove
{
	FName Id;
	FText Name;
	ESCAttackButton Button = ESCAttackButton::Light;

	/** The move this one follows in a combo string, or INDEX_NONE for an opener. */
	int32 ChainsFrom = INDEX_NONE;

	int32 Startup = 8;
	int32 Active = 3;
	int32 Recovery = 12;

	/** Multiplier on the weapon part's damage, per hit. */
	float Damage = 0.3f;
	/** Frames between hits while active; 0 means the move hits once. Flame and saw tick. */
	int32 HitInterval = 0;

	/** How far in front of the bot it reaches, in metres, and how wide an arc it covers. 360 hits all round. */
	float Reach = 0.7f;
	float ArcDegrees = 70.f;

	/** Push away and pop up, in metres per second. */
	float Knockback = 2.f;
	float Launch = 0.f;
	/** Forward burst during startup, metres per second. */
	float Lunge = 0.f;

	int32 HitStun = 16;
	int32 BlockStun = 10;
	/** Fraction of damage that still gets through a block. */
	float Chip = 0.1f;

	/** Weapon heat added when the move starts (0 to 100 scale). */
	float Heat = 5.f;

	/** Goes through blocks. Grabs work this way; a parry still beats them. */
	bool bUnblockable = false;
	/** Pins the target while active: clamp grabs, saw latches. */
	bool bHolds = false;
	/** Takes hits without flinching during startup and active frames. */
	bool bArmored = false;
	/** Damage depends on how fast the spinner is turning. */
	bool bUsesSpin = false;
	/** Spins the weapon up while active (spinner special). */
	bool bSpinsUp = false;

	int32 TotalFrames() const { return Startup + Active + Recovery; }

	/** Frames the attacker can act before the defender when the move connects on its first active frame. */
	int32 AdvantageOnHit() const { return HitStun - (Active - 1) - Recovery; }
	int32 AdvantageOnBlock() const { return BlockStun - (Active - 1) - Recovery; }
};

/** A weapon archetype's full move list: its own "character" in fighting-game terms. */
struct STEELCIRCUIT_API FSCMoveset
{
	ESCWeaponArchetype Archetype = ESCWeaponArchetype::None;
	FText Name;
	/** One line on how it plays, from the GDD. */
	FText Identity;
	TArray<FSCMove> Moves;
	int32 OverchargeMove = INDEX_NONE;

	const FSCMove* Get(int32 Index) const { return Moves.IsValidIndex(Index) ? &Moves[Index] : nullptr; }

	/** The move a button starts from neutral. */
	int32 FindOpener(ESCAttackButton Button) const;

	/**
	 * What Button does when pressed during move From: its combo follow-up if it has one.
	 * A light attack can also cancel into the heavy or special opener.
	 */
	int32 FindFollowUp(int32 From, ESCAttackButton Button) const;

	/** 1 for an opener, 2 for the hit after it, and so on. */
	int32 ChainLength(int32 Index) const;
};

class STEELCIRCUIT_API FSCMovesets
{
public:
	/** The moveset for an archetype. None gives a plain ram for a bot with no weapon. */
	static const FSCMoveset& For(ESCWeaponArchetype Archetype);

	/** Every archetype with a moveset, None excluded, in GDD order. */
	static TArray<ESCWeaponArchetype> AllArchetypes();
};
