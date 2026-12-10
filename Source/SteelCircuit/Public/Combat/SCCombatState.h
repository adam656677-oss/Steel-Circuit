#pragma once

#include "Bots/SCBotTypes.h"
#include "Combat/SCMoveset.h"
#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Misc/Optional.h"

struct FSCCircuitResult;

/** Armor tier changes block and parry (GDD section 11). */
enum class ESCArmorTier : uint8
{
	None,
	/** Blocks less, rewards fast parries. */
	Light,
	/** Blocks more raw damage; slower block and a tighter parry window. */
	Heavy
};

/**
 * Everything the build, wiring and story feed into a fight. Made once per match from the bot,
 * and again whenever a part is disabled.
 */
struct STEELCIRCUIT_API FSCCombatProfile
{
	ESCWeaponArchetype Archetype = ESCWeaponArchetype::None;
	/** The weapon part's damage after wiring (GDD: a starved weapon circuit hits weaker). */
	float WeaponDamage = 10.f;

	ESCArmorTier Armor = ESCArmorTier::None;
	/** Frames after pressing block in which a hit is parried. */
	int32 ParryWindow = 8;
	/** Frames after pressing block before it is up. */
	int32 BlockStartup = 2;
	/** Multiplier on chip damage through a block. */
	float BlockFactor = 1.f;

	/** Heat shed per second. Good fusing sheds faster (GDD: well-fused raises the safe firing rate). */
	float HeatDissipation = 15.f;
	/** Overcharge active time multiplier: a well-wired bot holds it longer. */
	float OverchargeDuration = 1.f;
	/** Chance, 0 to 1, that Overcharge backfires. Poor wiring raises it. */
	float BackfireChance = 0.f;

	/** School League starts with a simplified moveset: no parries, two-hit strings (GDD section 11). */
	bool bAllowParry = true;
	int32 MaxChain = 3;

	/** Set by the damage model. */
	bool bWeaponOnline = true;
	bool bOverchargeOnline = true;

	static ESCArmorTier ArmorTierOf(const FSCBotLoadout& Loadout);

	static FSCCombatProfile Make(const FSCBotLoadout& Loadout, const FSCBotStats& Stats, const FSCCircuitResult& Circuit, bool bFullMoveset);
};

enum class ESCCombatPhase : uint8
{
	Idle,
	Startup,
	Active,
	Recovery,
	HitStun,
	BlockStun,
	/** Pinned by a clamp or saw. */
	Held,
	/** Overcharge blew up in the bot's face. */
	Backfire,
	/** Knocked out. */
	Disabled
};

/** An attack trying to land this frame. The bot pawn checks range and passes it to the target. */
struct STEELCIRCUIT_API FSCAttackHit
{
	ESCWeaponArchetype Archetype = ESCWeaponArchetype::None;
	int32 MoveIndex = INDEX_NONE;
	float Damage = 0.f;
	bool bOvercharge = false;

	const FSCMove* GetMove() const { return FSCMovesets::For(Archetype).Get(MoveIndex); }
};

enum class ESCHitOutcome : uint8
{
	Hit,
	Blocked,
	Parried,
	/** Nothing happened (already knocked out). */
	Ignored
};

struct STEELCIRCUIT_API FSCHitResult
{
	ESCHitOutcome Outcome = ESCHitOutcome::Ignored;
	/** Damage to route into the damage model, before armor. */
	float Damage = 0.f;
	/** Metres per second away from the attacker, and up. */
	float Knockback = 0.f;
	float Launch = 0.f;
	/** Frames the defender can't act. */
	int32 Stun = 0;
	bool bHeld = false;
};

/**
 * One bot's fighting state, stepped at a fixed 60 frames per second. Pure logic, no physics:
 * the pawn moves the bot, checks reach and routes damage; this decides what each button does,
 * when attacks can hit, and what a hit does to the bot it lands on.
 */
class STEELCIRCUIT_API FSCCombatState
{
public:
	static constexpr int32 FramesPerSecond = 60;
	/** A press this many frames before the bot can act still comes out. */
	static constexpr int32 BufferFrames = 8;
	/** Frames the attacker is stuck after being parried. */
	static constexpr int32 ParriedStun = 30;
	static constexpr int32 BackfireStun = 45;
	static constexpr float MaxHeat = 100.f;
	/** Heat at which the assist code's heat_critical event fires. */
	static constexpr float CriticalHeat = 80.f;
	/** After overheating, the breaker stays tripped this long and until heat falls to ResetHeat. */
	static constexpr int32 OverheatFrames = 120;
	static constexpr float ResetHeat = 40.f;
	static constexpr float MaxOvercharge = 100.f;

	void Init(const FSCCombatProfile& InProfile, int32 Seed = 1);

	/** Swaps in a new profile mid-fight, e.g. when the weapon is knocked out. */
	void SetProfile(const FSCCombatProfile& InProfile);
	const FSCCombatProfile& GetProfile() const { return Profile; }

	// Input -------------------------------------------------------------------

	void Press(ESCAttackButton Button);
	void SetBlockHeld(bool bHeld);

	// Assist code actions (GDD section 10) --------------------------------------

	/** Takes 40% less damage and half the knockback for a moment. */
	void Brace(float Seconds = 1.f);
	/** Dumps weapon heat at the cost of a short weapon pause. */
	void EmergencyVent();
	/** Pre-spins a spinner. */
	void SpinUp();

	// Stepping --------------------------------------------------------------

	/** Advances one frame. Returns true and fills OutHit when the current move is trying to land. */
	bool Step(FSCAttackHit& OutHit);

	/** This bot is hit. Decides block, parry or hit, applies stun and returns what the pawn should do. */
	FSCHitResult ReceiveHit(const FSCAttackHit& Hit);

	/** This bot's attack connected (hit or blocked): opens combo cancels and builds Overcharge. */
	void OnAttackConnected(const FSCHitResult& Result);

	/** This bot's attack was parried. */
	void OnParried();

	void Disable();

	/** Knocked silly by something that isn't the other bot (an arena hazard). No effect while knocked out. */
	void ApplyStun(int32 Frames);

	/** True once after an Overcharge backfire, so the pawn can apply the damage to the power core. */
	bool ConsumeBackfire();

	// State -----------------------------------------------------------------

	const FSCMoveset& GetMoveset() const;
	ESCCombatPhase GetPhase() const { return Phase; }
	int32 GetPhaseFrame() const { return PhaseFrame; }
	int32 GetMoveIndex() const { return MoveIndex; }
	const FSCMove* GetMove() const { return GetMoveset().Get(MoveIndex); }
	bool IsOvercharging() const { return bOvercharge; }
	/** Frames the current move stays active (Overcharge stretches it). */
	int32 GetActiveFrames() const;
	int32 GetFrame() const { return Frame; }

	float GetHeat() const { return Heat; }
	bool IsOverheated() const { return bOverheated; }
	bool IsWeaponLocked() const { return bOverheated || VentFrames > 0; }
	float GetOvercharge() const { return Overcharge; }
	bool IsOverchargeReady() const { return Overcharge >= MaxOvercharge && Profile.bOverchargeOnline; }
	float GetSpin() const { return Spin; }
	bool IsBraced() const { return BraceFrames > 0; }
	bool IsBlocking() const;
	bool IsBlockHeld() const { return bBlockHeld; }
	/** Can start a move or move freely (not attacking or stunned). */
	bool IsFree() const { return Phase == ESCCombatPhase::Idle; }
	bool IsStunned() const;
	/** True while the current move pins whoever it hit. */
	bool IsHolding() const;
	/** Forward lunge this frame, m/s. */
	float GetLunge() const;

private:
	bool TryStart(ESCAttackButton Button, bool bFromCancel);
	void StartMove(int32 Index, bool bIsOvercharge);
	bool CanCancel() const;
	void AddHeat(float Amount);
	void ToStun(ESCCombatPhase InPhase, int32 Frames);

	FSCCombatProfile Profile;
	FRandomStream Random;

	ESCCombatPhase Phase = ESCCombatPhase::Idle;
	int32 PhaseFrame = 0;
	int32 StunFrames = 0;
	int32 MoveIndex = INDEX_NONE;
	bool bOvercharge = false;
	bool bConnected = false;
	int32 NextHitFrame = 0;

	int32 Frame = 0;
	TOptional<ESCAttackButton> Buffered;
	int32 BufferedFrame = 0;

	bool bBlockHeld = false;
	int32 BlockPressFrame = -1000;
	int32 BlockReleaseFrame = -1000;
	bool bParryArmed = false;

	float Heat = 0.f;
	bool bOverheated = false;
	int32 OverheatTimer = 0;
	int32 VentFrames = 0;
	float Overcharge = 0.f;
	float Spin = 0.f;
	int32 BraceFrames = 0;
	bool bBackfired = false;
};
