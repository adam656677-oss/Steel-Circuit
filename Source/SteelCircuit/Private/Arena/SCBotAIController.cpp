#include "Arena/SCBotAIController.h"

#include "Bots/SCBotPawn.h"

#define LOCTEXT_NAMESPACE "SCBotAI"

ASCBotAIController::ASCBotAIController()
{
	Tuning = FSCAIStyleTuning::For(ESCAIStyle::Balanced);
	PrimaryActorTick.bCanEverTick = true;
	Random.Initialize(7);
}

FText ASCBotAIController::BehaviorLabel(ESCDummyBehavior InBehavior)
{
	switch (InBehavior)
	{
	case ESCDummyBehavior::Stand: return LOCTEXT("Stand", "Stand");
	case ESCDummyBehavior::Block: return LOCTEXT("Block", "Block");
	case ESCDummyBehavior::Attack: return LOCTEXT("Attack", "Attack");
	case ESCDummyBehavior::Random: return LOCTEXT("Random", "Random");
	default: return LOCTEXT("CPU", "CPU");
	}
}

void ASCBotAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ASCBotPawn* Bot = Cast<ASCBotPawn>(GetPawn());
	ASCBotPawn* Foe = Bot ? Bot->GetOpponent() : nullptr;
	if (!Bot || Bot->IsKnockedOut())
	{
		return;
	}
	if (!Foe || Foe->IsKnockedOut())
	{
		Bot->SetMoveInput(FVector::ZeroVector);
		Bot->SetBlock(false);
		return;
	}

	switch (Behavior)
	{
	case ESCDummyBehavior::Stand:
		Bot->SetMoveInput(FVector::ZeroVector);
		Bot->SetBlock(false);
		break;
	case ESCDummyBehavior::Block:
		Bot->SetMoveInput(FVector::ZeroVector);
		Bot->SetBlock(true);
		break;
	case ESCDummyBehavior::Attack:
		ThinkAttack(Bot, Foe);
		break;
	case ESCDummyBehavior::Random:
		ThinkRandom(Bot, Foe, DeltaSeconds);
		break;
	default:
		ThinkCPU(Bot, Foe, DeltaSeconds);
		break;
	}
}

void ASCBotAIController::SetStyle(ESCAIStyle InStyle)
{
	Style = InStyle;
	Tuning = FSCAIStyleTuning::For(InStyle);
}

void ASCBotAIController::Approach(ASCBotPawn* Bot, ASCBotPawn* Foe, float Range)
{
	const FVector ToFoe = (Foe->GetActorLocation() - Bot->GetActorLocation()).GetSafeNormal2D();
	const float Gap = Bot->GetHullGap(Foe);
	FVector Move = FVector::ZeroVector;
	if (Gap > Range + 0.15f)
	{
		Move = ToFoe;
	}
	else if (Gap < Range - 0.3f)
	{
		Move = -ToFoe * 0.6f;
	}
	// Never back off the ring.
	if (Bot->GetEdgeDistance() < 1.2f)
	{
		const FVector ToCentre = (Bot->GetArenaCenter() - Bot->GetActorLocation()).GetSafeNormal2D();
		Move = (Move + ToCentre).GetSafeNormal2D();
	}
	Bot->SetMoveInput(Move);
}

void ASCBotAIController::ThinkAttack(ASCBotPawn* Bot, ASCBotPawn* Foe)
{
	Bot->SetBlock(false);
	const FSCMoveset& Set = Bot->GetCombat().GetMoveset();
	const int32 Opener = Set.FindOpener(ESCAttackButton::Light);
	const float Reach = Set.Moves.IsValidIndex(Opener) ? Set.Moves[Opener].Reach : 0.6f;
	Approach(Bot, Foe, Reach * 0.7f);
	if (Bot->GetHullGap(Foe) <= Reach)
	{
		Bot->PressAttack(ESCAttackButton::Light);
	}
}

void ASCBotAIController::ThinkRandom(ASCBotPawn* Bot, ASCBotPawn* Foe, float Dt)
{
	Timer -= Dt;
	if (Timer > 0.f)
	{
		return;
	}
	Timer = 0.5f;
	const int32 Choice = Random.RandRange(0, 6);
	Bot->SetBlock(Choice == 0);
	const FVector ToFoe = (Foe->GetActorLocation() - Bot->GetActorLocation()).GetSafeNormal2D();
	switch (Choice)
	{
	case 1: Bot->PressAttack(ESCAttackButton::Light); break;
	case 2: Bot->PressAttack(ESCAttackButton::Heavy); break;
	case 3: Bot->PressAttack(ESCAttackButton::Special); break;
	case 4: Bot->PressDash(); break;
	default: break;
	}
	Bot->SetMoveInput(Choice == 5 ? ToFoe : (Choice == 6 ? FVector::CrossProduct(ToFoe, FVector::UpVector) : FVector::ZeroVector));
}

void ASCBotAIController::ThinkCPU(ASCBotPawn* Bot, ASCBotPawn* Foe, float Dt)
{
	const FSCCombatState& Me = Bot->GetCombat();
	const FSCCombatState& Them = Foe->GetCombat();
	const FSCMoveset& Set = Me.GetMoveset();
	const float Gap = Bot->GetHullGap(Foe);
	const float Skill = FMath::Clamp(Difficulty, 0.f, 1.f);

	auto ReachOf = [&Set](ESCAttackButton Button)
	{
		const int32 I = Set.FindOpener(Button);
		return Set.Moves.IsValidIndex(I) ? Set.Moves[I].Reach : 0.f;
	};
	const float LightReach = ReachOf(ESCAttackButton::Light);
	const float HeavyReach = ReachOf(ESCAttackButton::Heavy);

	// Defence: see the foe's attack coming, after a human-ish reaction time.
	const FSCMove* TheirMove = Them.GetMove();
	const bool bFoeWindingUp = TheirMove && Them.GetPhase() == ESCCombatPhase::Startup && Gap < TheirMove->Reach + 0.6f;
	if (bFoeWindingUp && !bSawAttack)
	{
		bSawAttack = true;
		// 18 frames at the bottom, 7 at the top.
		ReactionDelay = FMath::Lerp(0.30f, 0.12f, Skill) + Random.FRandRange(0.f, 0.08f);
	}
	if (!bFoeWindingUp && Them.GetPhase() != ESCCombatPhase::Active)
	{
		bSawAttack = false;
	}
	if (bSawAttack && ReactionDelay > 0.f)
	{
		ReactionDelay -= Dt;
		if (ReactionDelay <= 0.f && Me.IsFree() && !(TheirMove && TheirMove->bUnblockable))
		{
			// Better bots block more often; the best try to parry by pressing late. Some teams barely block at all.
			const float BlockChance = FMath::Clamp(FMath::Lerp(0.35f, 0.9f, Skill) * (0.3f + 1.2f * Tuning.Guard), 0.f, 0.97f);
			if (Random.FRand() < BlockChance)
			{
				bBlocking = true;
				BlockTimer = 0.45f;
			}
		}
		else if (ReactionDelay <= 0.f && TheirMove && TheirMove->bUnblockable)
		{
			// Can't block it: get out of the way.
			Bot->SetMoveInput(-(Foe->GetActorLocation() - Bot->GetActorLocation()).GetSafeNormal2D());
			Bot->PressDash();
		}
	}

	if (bBlocking)
	{
		BlockTimer -= Dt;
		Bot->SetBlock(true);
		Bot->SetMoveInput(FVector::ZeroVector);
		if (BlockTimer > 0.f)
		{
			return;
		}
		bBlocking = false;
		Bot->SetBlock(false);
	}
	else
	{
		Bot->SetBlock(false);
	}

	// Punish: the foe is stuck in recovery or parried, and in reach.
	const bool bFoeOpen = Them.GetPhase() == ESCCombatPhase::Recovery || Them.GetPhase() == ESCCombatPhase::HitStun;
	if (bFoeOpen && Me.IsFree() && Gap <= HeavyReach && Random.FRand() < FMath::Lerp(0.2f, 0.8f, Skill) * (0.4f + 1.2f * Tuning.Punish) * Dt * 20.f)
	{
		Bot->PressAttack(ESCAttackButton::Heavy);
		return;
	}

	// Overcharge when it's ready and the foe is close.
	if (Me.IsOverchargeReady() && Gap < 0.6f && Random.FRand() < Tuning.OverchargeEagerness * Dt)
	{
		Bot->PressAttack(ESCAttackButton::Overcharge);
	}

	// Pressure: a foe near the edge gets driven at by the teams that like ring-outs.
	const bool bFoeNearEdge = Foe->GetEdgeDistance() < 1.5f;
	const bool bPress = bFoeNearEdge && Tuning.EdgePressure > 0.5f;

	// Footsies: close to the team's range, throw strings, mix in specials.
	Approach(Bot, Foe, bPress ? 0.f : LightReach * Tuning.RangeScale);

	// Mobile teams circle and dash to the side instead of walking straight in.
	CircleTimer -= Dt;
	if (Tuning.Mobility > 0.3f && CircleTimer <= 0.f && Gap > LightReach && Me.IsFree())
	{
		CircleTimer = FMath::Lerp(3.f, 0.9f, Tuning.Mobility) + Random.FRandRange(0.f, 0.6f);
		const FVector ToFoe = (Foe->GetActorLocation() - Bot->GetActorLocation()).GetSafeNormal2D();
		const FVector Side = FVector::CrossProduct(ToFoe, FVector::UpVector) * (Random.FRand() < 0.5f ? 1.f : -1.f);
		if (Bot->GetEdgeDistance() > 1.5f)
		{
			Bot->SetMoveInput((Side + ToFoe * 0.4f).GetSafeNormal2D());
			Bot->PressDash();
		}
	}

	Timer -= Dt;
	if (Timer <= 0.f && Gap <= LightReach)
	{
		Timer = (FMath::Lerp(0.9f, 0.35f, Skill) + Random.FRandRange(0.f, 0.3f)) * FMath::Lerp(1.6f, 0.6f, Tuning.Aggression);
		const float Roll = Random.FRand();
		if (bPress && !Me.IsWeaponLocked())
		{
			// Knockback toward the edge.
			Bot->PressAttack(ESCAttackButton::Heavy);
		}
		else if (Roll < 0.6f)
		{
			Bot->PressAttack(ESCAttackButton::Light);
			StringCount = 1 + Random.RandRange(0, 2);
		}
		else if (Roll < 0.8f)
		{
			Bot->PressAttack(ESCAttackButton::Special);
		}
		else if (!Me.IsWeaponLocked())
		{
			Bot->PressAttack(ESCAttackButton::Heavy);
		}
	}
	// Keep the string going while it connects.
	if (StringCount > 0 && Me.GetPhase() == ESCCombatPhase::Active)
	{
		Bot->PressAttack(ESCAttackButton::Light);
		--StringCount;
	}
}

#undef LOCTEXT_NAMESPACE
