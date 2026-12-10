#include "Bots/SCBotPartDefinition.h"
#include "Circuit/SCCircuitTypes.h"
#include "Combat/SCCombatState.h"
#include "Combat/SCDamageModel.h"
#include "Combat/SCMoveset.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#define SC_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace SCCombatTests
{
	FSCCombatProfile Profile(ESCWeaponArchetype Archetype, ESCArmorTier Armor = ESCArmorTier::Light)
	{
		FSCCombatProfile P;
		P.Archetype = Archetype;
		P.WeaponDamage = 20.f;
		P.Armor = Armor;
		P.ParryWindow = Armor == ESCArmorTier::Heavy ? 4 : 8;
		P.BlockStartup = Armor == ESCArmorTier::Heavy ? 5 : 2;
		P.BlockFactor = Armor == ESCArmorTier::Heavy ? 0.5f : 1.f;
		P.HeatDissipation = 0.f;
		P.BackfireChance = 0.f;
		return P;
	}

	/** Steps until the state emits an attack. Returns the step count, or -1. */
	int32 StepUntilHit(FSCCombatState& State, FSCAttackHit& Out, int32 Limit = 200)
	{
		for (int32 i = 1; i <= Limit; ++i)
		{
			if (State.Step(Out))
			{
				return i;
			}
		}
		return -1;
	}

	void StepN(FSCCombatState& State, int32 N)
	{
		FSCAttackHit Ignored;
		for (int32 i = 0; i < N; ++i)
		{
			State.Step(Ignored);
		}
	}

	FSCAttackHit HitOf(ESCWeaponArchetype Archetype, int32 MoveIndex, float Damage = 10.f)
	{
		FSCAttackHit Hit;
		Hit.Archetype = Archetype;
		Hit.MoveIndex = MoveIndex;
		Hit.Damage = Damage;
		return Hit;
	}

	USCBotPartDefinition* Part(ESCPartSlot Slot, float Durability, float ArmorRating = 0.f, float MassKg = 1.f)
	{
		USCBotPartDefinition* P = NewObject<USCBotPartDefinition>();
		P->Slot = Slot;
		P->Durability = Durability;
		P->ArmorRating = ArmorRating;
		P->MassKg = MassKg;
		return P;
	}

	FSCBotLoadout FullLoadout(float PlateRating)
	{
		FSCBotLoadout L;
		L.Parts.Add(ESCPartSlot::Chassis, Part(ESCPartSlot::Chassis, 100.f));
		L.Parts.Add(ESCPartSlot::Locomotion, Part(ESCPartSlot::Locomotion, 100.f));
		L.Parts.Add(ESCPartSlot::Armor, Part(ESCPartSlot::Armor, 100.f, PlateRating));
		L.Parts.Add(ESCPartSlot::Weapon, Part(ESCPartSlot::Weapon, 100.f));
		L.Parts.Add(ESCPartSlot::PowerCore, Part(ESCPartSlot::PowerCore, 100.f));
		L.Parts.Add(ESCPartSlot::Controller, Part(ESCPartSlot::Controller, 100.f));
		return L;
	}
}

using namespace SCCombatTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCCombatMovesetsTest, "SteelCircuit.Combat.Movesets", SC_TEST_FLAGS)
bool FSCCombatMovesetsTest::RunTest(const FString& Parameters)
{
	TArray<ESCWeaponArchetype> All = FSCMovesets::AllArchetypes();
	TestEqual(TEXT("six weapon archetypes"), All.Num(), 6);
	All.Add(ESCWeaponArchetype::None);

	for (ESCWeaponArchetype A : All)
	{
		const FSCMoveset& Set = FSCMovesets::For(A);
		const FString Name = Set.Name.ToString();
		TestEqual(*FString::Printf(TEXT("%s: archetype matches"), *Name), Set.Archetype, A);
		for (ESCAttackButton B : { ESCAttackButton::Light, ESCAttackButton::Heavy, ESCAttackButton::Special, ESCAttackButton::Overcharge })
		{
			TestTrue(*FString::Printf(TEXT("%s: has an opener for button %d"), *Name, static_cast<int32>(B)), Set.FindOpener(B) != INDEX_NONE);
		}
		TestEqual(*FString::Printf(TEXT("%s: Overcharge opener is the Overcharge move"), *Name), Set.FindOpener(ESCAttackButton::Overcharge), Set.OverchargeMove);
		TestTrue(*FString::Printf(TEXT("%s: has a light string"), *Name), Set.FindFollowUp(Set.FindOpener(ESCAttackButton::Light), ESCAttackButton::Light) != INDEX_NONE);
		for (const FSCMove& M : Set.Moves)
		{
			TestTrue(*FString::Printf(TEXT("%s: %s has frames"), *Name, *M.Id.ToString()), M.Startup > 0 && M.Active > 0 && M.Recovery > 0);
			TestTrue(*FString::Printf(TEXT("%s: %s chain is valid"), *Name, *M.Id.ToString()), M.ChainsFrom == INDEX_NONE || Set.Moves.IsValidIndex(M.ChainsFrom));
		}
	}

	const FSCMoveset& Hammer = FSCMovesets::For(ESCWeaponArchetype::Hammer);
	const int32 Tap = Hammer.FindOpener(ESCAttackButton::Light);
	const int32 Double = Hammer.FindFollowUp(Tap, ESCAttackButton::Light);
	TestTrue(TEXT("Hammer light string is Knuckle Tap, Double Tap"), Double != INDEX_NONE && Hammer.Moves[Double].Id == FName(TEXT("Ham_Double")));
	TestEqual(TEXT("a light cancels into the heavy opener"), Hammer.FindFollowUp(Tap, ESCAttackButton::Heavy), Hammer.FindOpener(ESCAttackButton::Heavy));
	TestEqual(TEXT("a heavy does not chain"), Hammer.FindFollowUp(Hammer.FindOpener(ESCAttackButton::Heavy), ESCAttackButton::Light), INDEX_NONE);
	TestEqual(TEXT("chain length counts the string"), Hammer.ChainLength(Double), 2);
	TestEqual(TEXT("Overcharge does not chain"), Hammer.FindFollowUp(Tap, ESCAttackButton::Overcharge), INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCCombatFrameTimingTest, "SteelCircuit.Combat.FrameTiming", SC_TEST_FLAGS)
bool FSCCombatFrameTimingTest::RunTest(const FString& Parameters)
{
	const FSCMoveset& Hammer = FSCMovesets::For(ESCWeaponArchetype::Hammer);
	const FSCMove& Tap = Hammer.Moves[Hammer.FindOpener(ESCAttackButton::Light)];

	FSCCombatState S;
	S.Init(Profile(ESCWeaponArchetype::Hammer));
	S.Press(ESCAttackButton::Light);
	FSCAttackHit Hit;
	const int32 HitFrame = StepUntilHit(S, Hit);
	TestEqual(TEXT("the first active frame is Startup + 1"), HitFrame, Tap.Startup + 1);
	TestEqual(TEXT("hit carries the move"), Hit.MoveIndex, Hammer.FindOpener(ESCAttackButton::Light));
	TestEqual(TEXT("damage is move damage times weapon damage"), Hit.Damage, Tap.Damage * 20.f, 0.001f);

	// A single-hit move keeps trying until it connects, then stops.
	FSCAttackHit Again;
	TestTrue(TEXT("still trying on the next active frame"), S.Step(Again));
	S.OnAttackConnected(FSCHitResult{ ESCHitOutcome::Hit, Hit.Damage });
	TestFalse(TEXT("no second attempt after connecting"), S.Step(Again));

	// It ends exactly TotalFrames after starting.
	int32 Frames = HitFrame + 2;
	while (!S.IsFree() && Frames < 200)
	{
		S.Step(Again);
		++Frames;
	}
	TestEqual(TEXT("move lasts Startup + Active + Recovery frames"), Frames, Tap.TotalFrames());

	// A press within the buffer comes out; an older one doesn't.
	S.Init(Profile(ESCWeaponArchetype::Hammer));
	S.Press(ESCAttackButton::Heavy);
	StepN(S, 3);
	TestEqual(TEXT("buffered press starts the move"), S.GetMoveIndex(), Hammer.FindOpener(ESCAttackButton::Heavy));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCCombatChainsTest, "SteelCircuit.Combat.Chains", SC_TEST_FLAGS)
bool FSCCombatChainsTest::RunTest(const FString& Parameters)
{
	const FSCMoveset& Spinner = FSCMovesets::For(ESCWeaponArchetype::Spinner);
	const int32 Tap = Spinner.FindOpener(ESCAttackButton::Light);
	const int32 Sweep = Spinner.FindFollowUp(Tap, ESCAttackButton::Light);
	const int32 Whirl = Spinner.FindFollowUp(Sweep, ESCAttackButton::Light);

	// Whiffed: no cancel. The press stays buffered and dies before recovery ends.
	FSCCombatState S;
	S.Init(Profile(ESCWeaponArchetype::Spinner));
	S.Press(ESCAttackButton::Light);
	FSCAttackHit Hit;
	StepUntilHit(S, Hit);
	S.Press(ESCAttackButton::Light);
	StepN(S, 2);
	TestEqual(TEXT("a whiff does not chain"), S.GetMoveIndex(), Tap);

	// Connected: cancels into the next hit of the string.
	S.Init(Profile(ESCWeaponArchetype::Spinner));
	S.Press(ESCAttackButton::Light);
	StepUntilHit(S, Hit);
	S.OnAttackConnected(FSCHitResult{ ESCHitOutcome::Hit, 5.f });
	S.Press(ESCAttackButton::Light);
	StepN(S, 1);
	TestEqual(TEXT("a connected tap chains into Sweep"), S.GetMoveIndex(), Sweep);
	StepUntilHit(S, Hit);
	S.OnAttackConnected(FSCHitResult{ ESCHitOutcome::Blocked, 1.f });
	S.Press(ESCAttackButton::Light);
	StepN(S, 1);
	TestEqual(TEXT("a blocked hit still chains"), S.GetMoveIndex(), Whirl);

	// School League: strings stop at two hits.
	FSCCombatProfile Day = Profile(ESCWeaponArchetype::Spinner);
	Day.MaxChain = 2;
	S.Init(Day);
	S.Press(ESCAttackButton::Light);
	StepUntilHit(S, Hit);
	S.OnAttackConnected(FSCHitResult{ ESCHitOutcome::Hit, 5.f });
	S.Press(ESCAttackButton::Light);
	StepN(S, 1);
	StepUntilHit(S, Hit);
	S.OnAttackConnected(FSCHitResult{ ESCHitOutcome::Hit, 5.f });
	S.Press(ESCAttackButton::Light);
	StepN(S, 1);
	TestEqual(TEXT("the simplified moveset stops at two hits"), S.GetMoveIndex(), Sweep);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCCombatBlockParryTest, "SteelCircuit.Combat.BlockParry", SC_TEST_FLAGS)
bool FSCCombatBlockParryTest::RunTest(const FString& Parameters)
{
	const FSCMoveset& Hammer = FSCMovesets::For(ESCWeaponArchetype::Hammer);
	const int32 TapIndex = Hammer.FindOpener(ESCAttackButton::Light);
	const FSCMove& Tap = Hammer.Moves[TapIndex];
	const FSCAttackHit TapHit = HitOf(ESCWeaponArchetype::Hammer, TapIndex, 10.f);

	FSCCombatState D;
	D.Init(Profile(ESCWeaponArchetype::Saw));
	FSCHitResult R = D.ReceiveHit(TapHit);
	TestEqual(TEXT("open: hit"), R.Outcome, ESCHitOutcome::Hit);
	TestEqual(TEXT("open: full damage"), R.Damage, 10.f, 0.001f);
	TestEqual(TEXT("open: hit stun"), R.Stun, Tap.HitStun);
	TestEqual(TEXT("open: stunned"), D.GetPhase(), ESCCombatPhase::HitStun);
	StepN(D, Tap.HitStun);
	TestTrue(TEXT("free after the stun"), D.IsFree());

	// Fresh press right before the hit: parry.
	D.Init(Profile(ESCWeaponArchetype::Saw));
	D.SetBlockHeld(true);
	StepN(D, 3);
	TestEqual(TEXT("fresh press: parried"), D.ReceiveHit(TapHit).Outcome, ESCHitOutcome::Parried);

	// Held block: blocked, chip damage.
	StepN(D, 30);
	R = D.ReceiveHit(TapHit);
	TestEqual(TEXT("held: blocked"), R.Outcome, ESCHitOutcome::Blocked);
	TestEqual(TEXT("held: chip damage"), R.Damage, 10.f * Tap.Chip, 0.001f);

	// Mashing block doesn't parry: a release re-arms only after a pause.
	D.SetBlockHeld(false);
	StepN(D, 3);
	D.SetBlockHeld(true);
	StepN(D, 3);
	TestEqual(TEXT("mashed press: blocked, not parried"), D.ReceiveHit(TapHit).Outcome, ESCHitOutcome::Blocked);

	// Heavy armor: tighter parry window, slower block, half the chip.
	D.Init(Profile(ESCWeaponArchetype::Saw, ESCArmorTier::Heavy));
	D.SetBlockHeld(true);
	StepN(D, 6);
	R = D.ReceiveHit(TapHit);
	TestEqual(TEXT("heavy armor: 6 frames is too late to parry"), R.Outcome, ESCHitOutcome::Blocked);
	TestEqual(TEXT("heavy armor: half chip"), R.Damage, 10.f * Tap.Chip * 0.5f, 0.001f);
	TestEqual(TEXT("light armor would parry at 6 frames"), [&] {
		FSCCombatState L;
		L.Init(Profile(ESCWeaponArchetype::Saw, ESCArmorTier::Light));
		L.SetBlockHeld(true);
		StepN(L, 6);
		return L.ReceiveHit(TapHit).Outcome;
	}(), ESCHitOutcome::Parried);

	// School League: no parries.
	FSCCombatProfile Day = Profile(ESCWeaponArchetype::Saw);
	Day.bAllowParry = false;
	D.Init(Day);
	D.SetBlockHeld(true);
	StepN(D, 3);
	TestEqual(TEXT("parry off: fresh press just blocks"), D.ReceiveHit(TapHit).Outcome, ESCHitOutcome::Blocked);

	// Unblockable moves go through a block.
	D.Init(Profile(ESCWeaponArchetype::Saw));
	D.SetBlockHeld(true);
	StepN(D, 30);
	const FSCAttackHit Pile = HitOf(ESCWeaponArchetype::Hammer, Hammer.OverchargeMove, 10.f);
	TestEqual(TEXT("unblockable: hit"), D.ReceiveHit(Pile).Outcome, ESCHitOutcome::Hit);

	// Being parried stuns the attacker.
	FSCCombatState A;
	A.Init(Profile(ESCWeaponArchetype::Hammer));
	A.OnParried();
	TestTrue(TEXT("parried attacker is stunned"), A.IsStunned());

	// Brace cuts damage.
	D.Init(Profile(ESCWeaponArchetype::Saw));
	D.Brace(1.f);
	TestEqual(TEXT("braced: 60% damage"), D.ReceiveHit(TapHit).Damage, 6.f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCCombatArmoredHeldTest, "SteelCircuit.Combat.ArmoredAndHeld", SC_TEST_FLAGS)
bool FSCCombatArmoredHeldTest::RunTest(const FString& Parameters)
{
	// The hammer's Overhead soaks hits during startup and keeps swinging.
	const FSCMoveset& Hammer = FSCMovesets::For(ESCWeaponArchetype::Hammer);
	const FSCMoveset& Spinner = FSCMovesets::For(ESCWeaponArchetype::Spinner);
	FSCCombatState H;
	H.Init(Profile(ESCWeaponArchetype::Hammer));
	H.Press(ESCAttackButton::Heavy);
	StepN(H, 5);
	const FSCHitResult R = H.ReceiveHit(HitOf(ESCWeaponArchetype::Spinner, Spinner.FindOpener(ESCAttackButton::Light), 5.f));
	TestEqual(TEXT("armored: takes the damage"), R.Outcome, ESCHitOutcome::Hit);
	TestEqual(TEXT("armored: no stun"), R.Stun, 0);
	TestEqual(TEXT("armored: still in startup"), H.GetPhase(), ESCCombatPhase::Startup);
	TestEqual(TEXT("armored: same move"), H.GetMoveIndex(), Hammer.FindOpener(ESCAttackButton::Heavy));

	// The clamp's grab pins the target.
	const FSCMoveset& Clamp = FSCMovesets::For(ESCWeaponArchetype::Clamp);
	const int32 Grab = Clamp.FindOpener(ESCAttackButton::Heavy);
	FSCCombatState D;
	D.Init(Profile(ESCWeaponArchetype::Saw));
	D.SetBlockHeld(true);
	StepN(D, 30);
	const FSCHitResult G = D.ReceiveHit(HitOf(ESCWeaponArchetype::Clamp, Grab, 3.f));
	TestTrue(TEXT("grab: goes through block and holds"), G.Outcome == ESCHitOutcome::Hit && G.bHeld);
	TestEqual(TEXT("grab: target is held"), D.GetPhase(), ESCCombatPhase::Held);
	TestTrue(TEXT("grab: hold lasts until the next tick"), G.Stun > Clamp.Moves[Grab].HitInterval);

	// The grabbing bot ticks damage on an interval while holding.
	FSCCombatState C;
	C.Init(Profile(ESCWeaponArchetype::Clamp));
	C.Press(ESCAttackButton::Heavy);
	FSCAttackHit Hit;
	const int32 First = StepUntilHit(C, Hit);
	C.OnAttackConnected(FSCHitResult{ ESCHitOutcome::Hit, Hit.Damage, 0.f, 0.f, 14, true });
	TestTrue(TEXT("grab: holding after connecting"), C.IsHolding());
	const int32 Second = StepUntilHit(C, Hit);
	TestEqual(TEXT("grab: ticks every HitInterval frames"), Second, Clamp.Moves[Grab].HitInterval);
	TestTrue(TEXT("grab: first tick found"), First > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCCombatHeatTest, "SteelCircuit.Combat.Heat", SC_TEST_FLAGS)
bool FSCCombatHeatTest::RunTest(const FString& Parameters)
{
	const FSCMoveset& Flame = FSCMovesets::For(ESCWeaponArchetype::Flame);
	const int32 Burst = Flame.FindOpener(ESCAttackButton::Heavy);

	FSCCombatState S;
	S.Init(Profile(ESCWeaponArchetype::Flame));
	int32 Starts = 0;
	for (int32 i = 0; i < 20 && !S.IsOverheated(); ++i)
	{
		S.Press(ESCAttackButton::Heavy);
		StepN(S, 1);
		Starts += S.GetMoveIndex() == Burst ? 1 : 0;
		while (!S.IsFree())
		{
			StepN(S, 1);
		}
	}
	TestTrue(TEXT("spamming the heavy overheats"), S.IsOverheated());
	TestEqual(TEXT("overheat after ceil(100 / heat per burst) bursts"), Starts, FMath::CeilToInt(FSCCombatState::MaxHeat / Flame.Moves[Burst].Heat));

	S.Press(ESCAttackButton::Heavy);
	StepN(S, 5);
	TestTrue(TEXT("overheated: weapon won't fire"), S.IsFree());

	S.EmergencyVent();
	TestEqual(TEXT("vent dumps heat"), S.GetHeat(), 0.f);
	TestTrue(TEXT("vent pauses the weapon"), S.IsWeaponLocked());
	StepN(S, 60);
	TestFalse(TEXT("weapon back after the vent pause"), S.IsWeaponLocked());

	// The breaker resets once the lockout has passed and heat has fallen.
	S.Init(Profile(ESCWeaponArchetype::Flame));
	for (int32 i = 0; i < 20; ++i)
	{
		S.Press(ESCAttackButton::Heavy);
		StepN(S, 1);
		if (S.IsOverheated())
		{
			break;
		}
		while (!S.IsFree())
		{
			StepN(S, 1);
		}
	}
	TestTrue(TEXT("overheated again"), S.IsOverheated());
	// Now cool fast: 40 heat a second, so heat is under the reset line well before the lockout ends.
	FSCCombatProfile Cooled = Profile(ESCWeaponArchetype::Flame);
	Cooled.HeatDissipation = 40.f;
	S.SetProfile(Cooled);
	StepN(S, FSCCombatState::OverheatFrames / 2);
	TestTrue(TEXT("still locked halfway through the lockout"), S.IsOverheated());
	StepN(S, FSCCombatState::OverheatFrames);
	TestFalse(TEXT("breaker resets"), S.IsOverheated());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCCombatOverchargeTest, "SteelCircuit.Combat.Overcharge", SC_TEST_FLAGS)
bool FSCCombatOverchargeTest::RunTest(const FString& Parameters)
{
	const FSCMoveset& Saw = FSCMovesets::For(ESCWeaponArchetype::Saw);

	FSCCombatProfile P = Profile(ESCWeaponArchetype::Saw);
	P.OverchargeDuration = 1.4f;
	FSCCombatState S;
	S.Init(P);
	TestFalse(TEXT("meter starts empty"), S.IsOverchargeReady());
	S.Press(ESCAttackButton::Overcharge);
	StepN(S, 2);
	TestTrue(TEXT("no Overcharge without meter"), S.IsFree());

	S.OnAttackConnected(FSCHitResult{ ESCHitOutcome::Hit, 500.f });
	TestTrue(TEXT("dealing damage fills the meter"), S.IsOverchargeReady());
	TestEqual(TEXT("meter is capped"), S.GetOvercharge(), FSCCombatState::MaxOvercharge);
	S.Press(ESCAttackButton::Overcharge);
	StepN(S, 1);
	TestTrue(TEXT("Overcharge starts"), S.IsOvercharging() && S.GetMoveIndex() == Saw.OverchargeMove);
	TestEqual(TEXT("meter spent"), S.GetOvercharge(), 0.f);
	TestEqual(TEXT("good wiring holds it longer"), S.GetActiveFrames(), FMath::RoundToInt(Saw.Moves[Saw.OverchargeMove].Active * 1.4f));

	// Bad wiring: it blows up instead.
	P.BackfireChance = 1.f;
	S.Init(P);
	S.OnAttackConnected(FSCHitResult{ ESCHitOutcome::Hit, 500.f });
	S.Press(ESCAttackButton::Overcharge);
	StepN(S, 1);
	TestEqual(TEXT("backfire stuns"), S.GetPhase(), ESCCombatPhase::Backfire);
	TestTrue(TEXT("backfire is reported once"), S.ConsumeBackfire());
	TestFalse(TEXT("and only once"), S.ConsumeBackfire());

	// No power: no Overcharge.
	P.BackfireChance = 0.f;
	P.bOverchargeOnline = false;
	S.Init(P);
	S.OnAttackConnected(FSCHitResult{ ESCHitOutcome::Hit, 500.f });
	TestFalse(TEXT("offline: never ready"), S.IsOverchargeReady());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCCombatProfileTest, "SteelCircuit.Combat.Profile", SC_TEST_FLAGS)
bool FSCCombatProfileTest::RunTest(const FString& Parameters)
{
	FSCBotLoadout L = FullLoadout(40.f);
	L.Parts[ESCPartSlot::Weapon]->Weapon = ESCWeaponArchetype::Flipper;
	FSCBotStats Stats;
	Stats.WeaponDamage = 18.f;

	FSCCircuitResult Good;
	Good.bBattleReady = true;
	Good.FuseHeadroom = 1.65f;
	FSCCombatProfile P = FSCCombatProfile::Make(L, Stats, Good, true);
	TestEqual(TEXT("archetype from the weapon part"), P.Archetype, ESCWeaponArchetype::Flipper);
	TestEqual(TEXT("weapon damage from stats"), P.WeaponDamage, 18.f);
	TestEqual(TEXT("thick plate is heavy armor"), P.Armor, ESCArmorTier::Heavy);
	TestEqual(TEXT("heavy armor parry window"), P.ParryWindow, 4);
	TestEqual(TEXT("well-fused: no backfire"), P.BackfireChance, 0.f);
	TestEqual(TEXT("well-fused: normal Overcharge length"), P.OverchargeDuration, 1.f, 0.001f);
	TestEqual(TEXT("headroom speeds cooling"), P.HeatDissipation, 16.5f, 0.001f);
	TestTrue(TEXT("full moveset: parries on"), P.bAllowParry && P.MaxChain == 3);

	FSCCircuitResult Tight;
	Tight.bBattleReady = true;
	Tight.FuseHeadroom = 1.f;
	TestEqual(TEXT("tight fusing: some backfire risk"), FSCCombatProfile::Make(L, Stats, Tight, true).BackfireChance, 0.18f, 0.001f);

	FSCCircuitResult Bad;
	P = FSCCombatProfile::Make(L, Stats, Bad, false);
	TestEqual(TEXT("not battle ready: coin-flip backfire"), P.BackfireChance, 0.5f);
	TestTrue(TEXT("simplified moveset"), !P.bAllowParry && P.MaxChain == 2);

	L.Parts[ESCPartSlot::Armor] = Part(ESCPartSlot::Armor, 50.f, 10.f, 1.f);
	TestEqual(TEXT("thin plate is light armor"), FSCCombatProfile::ArmorTierOf(L), ESCArmorTier::Light);
	L.Parts.Remove(ESCPartSlot::Armor);
	TestEqual(TEXT("no plate, no armor"), FSCCombatProfile::ArmorTierOf(L), ESCArmorTier::None);
	L.Parts.Remove(ESCPartSlot::Weapon);
	TestEqual(TEXT("no weapon: rams"), FSCCombatProfile::Make(L, Stats, Good, true).Archetype, ESCWeaponArchetype::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCDamageModelTest, "SteelCircuit.Combat.DamageModel", SC_TEST_FLAGS)
bool FSCDamageModelTest::RunTest(const FString& Parameters)
{
	for (ESCHitZone Z : { ESCHitZone::Front, ESCHitZone::Side, ESCHitZone::Rear, ESCHitZone::Top })
	{
		const float* Shares = FSCDamageModel::ZoneShares(Z);
		float Sum = 0.f;
		for (int32 i = 0; i < FSCDamageModel::NumSlots; ++i)
		{
			Sum += Shares[i];
		}
		TestEqual(*FString::Printf(TEXT("zone %d shares sum to 1"), static_cast<int32>(Z)), Sum, 1.f, 0.001f);
	}

	FSCDamageModel M;
	M.Init(FullLoadout(50.f));
	TestEqual(TEXT("50 armor halves damage"), M.ArmorFactor(), 0.5f, 0.001f);
	TestEqual(TEXT("fresh bot needs no repair"), M.RepairNeeded(), ESCRepairDepth::None);

	FSCDamageReport R = M.ApplyHit(100.f, ESCHitZone::Front);
	TestEqual(TEXT("front hit: total after armor"), R.Total, 50.f, 0.001f);
	TestEqual(TEXT("front hit: plate takes 40%"), R.PerPart[static_cast<int32>(ESCPartSlot::Armor)], 20.f, 0.001f);
	TestEqual(TEXT("front hit: power core untouched"), R.PerPart[static_cast<int32>(ESCPartSlot::PowerCore)], 0.f);
	TestEqual(TEXT("light damage: light repair"), M.RepairNeeded(), ESCRepairDepth::Light);

	R = M.ApplyDirect(ESCPartSlot::Weapon, 1000.f);
	TestTrue(TEXT("weapon knocked out"), R.NewlyDisabled.Contains(ESCPartSlot::Weapon));
	TestFalse(TEXT("weapon offline"), M.IsWeaponOnline());
	TestEqual(TEXT("disabled part: heavy repair"), M.RepairNeeded(), ESCRepairDepth::Heavy);

	const float ChassisBefore = M.GetPart(ESCPartSlot::Chassis).Current;
	R = M.ApplyHit(100.f, ESCHitZone::Front);
	TestEqual(TEXT("dead weapon's share goes to the chassis"), ChassisBefore - M.GetPart(ESCPartSlot::Chassis).Current, 25.f, 0.001f);

	TestEqual(TEXT("healthy drive"), M.DriveMultiplier(), 0.6f + 0.4f * M.GetPart(ESCPartSlot::Locomotion).Fraction(), 0.001f);
	M.ApplyDirect(ESCPartSlot::PowerCore, 1000.f);
	TestTrue(TEXT("dead power core starves the drive"), M.DriveMultiplier() < 0.4f);

	M.ApplyDirect(ESCPartSlot::Armor, 1000.f);
	TestEqual(TEXT("broken plate stops protecting"), M.ArmorFactor(), 1.f, 0.001f);

	M.ApplyDirect(ESCPartSlot::Controller, 1000.f);
	TestFalse(TEXT("dead controller: assist offline"), M.IsAssistOnline());

	TestFalse(TEXT("not out yet"), M.IsKnockedOut());
	R = M.ApplyDirect(ESCPartSlot::Locomotion, 1000.f);
	TestTrue(TEXT("no drive and no weapon: knocked out"), R.bKnockedOut && M.IsKnockedOut());
	TestEqual(TEXT("no damage after the knockout"), M.ApplyHit(100.f, ESCHitZone::Top).Total, 0.f);

	// Chassis destroyed ends it outright.
	M.Init(FullLoadout(0.f));
	TestTrue(TEXT("chassis destroyed: knocked out"), M.ApplyDirect(ESCPartSlot::Chassis, 1000.f).bKnockedOut);

	// Parts without durability data get it from their mass.
	FSCBotLoadout L;
	L.Parts.Add(ESCPartSlot::Chassis, Part(ESCPartSlot::Chassis, 0.f, 0.f, 2.f));
	M.Init(L);
	TestEqual(TEXT("default durability"), M.GetPart(ESCPartSlot::Chassis).Max, FSCDamageModel::DefaultDurability(2.f));
	return true;
}

#endif
