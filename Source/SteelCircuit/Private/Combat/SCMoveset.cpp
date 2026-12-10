#include "Combat/SCMoveset.h"

#define LOCTEXT_NAMESPACE "SCMoveset"

int32 FSCMoveset::FindOpener(ESCAttackButton Button) const
{
	if (Button == ESCAttackButton::Overcharge)
	{
		return OverchargeMove;
	}
	return Moves.IndexOfByPredicate([Button](const FSCMove& M) { return M.Button == Button && M.ChainsFrom == INDEX_NONE; });
}

int32 FSCMoveset::FindFollowUp(int32 From, ESCAttackButton Button) const
{
	if (!Moves.IsValidIndex(From) || Button == ESCAttackButton::Overcharge)
	{
		return INDEX_NONE;
	}
	const int32 Chain = Moves.IndexOfByPredicate([From, Button](const FSCMove& M) { return M.ChainsFrom == From && M.Button == Button; });
	if (Chain != INDEX_NONE)
	{
		return Chain;
	}
	// Light attacks cancel into the heavy or special opener: the basic "string into a big hit".
	if (Moves[From].Button == ESCAttackButton::Light && Button != ESCAttackButton::Light)
	{
		return FindOpener(Button);
	}
	return INDEX_NONE;
}

int32 FSCMoveset::ChainLength(int32 Index) const
{
	int32 Length = 0;
	for (int32 i = Index; Moves.IsValidIndex(i) && Length < 16; i = Moves[i].ChainsFrom)
	{
		++Length;
	}
	return Length;
}

namespace
{
	struct FMoveBuilder
	{
		FSCMoveset& Set;

		int32 Add(const TCHAR* Id, const FText& Name, ESCAttackButton Button, int32 ChainsFrom,
			int32 Startup, int32 Active, int32 Recovery, float Damage, TFunctionRef<void(FSCMove&)> Tune)
		{
			FSCMove M;
			M.Id = Id;
			M.Name = Name;
			M.Button = Button;
			M.ChainsFrom = ChainsFrom;
			M.Startup = Startup;
			M.Active = Active;
			M.Recovery = Recovery;
			M.Damage = Damage;
			Tune(M);
			return Set.Moves.Add(MoveTemp(M));
		}
	};

	FSCMoveset MakeRam()
	{
		FSCMoveset S;
		S.Archetype = ESCWeaponArchetype::None;
		S.Name = LOCTEXT("Ram", "Ram");
		S.Identity = LOCTEXT("RamId", "No weapon fitted: the chassis is the weapon.");
		FMoveBuilder B{ S };
		const int32 L1 = B.Add(TEXT("Ram_Bump"), LOCTEXT("RamBump", "Bump"), ESCAttackButton::Light, INDEX_NONE, 8, 4, 14, 0.4f, [](FSCMove& M) { M.Knockback = 3.f; M.Lunge = 3.f; });
		B.Add(TEXT("Ram_Shove"), LOCTEXT("RamShove", "Shove"), ESCAttackButton::Light, L1, 9, 4, 16, 0.5f, [](FSCMove& M) { M.Knockback = 5.f; M.Lunge = 3.f; });
		B.Add(TEXT("Ram_Charge"), LOCTEXT("RamCharge", "Charge"), ESCAttackButton::Heavy, INDEX_NONE, 16, 8, 24, 1.f, [](FSCMove& M) { M.Knockback = 8.f; M.Lunge = 7.f; M.HitStun = 24; M.Heat = 0.f; });
		B.Add(TEXT("Ram_Pivot"), LOCTEXT("RamPivot", "Pivot Check"), ESCAttackButton::Special, INDEX_NONE, 10, 6, 18, 0.5f, [](FSCMove& M) { M.ArcDegrees = 360.f; M.Knockback = 5.f; M.Heat = 0.f; });
		S.OverchargeMove = B.Add(TEXT("Ram_OC"), LOCTEXT("RamOC", "Full Throttle"), ESCAttackButton::Overcharge, INDEX_NONE, 12, 20, 30, 1.4f, [](FSCMove& M) { M.Knockback = 12.f; M.Lunge = 10.f; M.bArmored = true; M.HitStun = 34; M.Heat = 0.f; });
		return S;
	}

	FSCMoveset MakeSpinner()
	{
		FSCMoveset S;
		S.Archetype = ESCWeaponArchetype::Spinner;
		S.Name = LOCTEXT("Spinner", "Spinner / Blade");
		S.Identity = LOCTEXT("SpinnerId", "High-momentum spinning damage. Spin up, read the opening, then commit.");
		FMoveBuilder B{ S };
		const int32 L1 = B.Add(TEXT("Spin_Tap"), LOCTEXT("SpinTap", "Tip Tap"), ESCAttackButton::Light, INDEX_NONE, 6, 3, 11, 0.3f, [](FSCMove& M) { M.Heat = 3.f; });
		const int32 L2 = B.Add(TEXT("Spin_Sweep"), LOCTEXT("SpinSweep", "Sweep"), ESCAttackButton::Light, L1, 7, 4, 13, 0.35f, [](FSCMove& M) { M.ArcDegrees = 110.f; M.Heat = 4.f; });
		B.Add(TEXT("Spin_Whirl"), LOCTEXT("SpinWhirl", "Whirl Finish"), ESCAttackButton::Light, L2, 9, 5, 18, 0.55f, [](FSCMove& M) { M.ArcDegrees = 140.f; M.Knockback = 6.f; M.HitStun = 22; M.Heat = 6.f; M.bUsesSpin = true; });
		B.Add(TEXT("Spin_Bite"), LOCTEXT("SpinBite", "Full-Speed Bite"), ESCAttackButton::Heavy, INDEX_NONE, 14, 4, 22, 1.2f, [](FSCMove& M) { M.Knockback = 10.f; M.Launch = 2.f; M.HitStun = 28; M.BlockStun = 14; M.Chip = 0.2f; M.Heat = 12.f; M.bUsesSpin = true; M.Lunge = 3.f; });
		B.Add(TEXT("Spin_Up"), LOCTEXT("SpinUp", "Spin Up"), ESCAttackButton::Special, INDEX_NONE, 4, 40, 8, 0.f, [](FSCMove& M) { M.Reach = 0.f; M.Heat = 4.f; M.bSpinsUp = true; });
		S.OverchargeMove = B.Add(TEXT("Spin_OC"), LOCTEXT("SpinOC", "Redline"), ESCAttackButton::Overcharge, INDEX_NONE, 10, 36, 30, 0.35f, [](FSCMove& M) { M.HitInterval = 6; M.ArcDegrees = 360.f; M.Reach = 0.9f; M.Knockback = 4.f; M.HitStun = 12; M.Heat = 0.f; M.bArmored = true; });
		return S;
	}

	FSCMoveset MakeHammer()
	{
		FSCMoveset S;
		S.Archetype = ESCWeaponArchetype::Hammer;
		S.Name = LOCTEXT("Hammer", "Hammer / Basher");
		S.Identity = LOCTEXT("HammerId", "Heavy single strikes. Commit, and punish every whiff.");
		FMoveBuilder B{ S };
		const int32 L1 = B.Add(TEXT("Ham_Tap"), LOCTEXT("HamTap", "Knuckle Tap"), ESCAttackButton::Light, INDEX_NONE, 8, 3, 12, 0.3f, [](FSCMove&) {});
		B.Add(TEXT("Ham_Double"), LOCTEXT("HamDouble", "Double Tap"), ESCAttackButton::Light, L1, 8, 3, 16, 0.35f, [](FSCMove& M) { M.Knockback = 3.f; });
		B.Add(TEXT("Ham_Overhead"), LOCTEXT("HamOverhead", "Overhead"), ESCAttackButton::Heavy, INDEX_NONE, 22, 3, 28, 1.6f, [](FSCMove& M) { M.Knockback = 3.f; M.Launch = 3.5f; M.HitStun = 36; M.BlockStun = 18; M.Chip = 0.25f; M.Heat = 14.f; M.bArmored = true; M.Reach = 0.9f; });
		B.Add(TEXT("Ham_Pound"), LOCTEXT("HamPound", "Ground Pound"), ESCAttackButton::Special, INDEX_NONE, 18, 4, 26, 0.7f, [](FSCMove& M) { M.ArcDegrees = 360.f; M.Reach = 1.2f; M.Launch = 4.f; M.Knockback = 2.f; M.HitStun = 26; M.Heat = 12.f; });
		S.OverchargeMove = B.Add(TEXT("Ham_OC"), LOCTEXT("HamOC", "Pile Driver"), ESCAttackButton::Overcharge, INDEX_NONE, 16, 6, 34, 2.6f, [](FSCMove& M) { M.Reach = 1.1f; M.Launch = 6.f; M.Knockback = 6.f; M.HitStun = 48; M.bArmored = true; M.bUnblockable = true; M.Heat = 0.f; });
		return S;
	}

	FSCMoveset MakeFlipper()
	{
		FSCMoveset S;
		S.Archetype = ESCWeaponArchetype::Flipper;
		S.Name = LOCTEXT("Flipper", "Flipper / Launcher");
		S.Identity = LOCTEXT("FlipperId", "Positional. Launch opponents toward hazards and the ring edge.");
		FMoveBuilder B{ S };
		const int32 L1 = B.Add(TEXT("Flip_Nudge"), LOCTEXT("FlipNudge", "Nudge"), ESCAttackButton::Light, INDEX_NONE, 6, 3, 11, 0.2f, [](FSCMove& M) { M.Knockback = 3.f; });
		B.Add(TEXT("Flip_Scoop"), LOCTEXT("FlipScoop", "Scoop"), ESCAttackButton::Light, L1, 7, 3, 14, 0.25f, [](FSCMove& M) { M.Knockback = 4.f; M.Launch = 2.f; });
		B.Add(TEXT("Flip_Launch"), LOCTEXT("FlipLaunch", "Launch"), ESCAttackButton::Heavy, INDEX_NONE, 12, 3, 26, 0.5f, [](FSCMove& M) { M.Launch = 9.f; M.Knockback = 3.f; M.HitStun = 40; M.Heat = 10.f; M.Chip = 0.05f; });
		B.Add(TEXT("Flip_Toss"), LOCTEXT("FlipToss", "Edge Toss"), ESCAttackButton::Special, INDEX_NONE, 10, 4, 24, 0.35f, [](FSCMove& M) { M.Knockback = 12.f; M.Launch = 3.f; M.HitStun = 32; M.Heat = 8.f; M.Lunge = 4.f; });
		S.OverchargeMove = B.Add(TEXT("Flip_OC"), LOCTEXT("FlipOC", "Catapult"), ESCAttackButton::Overcharge, INDEX_NONE, 10, 4, 30, 0.8f, [](FSCMove& M) { M.Launch = 15.f; M.Knockback = 8.f; M.HitStun = 60; M.bUnblockable = true; M.Heat = 0.f; });
		return S;
	}

	FSCMoveset MakeClamp()
	{
		FSCMoveset S;
		S.Archetype = ESCWeaponArchetype::Clamp;
		S.Name = LOCTEXT("Clamp", "Clamp / Grabber");
		S.Identity = LOCTEXT("ClampId", "Grapples. Lock an opponent down and decide where they go.");
		FMoveBuilder B{ S };
		const int32 L1 = B.Add(TEXT("Clamp_Pinch"), LOCTEXT("ClampPinch", "Pinch"), ESCAttackButton::Light, INDEX_NONE, 7, 3, 12, 0.3f, [](FSCMove&) {});
		B.Add(TEXT("Clamp_Squeeze"), LOCTEXT("ClampSqueeze", "Squeeze"), ESCAttackButton::Light, L1, 8, 3, 15, 0.35f, [](FSCMove& M) { M.Knockback = 2.f; });
		B.Add(TEXT("Clamp_Grab"), LOCTEXT("ClampGrab", "Grab and Hold"), ESCAttackButton::Heavy, INDEX_NONE, 10, 50, 20, 0.12f, [](FSCMove& M) { M.HitInterval = 10; M.bHolds = true; M.bUnblockable = true; M.Knockback = 0.f; M.HitStun = 14; M.Heat = 10.f; M.Reach = 0.5f; M.ArcDegrees = 50.f; });
		B.Add(TEXT("Clamp_Throw"), LOCTEXT("ClampThrow", "Carry Throw"), ESCAttackButton::Special, INDEX_NONE, 9, 4, 24, 0.5f, [](FSCMove& M) { M.Knockback = 11.f; M.Launch = 2.5f; M.HitStun = 34; M.bUnblockable = true; M.Heat = 8.f; M.Reach = 0.5f; M.ArcDegrees = 50.f; });
		S.OverchargeMove = B.Add(TEXT("Clamp_OC"), LOCTEXT("ClampOC", "Crusher"), ESCAttackButton::Overcharge, INDEX_NONE, 8, 60, 30, 0.3f, [](FSCMove& M) { M.HitInterval = 10; M.bHolds = true; M.bUnblockable = true; M.HitStun = 14; M.Heat = 0.f; M.Reach = 0.6f; });
		return S;
	}

	FSCMoveset MakeFlame()
	{
		FSCMoveset S;
		S.Archetype = ESCWeaponArchetype::Flame;
		S.Name = LOCTEXT("Flame", "Flame / Thermal");
		S.Identity = LOCTEXT("FlameId", "Damage over time in an area. Stay close and keep the pressure on.");
		FMoveBuilder B{ S };
		const int32 L1 = B.Add(TEXT("Flame_Flick"), LOCTEXT("FlameFlick", "Flick"), ESCAttackButton::Light, INDEX_NONE, 5, 8, 10, 0.08f, [](FSCMove& M) { M.HitInterval = 4; M.HitStun = 8; M.Knockback = 0.5f; M.Heat = 6.f; M.Reach = 1.1f; M.ArcDegrees = 40.f; M.Chip = 0.3f; });
		B.Add(TEXT("Flame_Gout"), LOCTEXT("FlameGout", "Gout"), ESCAttackButton::Light, L1, 6, 10, 14, 0.1f, [](FSCMove& M) { M.HitInterval = 5; M.HitStun = 10; M.Knockback = 1.f; M.Heat = 8.f; M.Reach = 1.3f; M.ArcDegrees = 45.f; M.Chip = 0.3f; });
		B.Add(TEXT("Flame_Burst"), LOCTEXT("FlameBurst", "Burst"), ESCAttackButton::Heavy, INDEX_NONE, 12, 30, 20, 0.12f, [](FSCMove& M) { M.HitInterval = 5; M.HitStun = 10; M.Knockback = 1.f; M.Heat = 18.f; M.Reach = 1.6f; M.ArcDegrees = 55.f; M.Chip = 0.35f; });
		B.Add(TEXT("Flame_Ring"), LOCTEXT("FlameRing", "Fire Ring"), ESCAttackButton::Special, INDEX_NONE, 14, 20, 22, 0.1f, [](FSCMove& M) { M.HitInterval = 5; M.HitStun = 10; M.ArcDegrees = 360.f; M.Reach = 1.f; M.Knockback = 3.f; M.Heat = 16.f; M.Chip = 0.35f; });
		S.OverchargeMove = B.Add(TEXT("Flame_OC"), LOCTEXT("FlameOC", "Inferno"), ESCAttackButton::Overcharge, INDEX_NONE, 10, 60, 30, 0.14f, [](FSCMove& M) { M.HitInterval = 4; M.HitStun = 8; M.ArcDegrees = 360.f; M.Reach = 1.8f; M.Knockback = 1.5f; M.bArmored = true; M.Heat = 0.f; M.Chip = 0.5f; });
		return S;
	}

	FSCMoveset MakeSaw()
	{
		FSCMoveset S;
		S.Archetype = ESCWeaponArchetype::Saw;
		S.Name = LOCTEXT("Saw", "Saw / Drill");
		S.Identity = LOCTEXT("SawId", "Sustained cutting. Latch on and stay there.");
		FMoveBuilder B{ S };
		const int32 L1 = B.Add(TEXT("Saw_Nick"), LOCTEXT("SawNick", "Nick"), ESCAttackButton::Light, INDEX_NONE, 6, 3, 11, 0.25f, [](FSCMove&) {});
		const int32 L2 = B.Add(TEXT("Saw_Rip"), LOCTEXT("SawRip", "Rip"), ESCAttackButton::Light, L1, 7, 3, 13, 0.3f, [](FSCMove&) {});
		B.Add(TEXT("Saw_Gouge"), LOCTEXT("SawGouge", "Gouge"), ESCAttackButton::Light, L2, 8, 9, 16, 0.12f, [](FSCMove& M) { M.HitInterval = 3; M.HitStun = 8; M.Knockback = 2.f; });
		B.Add(TEXT("Saw_Latch"), LOCTEXT("SawLatch", "Bite and Hold"), ESCAttackButton::Heavy, INDEX_NONE, 10, 45, 18, 0.12f, [](FSCMove& M) { M.HitInterval = 6; M.bHolds = true; M.HitStun = 10; M.Knockback = 0.f; M.Heat = 14.f; M.Chip = 0.2f; });
		B.Add(TEXT("Saw_Plunge"), LOCTEXT("SawPlunge", "Plunge"), ESCAttackButton::Special, INDEX_NONE, 14, 4, 20, 0.8f, [](FSCMove& M) { M.Knockback = 5.f; M.HitStun = 26; M.Lunge = 6.f; M.Heat = 10.f; });
		S.OverchargeMove = B.Add(TEXT("Saw_OC"), LOCTEXT("SawOC", "Grinder"), ESCAttackButton::Overcharge, INDEX_NONE, 8, 60, 28, 0.16f, [](FSCMove& M) { M.HitInterval = 4; M.bHolds = true; M.bArmored = true; M.HitStun = 8; M.Knockback = 0.f; M.Heat = 0.f; M.Chip = 0.4f; });
		return S;
	}
}

const FSCMoveset& FSCMovesets::For(ESCWeaponArchetype Archetype)
{
	static const FSCMoveset Ram = MakeRam();
	static const FSCMoveset Spinner = MakeSpinner();
	static const FSCMoveset Hammer = MakeHammer();
	static const FSCMoveset Flipper = MakeFlipper();
	static const FSCMoveset Clamp = MakeClamp();
	static const FSCMoveset Flame = MakeFlame();
	static const FSCMoveset Saw = MakeSaw();

	switch (Archetype)
	{
	case ESCWeaponArchetype::Spinner: return Spinner;
	case ESCWeaponArchetype::Hammer: return Hammer;
	case ESCWeaponArchetype::Flipper: return Flipper;
	case ESCWeaponArchetype::Clamp: return Clamp;
	case ESCWeaponArchetype::Flame: return Flame;
	case ESCWeaponArchetype::Saw: return Saw;
	default: return Ram;
	}
}

TArray<ESCWeaponArchetype> FSCMovesets::AllArchetypes()
{
	return { ESCWeaponArchetype::Spinner, ESCWeaponArchetype::Hammer, ESCWeaponArchetype::Flipper,
		ESCWeaponArchetype::Clamp, ESCWeaponArchetype::Flame, ESCWeaponArchetype::Saw };
}

#undef LOCTEXT_NAMESPACE
