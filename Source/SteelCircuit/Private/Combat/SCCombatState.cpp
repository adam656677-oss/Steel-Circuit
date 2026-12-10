#include "Combat/SCCombatState.h"

#include "Bots/SCBotPartDefinition.h"
#include "Circuit/SCCircuitTypes.h"

namespace
{
	/** Parrying needs a fresh press: block released at least this long before. Stops mashing. */
	constexpr int32 ParryRearmFrames = 12;
	constexpr int32 VentPauseFrames = 45;
	constexpr float SpinDecayPerSecond = 0.15f;
	constexpr float SpinUpPerSecond = 1.2f;
	constexpr float BraceDamage = 0.6f;
	constexpr float BraceKnockback = 0.5f;
	/** Overcharge meter gained per point of damage dealt and taken. */
	constexpr float MeterPerDamageDealt = 0.6f;
	constexpr float MeterPerDamageTaken = 0.4f;
	/** A hit or block opens a combo cancel until this much of the recovery has passed. */
	constexpr float CancelRecoveryFraction = 0.66f;
	constexpr int32 HeldGraceFrames = 4;
}

// ---------------------------------------------------------------------------
// Profile

ESCArmorTier FSCCombatProfile::ArmorTierOf(const FSCBotLoadout& Loadout)
{
	const USCBotPartDefinition* Armor = Loadout.GetPart(ESCPartSlot::Armor);
	if (!Armor)
	{
		return ESCArmorTier::None;
	}
	// Thick plate is heavy armour; skins and panels are light.
	return (Armor->ArmorRating >= 30.f || Armor->MassKg >= 3.f) ? ESCArmorTier::Heavy : ESCArmorTier::Light;
}

FSCCombatProfile FSCCombatProfile::Make(const FSCBotLoadout& Loadout, const FSCBotStats& Stats, const FSCCircuitResult& Circuit, bool bFullMoveset)
{
	FSCCombatProfile P;
	const USCBotPartDefinition* Weapon = Loadout.GetPart(ESCPartSlot::Weapon);
	P.Archetype = Weapon ? Weapon->Weapon : ESCWeaponArchetype::None;
	// A bot with no weapon still rams with its chassis.
	P.WeaponDamage = Weapon ? FMath::Max(Stats.WeaponDamage, 1.f) : FMath::Max(8.f, Stats.TotalMassKg * 0.8f);

	P.Armor = ArmorTierOf(Loadout);
	switch (P.Armor)
	{
	case ESCArmorTier::Heavy:
		P.ParryWindow = 4;
		P.BlockStartup = 5;
		P.BlockFactor = 0.5f;
		break;
	case ESCArmorTier::Light:
		P.ParryWindow = 8;
		P.BlockStartup = 2;
		P.BlockFactor = 1.f;
		break;
	default:
		P.ParryWindow = 10;
		P.BlockStartup = 2;
		P.BlockFactor = 1.5f;
		break;
	}

	// Wiring: fuse headroom sets how fast heat drains and how reliable Overcharge is.
	if (Circuit.bBattleReady)
	{
		const float Headroom = Circuit.FuseHeadroom;
		P.HeatDissipation = 10.f * FMath::Clamp(Headroom, 0.5f, 2.5f);
		P.OverchargeDuration = FMath::Clamp(Headroom / 1.65f, 0.6f, 1.4f);
		P.BackfireChance = FMath::Clamp((1.3f - Headroom) * 0.6f, 0.f, 0.35f);
	}
	else
	{
		P.HeatDissipation = 6.f;
		P.OverchargeDuration = 0.6f;
		P.BackfireChance = 0.5f;
	}

	P.bAllowParry = bFullMoveset;
	P.MaxChain = bFullMoveset ? 3 : 2;
	return P;
}

// ---------------------------------------------------------------------------
// Setup and input

void FSCCombatState::Init(const FSCCombatProfile& InProfile, int32 Seed)
{
	*this = FSCCombatState();
	Profile = InProfile;
	Random.Initialize(Seed);
}

void FSCCombatState::SetProfile(const FSCCombatProfile& InProfile)
{
	const bool bMovesetChanged = (InProfile.bWeaponOnline ? InProfile.Archetype : ESCWeaponArchetype::None)
		!= (Profile.bWeaponOnline ? Profile.Archetype : ESCWeaponArchetype::None);
	Profile = InProfile;
	if (bMovesetChanged && (Phase == ESCCombatPhase::Startup || Phase == ESCCombatPhase::Active || Phase == ESCCombatPhase::Recovery))
	{
		// The weapon died mid-swing: the swing stops.
		Phase = ESCCombatPhase::Idle;
		MoveIndex = INDEX_NONE;
		bOvercharge = false;
	}
}

const FSCMoveset& FSCCombatState::GetMoveset() const
{
	return FSCMovesets::For(Profile.bWeaponOnline ? Profile.Archetype : ESCWeaponArchetype::None);
}

void FSCCombatState::Press(ESCAttackButton Button)
{
	Buffered = Button;
	BufferedFrame = Frame;
}

void FSCCombatState::SetBlockHeld(bool bHeld)
{
	if (bHeld == bBlockHeld)
	{
		return;
	}
	bBlockHeld = bHeld;
	if (bHeld)
	{
		BlockPressFrame = Frame;
		bParryArmed = Frame - BlockReleaseFrame >= ParryRearmFrames;
	}
	else
	{
		BlockReleaseFrame = Frame;
		bParryArmed = false;
	}
}

void FSCCombatState::Brace(float Seconds)
{
	BraceFrames = FMath::Max(BraceFrames, FMath::RoundToInt(Seconds * FramesPerSecond));
}

void FSCCombatState::EmergencyVent()
{
	Heat = 0.f;
	bOverheated = false;
	OverheatTimer = 0;
	VentFrames = VentPauseFrames;
}

void FSCCombatState::SpinUp()
{
	if (Profile.Archetype == ESCWeaponArchetype::Spinner)
	{
		Spin = FMath::Max(Spin, 0.6f);
	}
}

// ---------------------------------------------------------------------------
// Stepping

bool FSCCombatState::Step(FSCAttackHit& OutHit)
{
	++Frame;
	const float Dt = 1.f / FramesPerSecond;

	// Timers
	Heat = FMath::Max(0.f, Heat - Profile.HeatDissipation * Dt);
	if (bOverheated)
	{
		if (--OverheatTimer <= 0 && Heat <= ResetHeat)
		{
			bOverheated = false;
		}
	}
	VentFrames = FMath::Max(0, VentFrames - 1);
	BraceFrames = FMath::Max(0, BraceFrames - 1);
	Spin = FMath::Max(0.f, Spin - SpinDecayPerSecond * Dt);
	if (Buffered.IsSet() && Frame - BufferedFrame > BufferFrames)
	{
		Buffered.Reset();
	}

	bool bHitThisFrame = false;
	const FSCMove* Move = GetMove();

	switch (Phase)
	{
	case ESCCombatPhase::Idle:
		if (Buffered.IsSet())
		{
			TryStart(*Buffered, false);
		}
		break;

	case ESCCombatPhase::Startup:
		if (!Move)
		{
			Phase = ESCCombatPhase::Idle;
			break;
		}
		if (++PhaseFrame <= Move->Startup)
		{
			break;
		}
		Phase = ESCCombatPhase::Active;
		PhaseFrame = 0;
		NextHitFrame = 0;
		// Falls through: the first active frame is this frame.
		[[fallthrough]];

	case ESCCombatPhase::Active:
		if (!Move)
		{
			Phase = ESCCombatPhase::Idle;
			break;
		}
		if (Move->bSpinsUp)
		{
			Spin = FMath::Min(1.f, Spin + SpinUpPerSecond * Dt);
		}
		if (Move->Reach > 0.f && Move->Damage > 0.f)
		{
			const bool bMultiHit = Move->HitInterval > 0;
			if ((bMultiHit && PhaseFrame >= NextHitFrame) || (!bMultiHit && !bConnected))
			{
				OutHit.Archetype = Profile.bWeaponOnline ? Profile.Archetype : ESCWeaponArchetype::None;
				OutHit.MoveIndex = MoveIndex;
				OutHit.bOvercharge = bOvercharge;
				float SpinFactor = 1.f;
				if (Move->bUsesSpin)
				{
					SpinFactor = 0.4f + 0.6f * Spin;
				}
				OutHit.Damage = Move->Damage * Profile.WeaponDamage * SpinFactor;
				bHitThisFrame = true;
				if (bMultiHit)
				{
					NextHitFrame = PhaseFrame + Move->HitInterval;
				}
			}
		}
		if (++PhaseFrame >= GetActiveFrames())
		{
			Phase = ESCCombatPhase::Recovery;
			PhaseFrame = 0;
		}
		break;

	case ESCCombatPhase::Recovery:
		if (!Move || ++PhaseFrame >= Move->Recovery)
		{
			Phase = ESCCombatPhase::Idle;
			MoveIndex = INDEX_NONE;
			bOvercharge = false;
		}
		break;

	case ESCCombatPhase::HitStun:
	case ESCCombatPhase::BlockStun:
	case ESCCombatPhase::Held:
	case ESCCombatPhase::Backfire:
		if (--StunFrames <= 0)
		{
			Phase = ESCCombatPhase::Idle;
		}
		break;

	case ESCCombatPhase::Disabled:
		break;
	}

	// Combo cancels: a connected attack can chain into the next one.
	if (!bHitThisFrame && Buffered.IsSet() && CanCancel())
	{
		TryStart(*Buffered, true);
	}
	return bHitThisFrame;
}

bool FSCCombatState::CanCancel() const
{
	const FSCMove* Move = GetMove();
	if (!Move || !bConnected || bOvercharge)
	{
		return false;
	}
	if (Phase == ESCCombatPhase::Active)
	{
		return true;
	}
	return Phase == ESCCombatPhase::Recovery && PhaseFrame <= FMath::CeilToInt(Move->Recovery * CancelRecoveryFraction);
}

bool FSCCombatState::TryStart(ESCAttackButton Button, bool bFromCancel)
{
	const FSCMoveset& Set = GetMoveset();
	if (IsWeaponLocked() && Profile.bWeaponOnline)
	{
		// Breaker tripped or venting: the weapon won't fire. Leave the press buffered.
		return false;
	}

	if (Button == ESCAttackButton::Overcharge)
	{
		if (bFromCancel || !IsOverchargeReady())
		{
			Buffered.Reset();
			return false;
		}
		Buffered.Reset();
		Overcharge = 0.f;
		if (Random.FRand() < Profile.BackfireChance)
		{
			bBackfired = true;
			MoveIndex = INDEX_NONE;
			ToStun(ESCCombatPhase::Backfire, BackfireStun);
			return false;
		}
		StartMove(Set.OverchargeMove, true);
		return true;
	}

	int32 Index = INDEX_NONE;
	if (bFromCancel)
	{
		Index = Set.FindFollowUp(MoveIndex, Button);
		if (Index == INDEX_NONE || Set.ChainLength(MoveIndex) + 1 > Profile.MaxChain)
		{
			return false;
		}
	}
	else
	{
		Index = Set.FindOpener(Button);
	}
	if (Index == INDEX_NONE)
	{
		Buffered.Reset();
		return false;
	}
	Buffered.Reset();
	StartMove(Index, false);
	return true;
}

void FSCCombatState::StartMove(int32 Index, bool bIsOvercharge)
{
	const FSCMove* Move = GetMoveset().Get(Index);
	if (!Move)
	{
		return;
	}
	MoveIndex = Index;
	bOvercharge = bIsOvercharge;
	bConnected = false;
	Phase = ESCCombatPhase::Startup;
	// The frame a move starts on is its first startup frame, so the first active frame is Startup + 1.
	PhaseFrame = 1;
	NextHitFrame = 0;
	AddHeat(Move->Heat);
}

void FSCCombatState::AddHeat(float Amount)
{
	Heat = FMath::Min(MaxHeat, Heat + Amount);
	if (Heat >= MaxHeat && !bOverheated)
	{
		bOverheated = true;
		OverheatTimer = OverheatFrames;
	}
}

int32 FSCCombatState::GetActiveFrames() const
{
	const FSCMove* Move = GetMove();
	if (!Move)
	{
		return 0;
	}
	return bOvercharge ? FMath::Max(1, FMath::RoundToInt(Move->Active * Profile.OverchargeDuration)) : Move->Active;
}

// ---------------------------------------------------------------------------
// Hits

bool FSCCombatState::IsBlocking() const
{
	if (!bBlockHeld || !(Phase == ESCCombatPhase::Idle || Phase == ESCCombatPhase::BlockStun))
	{
		return false;
	}
	return Phase == ESCCombatPhase::BlockStun || Frame - BlockPressFrame >= Profile.BlockStartup;
}

bool FSCCombatState::IsStunned() const
{
	return Phase == ESCCombatPhase::HitStun || Phase == ESCCombatPhase::BlockStun || Phase == ESCCombatPhase::Held
		|| Phase == ESCCombatPhase::Backfire || Phase == ESCCombatPhase::Disabled;
}

bool FSCCombatState::IsHolding() const
{
	const FSCMove* Move = GetMove();
	return Move && Move->bHolds && Phase == ESCCombatPhase::Active && bConnected;
}

float FSCCombatState::GetLunge() const
{
	const FSCMove* Move = GetMove();
	return Move && Phase == ESCCombatPhase::Startup ? Move->Lunge : 0.f;
}

void FSCCombatState::ToStun(ESCCombatPhase InPhase, int32 Frames)
{
	Phase = InPhase;
	StunFrames = FMath::Max(1, Frames);
	PhaseFrame = 0;
	if (InPhase != ESCCombatPhase::Backfire)
	{
		MoveIndex = INDEX_NONE;
		bOvercharge = false;
	}
}

FSCHitResult FSCCombatState::ReceiveHit(const FSCAttackHit& Hit)
{
	FSCHitResult Result;
	const FSCMove* Move = Hit.GetMove();
	if (Phase == ESCCombatPhase::Disabled || !Move)
	{
		return Result;
	}

	const float BraceMult = IsBraced() ? BraceDamage : 1.f;
	const float BraceKb = IsBraced() ? BraceKnockback : 1.f;

	// Parry: block pressed fresh, just before the hit. Beats everything, grabs included.
	const bool bParryTiming = bBlockHeld && bParryArmed && Frame - BlockPressFrame <= Profile.ParryWindow
		&& (Phase == ESCCombatPhase::Idle || Phase == ESCCombatPhase::BlockStun);
	if (Profile.bAllowParry && bParryTiming)
	{
		Result.Outcome = ESCHitOutcome::Parried;
		bParryArmed = false;
		Overcharge = FMath::Min(MaxOvercharge, Overcharge + 8.f);
		return Result;
	}

	if (IsBlocking() && !Move->bUnblockable)
	{
		Result.Outcome = ESCHitOutcome::Blocked;
		Result.Damage = Hit.Damage * Move->Chip * Profile.BlockFactor * BraceMult;
		Result.Knockback = Move->Knockback * 0.5f * BraceKb;
		Result.Stun = Move->BlockStun;
		ToStun(ESCCombatPhase::BlockStun, Result.Stun);
		Overcharge = FMath::Min(MaxOvercharge, Overcharge + Result.Damage * MeterPerDamageTaken);
		return Result;
	}

	Result.Outcome = ESCHitOutcome::Hit;
	Result.Damage = Hit.Damage * BraceMult;
	Overcharge = FMath::Min(MaxOvercharge, Overcharge + Result.Damage * MeterPerDamageTaken);

	// Armored moves (hammer overhead, Overcharge) soak the hit and keep going.
	const FSCMove* Own = GetMove();
	if (Own && Own->bArmored && (Phase == ESCCombatPhase::Startup || Phase == ESCCombatPhase::Active))
	{
		return Result;
	}

	Result.Knockback = Move->Knockback * BraceKb;
	Result.Launch = Move->Launch * BraceKb;
	if (Move->bHolds)
	{
		Result.bHeld = true;
		Result.Stun = FMath::Max(Move->HitInterval + HeldGraceFrames, Move->HitStun);
		ToStun(ESCCombatPhase::Held, Result.Stun);
	}
	else
	{
		Result.Stun = Move->HitStun;
		ToStun(ESCCombatPhase::HitStun, Result.Stun);
	}
	return Result;
}

void FSCCombatState::OnAttackConnected(const FSCHitResult& Result)
{
	if (Result.Outcome != ESCHitOutcome::Hit && Result.Outcome != ESCHitOutcome::Blocked)
	{
		return;
	}
	bConnected = true;
	if (!bOvercharge)
	{
		Overcharge = FMath::Min(MaxOvercharge, Overcharge + Result.Damage * MeterPerDamageDealt);
	}
	const FSCMove* Move = GetMove();
	if (Move && Move->bUsesSpin)
	{
		// Momentum goes into the target.
		Spin = FMath::Max(0.f, Spin - 0.5f);
	}
}

void FSCCombatState::OnParried()
{
	ToStun(ESCCombatPhase::HitStun, ParriedStun);
}

void FSCCombatState::Disable()
{
	Phase = ESCCombatPhase::Disabled;
	MoveIndex = INDEX_NONE;
	bOvercharge = false;
}

void FSCCombatState::ApplyStun(int32 Frames)
{
	if (Phase == ESCCombatPhase::Disabled || Frames <= 0)
	{
		return;
	}
	ToStun(ESCCombatPhase::HitStun, Frames);
}

bool FSCCombatState::ConsumeBackfire()
{
	const bool bWas = bBackfired;
	bBackfired = false;
	return bWas;
}
