#include "Bots/SCBotPawn.h"

#include "Arena/SCArenaGameMode.h"
#include "Bots/SCBotPartDefinition.h"
#include "Camera/CameraComponent.h"
#include "Circuit/SCCircuitSimulator.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Hub/SCInputConfig.h"
#include "Hub/SCPlayerController.h"
#include "InputActionValue.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "SCBotPawn"

namespace
{
	constexpr float CmPerMetre = 100.f;
	constexpr float Gravity = 980.f;
	constexpr float StepSeconds = 1.f / FSCCombatState::FramesPerSecond;
	constexpr int32 MaxStepsPerFrame = 4;
	constexpr float DashSpeed = 650.f;
	constexpr float DashCooldownSeconds = 0.7f;
	/** Speed lost per second when going faster than the drive allows (knockback sliding out). */
	constexpr float SlideFriction = 1400.f;
	/** A bot this far below the ring floor has gone over the edge. */
	constexpr float RingOutDrop = 250.f;
	constexpr float NearEdgeMetres = 1.f;
	constexpr float EnemyCloseMetres = 1.5f;
	constexpr float BatteryLowPercent = 20.f;
	constexpr int32 InputHistoryLength = 12;
	constexpr int32 MaxParticles = 220;
	constexpr float BackfireDamage = 14.f;

	const FLinearColor SteelColor(0.62f, 0.64f, 0.68f);
	const FLinearColor RubberColor(0.02f, 0.02f, 0.02f);
	const FLinearColor ScorchColor(0.03f, 0.028f, 0.025f);
	const FLinearColor CoreGlow(0.25f, 0.88f, 1.f);
	const FLinearColor LedGreen(0.2f, 1.f, 0.3f);
	const FLinearColor LedRed(1.f, 0.1f, 0.05f);
	const FLinearColor SparkColor(1.f, 0.55f, 0.15f);
	const FLinearColor FlameColor(1.f, 0.35f, 0.05f);
	const FLinearColor OverchargeColor(1.f, 0.3f, 0.9f);

	FName ParamBaseColor(TEXT("BaseColor"));
	FName ParamMetallic(TEXT("Metallic"));
	FName ParamRoughness(TEXT("Roughness"));
	FName ParamEmissiveColor(TEXT("EmissiveColor"));
	FName ParamEmissiveStrength(TEXT("EmissiveStrength"));
	FName ParamOpacity(TEXT("Opacity"));

	float TurnRateFor(ESCLocomotion Locomotion)
	{
		switch (Locomotion)
		{
		case ESCLocomotion::Wheels: return 420.f;
		case ESCLocomotion::Treads: return 240.f;
		case ESCLocomotion::Legs: return 300.f;
		default: return 160.f;
		}
	}
}

ASCBotPawn::ASCBotPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::Disabled;

	Collision = CreateDefaultSubobject<UBoxComponent>(TEXT("Collision"));
	Collision->InitBoxExtent(FVector(HalfLength, HalfWidth, HalfHeight));
	Collision->SetCollisionProfileName(TEXT("Pawn"));
	RootComponent = Collision;

	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(Collision);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(Collision);
	CameraBoom->TargetArmLength = 420.f;
	CameraBoom->SocketOffset = FVector(0.f, 0.f, 140.f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bInheritRoll = false;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 10.f;
	CameraBoom->bDoCollisionTest = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(80.f);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	CubeMesh = Cube.Object;
	CylinderMesh = Cylinder.Object;
	SphereMesh = Sphere.Object;

	auto MakeFx = [this](const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* Fx = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Fx->SetupAttachment(Collision);
		// Instances are written in world space every frame, so the component itself stays at the origin.
		Fx->SetUsingAbsoluteLocation(true);
		Fx->SetUsingAbsoluteRotation(true);
		Fx->SetUsingAbsoluteScale(true);
		Fx->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Fx->SetCastShadow(false);
		Fx->SetStaticMesh(SphereMesh);
		return Fx;
	};
	SmokeFx = MakeFx(TEXT("SmokeFx"));
	SparkFx = MakeFx(TEXT("SparkFx"));
	FlameFx = MakeFx(TEXT("FlameFx"));
}

void ASCBotPawn::BeginPlay()
{
	Super::BeginPlay();
	LoadMaterials();

	// Effect materials: smoke is translucent grey (or plain grey if the smoke material isn't built yet),
	// sparks and flame are bright emissive so bloom picks them up.
	if (SmokeMaterial)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(SmokeMaterial, this);
		M->SetVectorParameterValue(ParamBaseColor, FLinearColor(0.08f, 0.08f, 0.085f));
		M->SetScalarParameterValue(ParamOpacity, 0.55f);
		Materials.Add(M);
		SmokeFx->SetMaterial(0, M);
	}
	else
	{
		SmokeFx->SetMaterial(0, MakeMaterial(FLinearColor(0.07f, 0.07f, 0.075f), 0.f, 1.f));
	}
	SparkFx->SetMaterial(0, MakeMaterial(FLinearColor::Black, 0.f, 1.f, SparkColor, 60.f));
	FlameFx->SetMaterial(0, MakeMaterial(FLinearColor::Black, 0.f, 1.f, FlameColor, 35.f));
}

// ---------------------------------------------------------------------------
// Setup

void ASCBotPawn::SetupBot(const FSCWorkshopBot& InBot, bool bInFullMoveset)
{
	Bot = InBot;
	bFullMoveset = bInFullMoveset;
	Stats = FSCBuildBench::ComputeStats(Bot);
	Circuit = FSCCircuitSimulator::Simulate(Bot.Board);
	BaseProfile = FSCCombatProfile::Make(Bot.Loadout, Stats, Circuit, bFullMoveset);
	BaseProfile.WeaponDamage *= DamageBoost;
	Combat.Init(BaseProfile, static_cast<int32>(GetUniqueID()));
	Damage.Init(Bot.Loadout);
	Assist.Reset();
	Assist.Load(Bot.Program);
	Battery = 100.f;
	bKnockedOut = false;
	bRingedOut = false;
	LastHit = FSCHitLog();
	InputHistory.Reset();
	AssistLog.Reset();
	BuildVisuals();
}

void ASCBotPawn::SetArena(const FVector& Center, float InHalfExtent)
{
	ArenaCenter = Center;
	ArenaHalfExtent = InHalfExtent;
	bHasArena = true;
}

void ASCBotPawn::StartMatch()
{
	FireAssist(ESCAssistEvent::MatchStart);
}

void ASCBotPawn::ResetForRound(const FVector& Location, const FRotator& Rotation)
{
	SetActorLocationAndRotation(Location, FRotator(0.f, Rotation.Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	Velocity = FVector::ZeroVector;
	MoveInput = FVector::ZeroVector;
	HeldBy.Reset();
	Smoke.Reset();
	Sparks.Reset();
	Flames.Reset();
	SetupBot(Bot, bFullMoveset);
	if (AController* C = GetController())
	{
		C->SetControlRotation(FRotator(-15.f, Rotation.Yaw, 0.f));
	}
}

void ASCBotPawn::RestoreDamage(const FSCDamageModel& InDamage)
{
	Damage = InDamage;
	bKnockedOut = false;
	bRingedOut = false;
	for (int32 i = 0; i < FSCDamageModel::NumSlots; ++i)
	{
		const ESCPartSlot Slot = static_cast<ESCPartSlot>(i);
		if (Damage.GetPart(Slot).IsDisabled())
		{
			ScorchSlot(Slot);
			if (Slot == ESCPartSlot::Controller)
			{
				Assist.Reset();
			}
		}
	}
	RefreshProfile();
}

float ASCBotPawn::ApplyHazardHit(float InDamage, ESCHitZone Zone, const FVector& Shove, int32 StunFrames)
{
	if (bKnockedOut || bReplayMode)
	{
		return 0.f;
	}
	const FSCDamageReport Report = Damage.ApplyHit(InDamage, Zone);
	const FVector Dir = Shove.GetSafeNormal2D();
	EmitSparks(GetActorLocation() - Dir * HalfLength + FVector(0.f, 0.f, 8.f), Dir.IsNearlyZero() ? FVector::UpVector : Dir,
		FMath::Clamp(FMath::RoundToInt(Report.Total * 2.f), 6, 40), 700.f);
	Velocity += Shove;
	if (Shove.Z > 0.f)
	{
		bGrounded = false;
	}
	Combat.ApplyStun(StunFrames);
	HeldBy.Reset();
	LastImpact = FMath::Clamp(Report.Total * 4.f, 0.f, 100.f);
	FireAssist(ESCAssistEvent::ImpactDetected);
	ApplyReport(Report);
	return Report.Total;
}

FSCBotPose ASCBotPawn::CapturePose() const
{
	FSCBotPose Pose;
	Pose.Actor = GetActorTransform();
	Pose.Body = Body ? Body->GetRelativeRotation() : FRotator::ZeroRotator;
	Pose.WeaponA = WeaponPivot ? WeaponPivot->GetRelativeRotation() : FRotator::ZeroRotator;
	Pose.WeaponB = WeaponPivotB ? WeaponPivotB->GetRelativeRotation() : FRotator::ZeroRotator;
	Pose.WheelRoll = WheelRoll;
	return Pose;
}

void ASCBotPawn::SetReplayMode(bool bOn)
{
	bReplayMode = bOn;
	if (bOn)
	{
		Smoke.Reset();
		Sparks.Reset();
		Flames.Reset();
		DrawParticles(Smoke, SmokeFx);
		DrawParticles(Sparks, SparkFx);
		DrawParticles(Flames, FlameFx);
	}
}

void ASCBotPawn::ApplyPose(const FSCBotPose& Pose)
{
	SetActorTransform(Pose.Actor, false, nullptr, ETeleportType::TeleportPhysics);
	if (Body)
	{
		Body->SetRelativeRotation(Pose.Body);
	}
	if (WeaponPivot)
	{
		WeaponPivot->SetRelativeRotation(Pose.WeaponA);
	}
	if (WeaponPivotB)
	{
		WeaponPivotB->SetRelativeRotation(Pose.WeaponB);
	}
	for (USceneComponent* W : Wheels)
	{
		W->SetRelativeRotation(FRotator(Pose.WheelRoll, 0.f, 0.f));
	}
}

FText ASCBotPawn::GetDisplayName() const
{
	return Bot.Nickname.IsEmpty() ? LOCTEXT("Unnamed", "Unnamed bot") : Bot.Nickname;
}

// ---------------------------------------------------------------------------
// Control

void ASCBotPawn::SetMoveInput(const FVector& WorldDirection)
{
	MoveInput = bInputLocked ? FVector::ZeroVector : FVector(WorldDirection.X, WorldDirection.Y, 0.f).GetClampedToMaxSize(1.f);
}

void ASCBotPawn::SetInputLocked(bool bLocked)
{
	bInputLocked = bLocked;
	if (bLocked)
	{
		MoveInput = FVector::ZeroVector;
		Combat.SetBlockHeld(false);
	}
}

void ASCBotPawn::PressAttack(ESCAttackButton Button)
{
	if (bKnockedOut || bInputLocked)
	{
		return;
	}
	Combat.Press(Button);
	static const TCHAR* Labels[] = { TEXT("L"), TEXT("H"), TEXT("S"), TEXT("OC") };
	RecordInput(Labels[static_cast<int32>(Button)]);
}

void ASCBotPawn::SetBlock(bool bHeld)
{
	if (bHeld && !Combat.IsBlockHeld())
	{
		RecordInput(TEXT("B"));
	}
	Combat.SetBlockHeld(bHeld && !bKnockedOut && !bInputLocked);
}

void ASCBotPawn::PressDash()
{
	if (bKnockedOut || bInputLocked || DashCooldown > 0.f || !bGrounded || ControlFactor() < 0.9f)
	{
		return;
	}
	const FVector Dir = MoveInput.SizeSquared() > 0.01f ? MoveInput.GetSafeNormal() : GetActorForwardVector();
	Velocity += Dir * DashSpeed * Damage.DriveMultiplier();
	DashCooldown = DashCooldownSeconds;
	RecordInput(TEXT("D"));
}

void ASCBotPawn::ToggleLockOn()
{
	bLockOn = !bLockOn;
}

void ASCBotPawn::RecordInput(const TCHAR* Label)
{
	FSCInputRecord R;
	R.Label = Label;
	R.Frame = Combat.GetFrame();
	InputHistory.Add(MoveTemp(R));
	if (InputHistory.Num() > InputHistoryLength)
	{
		InputHistory.RemoveAt(0);
	}
}

// ---------------------------------------------------------------------------
// Tick

void ASCBotPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bReplayMode)
	{
		// The match drives this bot's pose from the replay buffer.
		return;
	}
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);

	StepAccumulator += Dt;
	int32 Steps = 0;
	while (StepAccumulator >= StepSeconds && Steps < MaxStepsPerFrame)
	{
		StepAccumulator -= StepSeconds;
		FixedStep();
		++Steps;
	}
	if (Steps == MaxStepsPerFrame)
	{
		// Running slow: drop the backlog rather than spiral.
		StepAccumulator = 0.f;
	}

	UpdateMovement(Dt);
	UpdateAssist(Dt);
	UpdateVisuals(Dt);
	UpdateFx(Dt);
	UpdateCamera(Dt);
}

// ---------------------------------------------------------------------------
// Combat

void ASCBotPawn::FixedStep()
{
	if (bKnockedOut)
	{
		return;
	}
	FSCAttackHit Hit;
	if (Combat.Step(Hit))
	{
		TryLandHit(Hit);
	}
	if (Combat.ConsumeBackfire())
	{
		// Overcharge blew the fuse: the power core takes it.
		EmitSparks(SlotWorldLocation(ESCPartSlot::PowerCore), FVector::UpVector, 40, 700.f);
		EmitSmoke(SlotWorldLocation(ESCPartSlot::PowerCore), 0.6f);
		ApplyReport(Damage.ApplyDirect(ESCPartSlot::PowerCore, BackfireDamage));
		AssistLog.Add(TEXT("OVERCHARGE BACKFIRE"));
	}
}

void ASCBotPawn::TryLandHit(const FSCAttackHit& Hit)
{
	ASCBotPawn* Target = Opponent.Get();
	const FSCMove* Move = Hit.GetMove();
	if (!Target || !Move || Target->IsKnockedOut())
	{
		return;
	}

	// Reach is measured hull to hull; arc around the bot's facing.
	if (GetHullGap(Target) > Move->Reach)
	{
		return;
	}
	const FVector ToTarget = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	if (Move->ArcDegrees < 360.f)
	{
		const float Cos = FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(), ToTarget);
		if (Cos < FMath::Cos(FMath::DegreesToRadians(Move->ArcDegrees * 0.5f)))
		{
			return;
		}
	}
	// A bot flying overhead is out of reach of ground attacks.
	if (FMath::Abs(Target->GetActorLocation().Z - GetActorLocation().Z) > 90.f)
	{
		return;
	}

	const FSCHitResult Result = Target->ReceiveAttack(Hit, this);
	if ((Result.Outcome == ESCHitOutcome::Hit || Result.Outcome == ESCHitOutcome::Blocked) && Result.Damage > 0.f)
	{
		OnDamageDealt.Broadcast(this, Result.Damage);
	}
	if (Result.Outcome == ESCHitOutcome::Parried)
	{
		Combat.OnParried();
		HeldBy.Reset();
	}
	else
	{
		Combat.OnAttackConnected(Result);
	}

	LastHit.bValid = true;
	LastHit.MoveName = Move->Name;
	LastHit.Outcome = Result.Outcome;
	LastHit.Damage = Result.Damage;
	LastHit.Startup = Move->Startup;
	LastHit.Active = Combat.GetActiveFrames();
	LastHit.Recovery = Move->Recovery;
	switch (Result.Outcome)
	{
	case ESCHitOutcome::Hit: LastHit.Advantage = Result.Stun > 0 ? Result.Stun - (LastHit.Active - 1) - Move->Recovery : -(LastHit.Active - 1) - Move->Recovery; break;
	case ESCHitOutcome::Blocked: LastHit.Advantage = Result.Stun - (LastHit.Active - 1) - Move->Recovery; break;
	case ESCHitOutcome::Parried: LastHit.Advantage = -FSCCombatState::ParriedStun; break;
	default: break;
	}
}

FSCHitResult ASCBotPawn::ReceiveAttack(const FSCAttackHit& Hit, ASCBotPawn* Attacker)
{
	const FSCMove* Move = Hit.GetMove();
	const ESCHitZone Zone = ZoneFrom(Attacker, Move);
	FSCHitResult Result = Combat.ReceiveHit(Hit);

	const FVector Away = (GetActorLocation() - Attacker->GetActorLocation()).GetSafeNormal2D();
	const FVector Contact = GetActorLocation() - Away * HalfLength + FVector(0.f, 0.f, 10.f);

	switch (Result.Outcome)
	{
	case ESCHitOutcome::Parried:
		EmitSparks(Contact, -Away, 30, 900.f);
		AssistLog.Add(TEXT("PARRY"));
		return Result;
	case ESCHitOutcome::Ignored:
		return Result;
	default:
		break;
	}

	const FSCDamageReport Report = Damage.ApplyHit(Result.Damage, Zone);
	Result.Damage = Report.Total;
	EmitSparks(Contact, -Away, FMath::Clamp(FMath::RoundToInt(Report.Total * 2.f), 4, 40), Result.Outcome == ESCHitOutcome::Blocked ? 450.f : 750.f);

	Velocity += Away * Result.Knockback * CmPerMetre;
	if (Result.Launch > 0.f)
	{
		Velocity.Z = FMath::Max(Velocity.Z, Result.Launch * CmPerMetre);
		bGrounded = false;
	}
	if (Result.bHeld)
	{
		HeldBy = Attacker;
	}

	LastImpact = FMath::Clamp(Report.Total * 4.f, 0.f, 100.f);
	FireAssist(ESCAssistEvent::ImpactDetected);
	ApplyReport(Report);
	return Result;
}

ESCHitZone ASCBotPawn::ZoneFrom(const ASCBotPawn* Attacker, const FSCMove* Move) const
{
	// Overheads and launchers come down on the top.
	if (Move && (Move->Launch >= 3.5f || Move->Reach <= 0.f))
	{
		return ESCHitZone::Top;
	}
	const FVector FromAttacker = (Attacker->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const float Cos = FVector::DotProduct(GetActorForwardVector().GetSafeNormal2D(), FromAttacker);
	if (Cos > 0.707f)
	{
		return ESCHitZone::Front;
	}
	return Cos < -0.707f ? ESCHitZone::Rear : ESCHitZone::Side;
}

void ASCBotPawn::ApplyReport(const FSCDamageReport& Report)
{
	bool bProfileChanged = false;
	for (ESCPartSlot Slot : Report.NewlyDisabled)
	{
		ScorchSlot(Slot);
		EmitSparks(SlotWorldLocation(Slot), FVector::UpVector, 30, 600.f);
		bProfileChanged |= Slot == ESCPartSlot::Weapon || Slot == ESCPartSlot::PowerCore;
		if (Slot == ESCPartSlot::Controller)
		{
			Assist.Reset();
			AssistLog.Add(TEXT("CONTROLLER DOWN: assist offline"));
		}
	}
	if (bProfileChanged)
	{
		RefreshProfile();
	}
	if (Report.bKnockedOut)
	{
		KnockOut(false);
	}
}

void ASCBotPawn::RefreshProfile()
{
	FSCCombatProfile P = BaseProfile;
	P.bWeaponOnline = Damage.IsWeaponOnline();
	P.bOverchargeOnline = !Damage.GetPart(ESCPartSlot::PowerCore).IsDisabled();
	Combat.SetProfile(P);
}

void ASCBotPawn::KnockOut(bool bRingOut)
{
	if (bKnockedOut)
	{
		return;
	}
	if (bInfiniteHealth && !bRingOut)
	{
		// Training dummy: patch it up and keep going.
		const FVector Loc = GetActorLocation();
		const FRotator Rot = GetActorRotation();
		const FVector Vel = Velocity;
		Damage.Init(Bot.Loadout);
		Combat.Init(BaseProfile, static_cast<int32>(GetUniqueID()));
		BuildVisuals();
		SetActorLocationAndRotation(Loc, Rot);
		Velocity = Vel;
		return;
	}
	bKnockedOut = true;
	bRingedOut = bRingOut;
	Combat.Disable();
	Combat.SetBlockHeld(false);
	MoveInput = FVector::ZeroVector;
	HeldBy.Reset();
	EmitSmoke(GetActorLocation() + FVector(0.f, 0.f, 30.f), 1.2f);
	OnKnockedOut.Broadcast(this, bRingOut);
}

float ASCBotPawn::GetHullGap(const ASCBotPawn* Other) const
{
	if (!Other)
	{
		return BIG_NUMBER;
	}
	const float Centre = FVector::Dist2D(GetActorLocation(), Other->GetActorLocation());
	return FMath::Max(0.f, Centre - HalfLength - Other->HalfLength) / CmPerMetre;
}

float ASCBotPawn::GetEdgeDistance() const
{
	if (!bHasArena)
	{
		return 10.f;
	}
	const FVector Local = GetActorLocation() - ArenaCenter;
	const float ToEdge = ArenaHalfExtent - FMath::Max(FMath::Abs(Local.X), FMath::Abs(Local.Y));
	return FMath::Max(0.f, ToEdge - HalfLength) / CmPerMetre;
}

// ---------------------------------------------------------------------------
// Movement

float ASCBotPawn::ControlFactor() const
{
	switch (Combat.GetPhase())
	{
	case ESCCombatPhase::Idle:
		return Combat.IsBlockHeld() ? 0.35f : 1.f;
	case ESCCombatPhase::Startup:
	case ESCCombatPhase::Active:
	case ESCCombatPhase::Recovery:
		return 0.25f;
	default:
		return 0.f;
	}
}

void ASCBotPawn::UpdateMovement(float Dt)
{
	DashCooldown = FMath::Max(0.f, DashCooldown - Dt);
	AutoBrakeTime = FMath::Max(0.f, AutoBrakeTime - Dt);

	// Battery: full drain over the power core's runtime at full power, slower when idling.
	const float RuntimeSeconds = FMath::Max(Stats.RuntimeMinutes, 1.f) * 60.f;
	const float Load = 0.35f + 0.5f * MoveInput.Size() + (Combat.IsFree() ? 0.f : 0.15f);
	Battery = FMath::Max(0.f, Battery - 100.f / RuntimeSeconds * Load * Dt);

	// Pinned by a clamp or saw: ride along in front of the attacker.
	ASCBotPawn* Holder = HeldBy.Get();
	if (Holder && Combat.GetPhase() == ESCCombatPhase::Held && Holder->GetCombat().IsHolding())
	{
		const FVector Front = Holder->GetActorLocation() + Holder->GetActorForwardVector() * (Holder->HalfLength + HalfLength + 4.f);
		SetActorLocation(FVector(Front.X, Front.Y, GetActorLocation().Z), true);
		Velocity = Holder->Velocity;
		return;
	}
	HeldBy.Reset();

	const float Control = bKnockedOut ? 0.f : ControlFactor();
	float Drive = Damage.DriveMultiplier() * (Battery > 0.f ? 1.f : 0.3f);
	if (!Bot.Loadout.GetPart(ESCPartSlot::Locomotion))
	{
		Drive *= 0.2f;
	}
	const float TopSpeed = FMath::Max(Stats.TopSpeedMps, 1.5f) * CmPerMetre * Drive;
	const float Accel = FMath::Max(Stats.AccelerationMps2, 2.f) * CmPerMetre * Drive;

	FVector Planar(Velocity.X, Velocity.Y, 0.f);
	if (bGrounded)
	{
		FVector Desired = MoveInput * TopSpeed * Control;
		if (AutoBrakeTime > 0.f)
		{
			Desired = FVector::ZeroVector;
		}
		const float Rate = AutoBrakeTime > 0.f ? 3000.f : (Planar.Size() > TopSpeed + 1.f ? FMath::Max(Accel, SlideFriction) : Accel);
		Planar = FMath::VInterpConstantTo(Planar, Desired, Dt, Rate);

		// Lunging moves drive the bot forward through their startup.
		const float Lunge = Combat.GetLunge() * CmPerMetre;
		if (Lunge > 0.f)
		{
			const FVector Fwd = GetActorForwardVector().GetSafeNormal2D();
			const float Along = FVector::DotProduct(Planar, Fwd);
			if (Along < Lunge)
			{
				Planar += Fwd * (Lunge - Along);
			}
		}
	}
	Velocity.X = Planar.X;
	Velocity.Y = Planar.Y;
	if (!bGrounded)
	{
		Velocity.Z -= Gravity * Dt;
	}

	// Move with a sweep; slide along whatever stops us.
	FHitResult Blocked;
	AddActorWorldOffset(Velocity * Dt, true, &Blocked);
	if (Blocked.bBlockingHit)
	{
		const FVector Remaining = Velocity * Dt * (1.f - Blocked.Time);
		Velocity = FVector::VectorPlaneProject(Velocity, Blocked.ImpactNormal);
		AddActorWorldOffset(FVector::VectorPlaneProject(Remaining, Blocked.ImpactNormal), true);
	}

	// Ground check.
	FHitResult Ground;
	const FVector Start = GetActorLocation();
	const FVector End = Start - FVector(0.f, 0.f, HalfHeight + 6.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BotGround), false, this);
	if (Opponent.IsValid())
	{
		Params.AddIgnoredActor(Opponent.Get());
	}
	const bool bHitGround = GetWorld()->LineTraceSingleByChannel(Ground, Start, End, ECC_Visibility, Params);
	if (bHitGround && Velocity.Z <= 0.f)
	{
		if (!bGrounded && Velocity.Z < -300.f)
		{
			EmitSparks(Ground.ImpactPoint, FVector::UpVector, 12, 400.f);
		}
		bGrounded = true;
		Velocity.Z = 0.f;
		SetActorLocation(FVector(Start.X, Start.Y, Ground.ImpactPoint.Z + HalfHeight + 0.5f));
	}
	else
	{
		bGrounded = false;
	}

	// Over the edge.
	if (bHasArena && !bKnockedOut && GetActorLocation().Z < ArenaCenter.Z - RingOutDrop)
	{
		KnockOut(true);
	}

	UpdateFacing(Dt, Control);
}

void ASCBotPawn::UpdateFacing(float Dt, float Control)
{
	if (Control <= 0.f)
	{
		return;
	}
	const USCBotPartDefinition* Loco = Bot.Loadout.GetPart(ESCPartSlot::Locomotion);
	float Rate = TurnRateFor(Loco ? Loco->Locomotion : ESCLocomotion::None) * FMath::Max(0.3f, Damage.DriveMultiplier());
	if (!Combat.IsFree())
	{
		// Attacks track a little.
		Rate *= 0.35f;
	}

	FVector FaceDir = FVector::ZeroVector;
	if (bLockOn && Opponent.IsValid() && !Opponent->IsKnockedOut())
	{
		FaceDir = (Opponent->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	}
	else if (MoveInput.SizeSquared() > 0.04f)
	{
		FaceDir = MoveInput.GetSafeNormal2D();
	}
	if (FaceDir.IsNearlyZero())
	{
		return;
	}
	const float CurrentYaw = GetActorRotation().Yaw;
	const float TargetYaw = FaceDir.Rotation().Yaw;
	const float NewYaw = CurrentYaw + FMath::Clamp(FMath::FindDeltaAngleDegrees(CurrentYaw, TargetYaw), -Rate * Dt, Rate * Dt);
	SetActorRotation(FRotator(0.f, NewYaw, 0.f));
}

void ASCBotPawn::UpdateCamera(float Dt)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !bLockOn || !Opponent.IsValid())
	{
		return;
	}
	// Lock-on: swing the camera to keep both bots in view.
	const FVector Mid = (GetActorLocation() + Opponent->GetActorLocation()) * 0.5f;
	const FVector Look = Mid - GetActorLocation();
	if (Look.Size2D() < 30.f)
	{
		return;
	}
	FRotator Control = PC->GetControlRotation();
	const float TargetYaw = Look.Rotation().Yaw;
	Control.Yaw = FMath::FixedTurn(Control.Yaw, TargetYaw, 240.f * Dt);
	PC->SetControlRotation(Control);
}

// ---------------------------------------------------------------------------
// Assist code

FSCAssistSensors ASCBotPawn::ReadSensors() const
{
	FSCAssistSensors S;
	S.ImpactForce = LastImpact;
	S.EdgeDistance = GetEdgeDistance();
	S.Heat = Combat.GetHeat();
	S.Battery = Battery;
	S.EnemyDistance = Opponent.IsValid() ? GetHullGap(Opponent.Get()) : 10.f;
	S.Speed = GetPlanarVelocity().Size() / CmPerMetre;
	return S;
}

void ASCBotPawn::FireAssist(ESCAssistEvent Event)
{
	if (!IsAssistActive() || bKnockedOut)
	{
		return;
	}
	TArray<FSCAssistOutput> Actions;
	Assist.Fire(Event, ReadSensors(), Actions);
	ApplyAssist(Actions);
}

void ASCBotPawn::UpdateAssist(float Dt)
{
	if (!IsAssistActive() || bKnockedOut)
	{
		return;
	}
	const FSCAssistSensors S = ReadSensors();
	const bool bNearEdge = S.EdgeDistance < NearEdgeMetres;
	const bool bHeatCritical = S.Heat >= FSCCombatState::CriticalHeat;
	const bool bBatteryLow = S.Battery < BatteryLowPercent;
	const bool bEnemyClose = S.EnemyDistance < EnemyCloseMetres;
	if (bNearEdge && !bWasNearEdge) FireAssist(ESCAssistEvent::ProximityToEdge);
	if (bHeatCritical && !bWasHeatCritical) FireAssist(ESCAssistEvent::HeatCritical);
	if (bBatteryLow && !bWasBatteryLow) FireAssist(ESCAssistEvent::BatteryLow);
	if (bEnemyClose && !bWasEnemyClose) FireAssist(ESCAssistEvent::EnemyClose);
	bWasNearEdge = bNearEdge;
	bWasHeatCritical = bHeatCritical;
	bWasBatteryLow = bBatteryLow;
	bWasEnemyClose = bEnemyClose;

	TArray<FSCAssistOutput> Actions;
	Assist.Tick(Dt, S, Actions);
	ApplyAssist(Actions);
}

void ASCBotPawn::ApplyAssist(const TArray<FSCAssistOutput>& Actions)
{
	for (const FSCAssistOutput& A : Actions)
	{
		switch (A.Action)
		{
		case ESCAssistAction::Brace:
			Combat.Brace(1.f);
			break;
		case ESCAssistAction::AutoBrake:
			AutoBrakeTime = 0.4f;
			break;
		case ESCAssistAction::EmergencyVent:
			Combat.EmergencyVent();
			EmitSmoke(SlotWorldLocation(ESCPartSlot::Weapon) + FVector(0.f, 0.f, 20.f), 0.5f);
			break;
		case ESCAssistAction::EvadeEdge:
			if (bHasArena)
			{
				Velocity += (ArenaCenter - GetActorLocation()).GetSafeNormal2D() * 300.f;
			}
			break;
		case ESCAssistAction::SpinUpWeapon:
			Combat.SpinUp();
			break;
		default:
			continue;
		}
		AssistLog.Add(SCAssistNames::ActionKeyword(A.Action));
		if (AssistLog.Num() > 6)
		{
			AssistLog.RemoveAt(0);
		}
	}
}

// ---------------------------------------------------------------------------
// Visuals

void ASCBotPawn::LoadMaterials()
{
	// Loaded here, not in the constructor: the materials are made by the editor scripts, which may not
	// have run yet when the module first loads.
	if (!SurfaceMaterial)
	{
		SurfaceMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_SC_Surface.M_SC_Surface"), nullptr, LOAD_NoWarn);
	}
	if (!SmokeMaterial)
	{
		SmokeMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_SC_Smoke.M_SC_Smoke"), nullptr, LOAD_NoWarn);
	}
}

UMaterialInstanceDynamic* ASCBotPawn::MakeMaterial(const FLinearColor& Color, float Metallic, float Roughness, const FLinearColor& Emissive, float EmissiveStrength)
{
	LoadMaterials();
	if (!SurfaceMaterial)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(SurfaceMaterial, this);
	M->SetVectorParameterValue(ParamBaseColor, Color);
	M->SetScalarParameterValue(ParamMetallic, Metallic);
	M->SetScalarParameterValue(ParamRoughness, Roughness);
	M->SetVectorParameterValue(ParamEmissiveColor, Emissive);
	M->SetScalarParameterValue(ParamEmissiveStrength, EmissiveStrength);
	Materials.Add(M);
	return M;
}

USceneComponent* ASCBotPawn::AddPivot(USceneComponent* Parent, const FVector& Location, const FRotator& Rotation)
{
	USceneComponent* Pivot = NewObject<USceneComponent>(this);
	Pivot->SetupAttachment(Parent);
	Pivot->SetRelativeLocationAndRotation(Location, Rotation);
	Pivot->RegisterComponent();
	VisualComponents.Add(Pivot);
	return Pivot;
}

UStaticMeshComponent* ASCBotPawn::AddShape(USceneComponent* Parent, UStaticMesh* Mesh, const FVector& Location, const FRotator& Rotation,
	const FVector& Scale, UMaterialInstanceDynamic* Material)
{
	UStaticMeshComponent* Shape = NewObject<UStaticMeshComponent>(this);
	Shape->SetupAttachment(Parent);
	Shape->SetStaticMesh(Mesh);
	Shape->SetRelativeLocationAndRotation(Location, Rotation);
	Shape->SetRelativeScale3D(Scale);
	Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Material)
	{
		Shape->SetMaterial(0, Material);
	}
	Shape->RegisterComponent();
	VisualComponents.Add(Shape);
	return Shape;
}

UStaticMesh* ASCBotPawn::PartMeshOr(ESCPartSlot Slot, UStaticMesh* Fallback) const
{
	const USCBotPartDefinition* Part = Bot.Loadout.GetPart(Slot);
	if (Part && !Part->Mesh.IsNull())
	{
		if (UStaticMesh* Mesh = Part->Mesh.LoadSynchronous())
		{
			return Mesh;
		}
	}
	return Fallback;
}

void ASCBotPawn::ClearVisuals()
{
	for (USceneComponent* C : VisualComponents)
	{
		if (C)
		{
			C->DestroyComponent();
		}
	}
	VisualComponents.Reset();
	Wheels.Reset();
	Legs.Reset();
	SlotComponents.Reset();
	SlotMaterials.Reset();
	WeaponPivot = nullptr;
	WeaponPivotB = nullptr;
	FlameNozzle = nullptr;
}

void ASCBotPawn::BuildVisuals()
{
	ClearVisuals();
	const FSCBotCosmetics& Look = Bot.Cosmetics;
	const FVector ChassisShape = Look.GetShape(ESCPartSlot::Chassis);
	const FVector ArmorShape = Look.GetShape(ESCPartSlot::Armor);
	const FVector WeaponShape = Look.GetShape(ESCPartSlot::Weapon);

	auto Track = [this](ESCPartSlot Slot, USceneComponent* C, UMaterialInstanceDynamic* M)
	{
		SlotComponents.FindOrAdd(Slot).Add(C);
		if (M && !SlotMaterials.Contains(Slot))
		{
			SlotMaterials.Add(Slot, M);
		}
	};

	// Chassis: the painted hull.
	UMaterialInstanceDynamic* PaintMat = MakeMaterial(Look.Paint, 0.3f, 0.35f);
	UMaterialInstanceDynamic* TrimMat = MakeMaterial(Look.Trim, 0.8f, 0.4f);
	if (Bot.Loadout.GetPart(ESCPartSlot::Chassis))
	{
		Track(ESCPartSlot::Chassis, AddShape(Body, PartMeshOr(ESCPartSlot::Chassis, CubeMesh), FVector::ZeroVector, FRotator::ZeroRotator,
			FVector(0.9f, 0.7f, 0.24f) * ChassisShape, PaintMat), PaintMat);
		// Trim strips along the sides.
		AddShape(Body, CubeMesh, FVector(0.f, 35.f * ChassisShape.Y, 2.f), FRotator::ZeroRotator, FVector(0.86f, 0.02f, 0.06f), TrimMat);
		AddShape(Body, CubeMesh, FVector(0.f, -35.f * ChassisShape.Y, 2.f), FRotator::ZeroRotator, FVector(0.86f, 0.02f, 0.06f), TrimMat);
	}
	else
	{
		// A bare frame: just rails.
		AddShape(Body, CubeMesh, FVector(0.f, 30.f, 0.f), FRotator::ZeroRotator, FVector(0.9f, 0.05f, 0.05f), TrimMat);
		AddShape(Body, CubeMesh, FVector(0.f, -30.f, 0.f), FRotator::ZeroRotator, FVector(0.9f, 0.05f, 0.05f), TrimMat);
	}

	// Armor: top plate and a sloped front.
	if (Bot.Loadout.GetPart(ESCPartSlot::Armor))
	{
		UMaterialInstanceDynamic* ArmorMat = MakeMaterial(Look.Trim, 0.9f, 0.3f);
		Track(ESCPartSlot::Armor, AddShape(Body, PartMeshOr(ESCPartSlot::Armor, CubeMesh), FVector(-4.f, 0.f, 14.f), FRotator::ZeroRotator,
			FVector(0.84f, 0.74f, 0.05f) * ArmorShape, ArmorMat), ArmorMat);
		Track(ESCPartSlot::Armor, AddShape(Body, CubeMesh, FVector(40.f, 0.f, 6.f), FRotator(-35.f, 0.f, 0.f),
			FVector(0.2f, 0.72f, 0.04f) * ArmorShape, ArmorMat), ArmorMat);
	}

	// Locomotion.
	UMaterialInstanceDynamic* RubberMat = MakeMaterial(RubberColor, 0.f, 0.75f);
	const USCBotPartDefinition* Loco = Bot.Loadout.GetPart(ESCPartSlot::Locomotion);
	const ESCLocomotion LocoType = Loco ? Loco->Locomotion : ESCLocomotion::None;
	if (LocoType == ESCLocomotion::Wheels)
	{
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector At((i < 2 ? 26.f : -26.f), (i % 2 ? 40.f : -40.f), -7.f);
			USceneComponent* Hub = AddPivot(Body, At);
			// Cylinder axis is Z; roll it onto Y so it rolls forward.
			Track(ESCPartSlot::Locomotion, AddShape(Hub, PartMeshOr(ESCPartSlot::Locomotion, CylinderMesh), FVector::ZeroVector, FRotator(0.f, 0.f, 90.f),
				FVector(0.22f, 0.22f, 0.09f), RubberMat), RubberMat);
			AddShape(Hub, CubeMesh, FVector(0.f, 0.f, 0.f), FRotator(0.f, 0.f, 0.f), FVector(0.16f, 0.095f, 0.03f), TrimMat);
			Wheels.Add(Hub);
		}
	}
	else if (LocoType == ESCLocomotion::Treads)
	{
		for (float Y : { -42.f, 42.f })
		{
			Track(ESCPartSlot::Locomotion, AddShape(Body, PartMeshOr(ESCPartSlot::Locomotion, CubeMesh), FVector(0.f, Y, -6.f), FRotator::ZeroRotator,
				FVector(0.96f, 0.14f, 0.24f), RubberMat), RubberMat);
			for (float X : { -36.f, 0.f, 36.f })
			{
				USceneComponent* Hub = AddPivot(Body, FVector(X, Y * 1.18f, -6.f));
				AddShape(Hub, CylinderMesh, FVector::ZeroVector, FRotator(0.f, 0.f, 90.f), FVector(0.16f, 0.16f, 0.02f), TrimMat);
				Wheels.Add(Hub);
			}
		}
	}
	else if (LocoType == ESCLocomotion::Legs)
	{
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector At((i < 2 ? 28.f : -28.f), (i % 2 ? 34.f : -34.f), 0.f);
			USceneComponent* Hip = AddPivot(Body, At);
			Track(ESCPartSlot::Locomotion, AddShape(Hip, PartMeshOr(ESCPartSlot::Locomotion, CubeMesh), FVector(0.f, 0.f, -12.f), FRotator::ZeroRotator,
				FVector(0.07f, 0.07f, 0.26f), TrimMat), TrimMat);
			AddShape(Hip, SphereMesh, FVector(0.f, 0.f, -24.f), FRotator::ZeroRotator, FVector(0.1f), RubberMat);
			Legs.Add(Hip);
		}
	}
	else
	{
		// No drive fitted: skids.
		AddShape(Body, CubeMesh, FVector(0.f, 0.f, -14.f), FRotator::ZeroRotator, FVector(0.8f, 0.6f, 0.06f), RubberMat);
	}

	// Power core: a glowing cell on the back. Controller: a box with a status light.
	if (Bot.Loadout.GetPart(ESCPartSlot::PowerCore))
	{
		UMaterialInstanceDynamic* CoreMat = MakeMaterial(FLinearColor(0.02f, 0.02f, 0.02f), 0.5f, 0.3f, CoreGlow, 18.f);
		Track(ESCPartSlot::PowerCore, AddShape(Body, PartMeshOr(ESCPartSlot::PowerCore, CylinderMesh), FVector(-30.f, 0.f, 19.f), FRotator::ZeroRotator,
			FVector(0.2f, 0.2f, 0.1f), CoreMat), CoreMat);
	}
	if (Bot.Loadout.GetPart(ESCPartSlot::Controller))
	{
		UMaterialInstanceDynamic* LedMat = MakeMaterial(FLinearColor(0.02f, 0.02f, 0.02f), 0.f, 0.4f, LedGreen, 25.f);
		Track(ESCPartSlot::Controller, AddShape(Body, PartMeshOr(ESCPartSlot::Controller, CubeMesh), FVector(-8.f, 22.f, 18.f), FRotator::ZeroRotator,
			FVector(0.14f, 0.12f, 0.05f), TrimMat), LedMat);
		AddShape(Body, SphereMesh, FVector(-2.f, 22.f, 21.f), FRotator::ZeroRotator, FVector(0.03f), LedMat);
	}

	// Weapon.
	UMaterialInstanceDynamic* SteelMat = MakeMaterial(SteelColor, 1.f, 0.25f);
	const USCBotPartDefinition* WeaponPart = Bot.Loadout.GetPart(ESCPartSlot::Weapon);
	const ESCWeaponArchetype Archetype = WeaponPart ? WeaponPart->Weapon : ESCWeaponArchetype::None;
	UStaticMesh* WeaponMesh = PartMeshOr(ESCPartSlot::Weapon, nullptr);
	auto WeaponShapeAdd = [&](USceneComponent* Parent, UStaticMesh* Fallback, const FVector& At, const FRotator& Rot, const FVector& Scale)
	{
		UStaticMeshComponent* C = AddShape(Parent, Fallback, At, Rot, Scale * WeaponShape, SteelMat);
		Track(ESCPartSlot::Weapon, C, SteelMat);
		return C;
	};

	switch (Archetype)
	{
	case ESCWeaponArchetype::Spinner:
	{
		// Horizontal bar blade in front, on a post.
		WeaponPivot = AddPivot(Body, FVector(44.f, 0.f, 2.f));
		WeaponShapeAdd(WeaponPivot, WeaponMesh ? WeaponMesh : CylinderMesh, FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.8f, 0.8f, 0.035f));
		WeaponShapeAdd(WeaponPivot, CubeMesh, FVector(36.f, 0.f, 0.f), FRotator::ZeroRotator, FVector(0.1f, 0.06f, 0.06f));
		WeaponShapeAdd(WeaponPivot, CubeMesh, FVector(-36.f, 0.f, 0.f), FRotator::ZeroRotator, FVector(0.1f, 0.06f, 0.06f));
		AddShape(Body, CylinderMesh, FVector(44.f, 0.f, -4.f), FRotator::ZeroRotator, FVector(0.08f, 0.08f, 0.12f), TrimMat);
		break;
	}
	case ESCWeaponArchetype::Hammer:
	{
		// Arm hinged at the top centre; rests folded back, swings over the top and down in front.
		WeaponPivot = AddPivot(Body, FVector(-4.f, 0.f, 18.f));
		WeaponShapeAdd(WeaponPivot, CubeMesh, FVector(32.f, 0.f, 0.f), FRotator::ZeroRotator, FVector(0.64f, 0.06f, 0.06f));
		WeaponShapeAdd(WeaponPivot, WeaponMesh ? WeaponMesh : CubeMesh, FVector(66.f, 0.f, 0.f), FRotator::ZeroRotator, FVector(0.16f, 0.24f, 0.18f));
		AddShape(Body, CylinderMesh, FVector(-4.f, 0.f, 18.f), FRotator(0.f, 0.f, 90.f), FVector(0.1f, 0.1f, 0.2f), TrimMat);
		break;
	}
	case ESCWeaponArchetype::Flipper:
	{
		// Wedge plate hinged at the front edge of the hull.
		WeaponPivot = AddPivot(Body, FVector(38.f, 0.f, 8.f));
		WeaponShapeAdd(WeaponPivot, WeaponMesh ? WeaponMesh : CubeMesh, FVector(18.f, 0.f, 0.f), FRotator::ZeroRotator, FVector(0.4f, 0.68f, 0.035f));
		break;
	}
	case ESCWeaponArchetype::Clamp:
	{
		// Two jaws, each on its own hinge.
		WeaponPivot = AddPivot(Body, FVector(40.f, -22.f, 4.f));
		WeaponPivotB = AddPivot(Body, FVector(40.f, 22.f, 4.f));
		WeaponShapeAdd(WeaponPivot, WeaponMesh ? WeaponMesh : CubeMesh, FVector(22.f, 0.f, 0.f), FRotator::ZeroRotator, FVector(0.46f, 0.06f, 0.12f));
		WeaponShapeAdd(WeaponPivotB, WeaponMesh ? WeaponMesh : CubeMesh, FVector(22.f, 0.f, 0.f), FRotator::ZeroRotator, FVector(0.46f, 0.06f, 0.12f));
		WeaponShapeAdd(WeaponPivot, CubeMesh, FVector(44.f, 5.f, 0.f), FRotator::ZeroRotator, FVector(0.04f, 0.1f, 0.12f));
		WeaponShapeAdd(WeaponPivotB, CubeMesh, FVector(44.f, -5.f, 0.f), FRotator::ZeroRotator, FVector(0.04f, 0.1f, 0.12f));
		break;
	}
	case ESCWeaponArchetype::Flame:
	{
		// Fuel tank on the back, nozzle out the front.
		WeaponPivot = AddPivot(Body, FVector(46.f, 0.f, 6.f));
		FlameNozzle = WeaponShapeAdd(WeaponPivot, WeaponMesh ? WeaponMesh : CylinderMesh, FVector(6.f, 0.f, 0.f), FRotator(90.f, 0.f, 0.f), FVector(0.1f, 0.1f, 0.26f));
		UMaterialInstanceDynamic* TankMat = MakeMaterial(FLinearColor(0.7f, 0.12f, 0.04f), 0.4f, 0.35f);
		AddShape(Body, CylinderMesh, FVector(-22.f, 0.f, 24.f), FRotator(90.f, 0.f, 0.f), FVector(0.22f, 0.22f, 0.4f), TankMat);
		break;
	}
	case ESCWeaponArchetype::Saw:
	{
		// Arm over the front with a vertical disc that spins.
		WeaponPivot = AddPivot(Body, FVector(16.f, 0.f, 16.f));
		WeaponShapeAdd(WeaponPivot, CubeMesh, FVector(18.f, 0.f, 0.f), FRotator::ZeroRotator, FVector(0.4f, 0.06f, 0.06f));
		WeaponPivotB = AddPivot(WeaponPivot, FVector(40.f, 0.f, 0.f));
		WeaponShapeAdd(WeaponPivotB, WeaponMesh ? WeaponMesh : CylinderMesh, FVector::ZeroVector, FRotator(0.f, 0.f, 90.f), FVector(0.46f, 0.46f, 0.02f));
		break;
	}
	default:
	{
		// Ram: a plow on the front.
		WeaponPivot = AddPivot(Body, FVector(46.f, 0.f, -2.f));
		AddShape(WeaponPivot, CubeMesh, FVector::ZeroVector, FRotator(-35.f, 0.f, 0.f), FVector(0.1f, 0.74f, 0.22f), TrimMat);
		break;
	}
	}

	WeaponAngle = 0.f;
	WeaponSpin = 0.f;

	// Parts already broken (bot carried damage in): show it.
	for (int32 i = 0; i < FSCDamageModel::NumSlots; ++i)
	{
		if (Damage.GetPart(static_cast<ESCPartSlot>(i)).IsDisabled())
		{
			ScorchSlot(static_cast<ESCPartSlot>(i));
		}
	}
}

void ASCBotPawn::ScorchSlot(ESCPartSlot Slot)
{
	if (TObjectPtr<UMaterialInstanceDynamic>* M = SlotMaterials.Find(Slot))
	{
		if (UMaterialInstanceDynamic* Mat = M->Get())
		{
			if (Slot == ESCPartSlot::Controller)
			{
				Mat->SetVectorParameterValue(ParamEmissiveColor, LedRed);
				return;
			}
			Mat->SetVectorParameterValue(ParamBaseColor, ScorchColor);
			Mat->SetScalarParameterValue(ParamRoughness, 0.95f);
			Mat->SetScalarParameterValue(ParamMetallic, 0.2f);
			Mat->SetScalarParameterValue(ParamEmissiveStrength, 0.f);
		}
	}
	// A dead armor plate hangs off askew.
	if (Slot == ESCPartSlot::Armor)
	{
		if (TArray<TObjectPtr<USceneComponent>>* Parts = SlotComponents.Find(Slot))
		{
			for (USceneComponent* C : *Parts)
			{
				C->AddRelativeRotation(FRotator(8.f, 0.f, 14.f));
				C->AddRelativeLocation(FVector(0.f, 8.f, -3.f));
			}
		}
	}
}

FVector ASCBotPawn::SlotWorldLocation(ESCPartSlot Slot) const
{
	FVector Local = FVector::ZeroVector;
	switch (Slot)
	{
	case ESCPartSlot::Locomotion: Local = FVector(-20.f, 40.f, -6.f); break;
	case ESCPartSlot::Armor: Local = FVector(10.f, 0.f, 16.f); break;
	case ESCPartSlot::Weapon: Local = FVector(48.f, 0.f, 8.f); break;
	case ESCPartSlot::PowerCore: Local = FVector(-30.f, 0.f, 22.f); break;
	case ESCPartSlot::Controller: Local = FVector(-8.f, 22.f, 20.f); break;
	default: Local = FVector(0.f, 0.f, 12.f); break;
	}
	return GetActorTransform().TransformPosition(Local);
}

float ASCBotPawn::WeaponPose() const
{
	const FSCMove* Move = Combat.GetMove();
	if (!Move)
	{
		return 0.f;
	}
	const float Frame = static_cast<float>(Combat.GetPhaseFrame());
	switch (Combat.GetPhase())
	{
	case ESCCombatPhase::Startup: return -FMath::Clamp(Frame / FMath::Max(1, Move->Startup), 0.f, 1.f);
	case ESCCombatPhase::Active: return 1.f;
	case ESCCombatPhase::Recovery: return 1.f - FMath::Clamp(Frame / FMath::Max(1, Move->Recovery), 0.f, 1.f);
	default: return 0.f;
	}
}

void ASCBotPawn::UpdateVisuals(float Dt)
{
	const USCBotPartDefinition* WeaponPart = Bot.Loadout.GetPart(ESCPartSlot::Weapon);
	const ESCWeaponArchetype Archetype = WeaponPart ? WeaponPart->Weapon : ESCWeaponArchetype::None;
	const bool bWeaponOnline = Damage.IsWeaponOnline() && !bKnockedOut;
	const float Pose = bWeaponOnline ? WeaponPose() : 0.f;
	const bool bStriking = Combat.GetPhase() == ESCCombatPhase::Active;

	// Rest, windup and strike angles per weapon; the strike snaps, everything else eases.
	auto PoseAngle = [Pose](float Rest, float Windup, float Strike)
	{
		return Pose < 0.f ? FMath::Lerp(Rest, Windup, -Pose) : FMath::Lerp(Rest, Strike, Pose);
	};
	auto Ease = [this, Dt, bStriking](float Target)
	{
		WeaponAngle = FMath::FInterpTo(WeaponAngle, Target, Dt, bStriking ? 40.f : 12.f);
		return WeaponAngle;
	};

	switch (Archetype)
	{
	case ESCWeaponArchetype::Spinner:
		if (WeaponPivot)
		{
			const float Rpm = bWeaponOnline ? 120.f + 900.f * Combat.GetSpin() + (bStriking ? 600.f : 0.f) : 0.f;
			WeaponSpin = FMath::Fmod(WeaponSpin + Rpm * 6.f * Dt, 360.f);
			WeaponPivot->SetRelativeRotation(FRotator(0.f, WeaponSpin, 0.f));
		}
		break;
	case ESCWeaponArchetype::Hammer:
		if (WeaponPivot)
		{
			WeaponPivot->SetRelativeRotation(FRotator(Ease(PoseAngle(150.f, 175.f, -20.f)), 0.f, 0.f));
		}
		break;
	case ESCWeaponArchetype::Flipper:
		if (WeaponPivot)
		{
			WeaponPivot->SetRelativeRotation(FRotator(Ease(PoseAngle(-14.f, -18.f, 60.f)), 0.f, 0.f));
		}
		break;
	case ESCWeaponArchetype::Clamp:
		if (WeaponPivot && WeaponPivotB)
		{
			const float Open = Combat.IsHolding() ? 4.f : Ease(PoseAngle(-30.f, -45.f, 4.f));
			WeaponPivot->SetRelativeRotation(FRotator(0.f, Open, 0.f));
			WeaponPivotB->SetRelativeRotation(FRotator(0.f, -Open, 0.f));
		}
		break;
	case ESCWeaponArchetype::Saw:
		if (WeaponPivot && WeaponPivotB)
		{
			WeaponPivot->SetRelativeRotation(FRotator(Ease(PoseAngle(18.f, 26.f, -22.f)), 0.f, 0.f));
			const float Rpm = bWeaponOnline ? 300.f + (Combat.IsFree() ? 0.f : 1200.f) : 0.f;
			WeaponSpin = FMath::Fmod(WeaponSpin - Rpm * 6.f * Dt, 360.f);
			WeaponPivotB->SetRelativeRotation(FRotator(WeaponSpin, 0.f, 0.f));
		}
		break;
	case ESCWeaponArchetype::Flame:
		if (bStriking && bWeaponOnline && FlameNozzle)
		{
			const FSCMove* Move = Combat.GetMove();
			const float Reach = (Move ? Move->Reach : 1.f) * CmPerMetre + HalfLength;
			const bool bRing = Move && Move->ArcDegrees >= 360.f;
			FlameTimer += Dt;
			while (FlameTimer > 1.f / 90.f)
			{
				FlameTimer -= 1.f / 90.f;
				FFxParticle P;
				FVector Dir = bRing ? FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector() : GetActorForwardVector();
				Dir = FMath::VRandCone(Dir, FMath::DegreesToRadians(bRing ? 8.f : 12.f));
				P.Position = bRing ? GetActorLocation() + Dir * HalfLength : FlameNozzle->GetComponentLocation() + GetActorForwardVector() * 14.f;
				P.Velocity = Dir * Reach * 2.2f + FVector(0.f, 0.f, 20.f);
				P.MaxLife = P.Life = FMath::FRandRange(0.35f, 0.5f);
				P.Size = 0.08f;
				P.Grow = 0.5f;
				P.Gravity = -150.f;
				P.Drag = 1.5f;
				Flames.Add(P);
			}
		}
		break;
	default:
		break;
	}

	// Overcharge and heat glow on the weapon.
	if (TObjectPtr<UMaterialInstanceDynamic>* M = SlotMaterials.Find(ESCPartSlot::Weapon))
	{
		if (UMaterialInstanceDynamic* Mat = M->Get(); Mat && bWeaponOnline)
		{
			if (Combat.IsOvercharging())
			{
				Mat->SetVectorParameterValue(ParamEmissiveColor, OverchargeColor);
				Mat->SetScalarParameterValue(ParamEmissiveStrength, 30.f);
			}
			else
			{
				const float Glow = FMath::Square(Combat.GetHeat() / FSCCombatState::MaxHeat);
				Mat->SetVectorParameterValue(ParamEmissiveColor, FLinearColor(1.f, 0.15f, 0.02f));
				Mat->SetScalarParameterValue(ParamEmissiveStrength, Combat.IsOverheated() ? 20.f : Glow * 12.f);
			}
		}
	}
	// Power core dims with the battery.
	if (TObjectPtr<UMaterialInstanceDynamic>* M = SlotMaterials.Find(ESCPartSlot::PowerCore))
	{
		if (UMaterialInstanceDynamic* Mat = M->Get(); Mat && !Damage.GetPart(ESCPartSlot::PowerCore).IsDisabled())
		{
			Mat->SetScalarParameterValue(ParamEmissiveStrength, 4.f + 14.f * Battery / 100.f);
		}
	}

	// Drive animation.
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale(GetPlanarVelocity());
	WheelRoll = FMath::Fmod(WheelRoll - Local.X * Dt / 11.f * (180.f / PI), 360.f);
	for (USceneComponent* W : Wheels)
	{
		W->SetRelativeRotation(FRotator(WheelRoll, 0.f, 0.f));
	}
	WalkCycle += Dt * (2.f + GetPlanarVelocity().Size() / 60.f);
	for (int32 i = 0; i < Legs.Num(); ++i)
	{
		const float Phase = WalkCycle * 2.f + (i % 3 == 0 ? 0.f : PI);
		Legs[i]->SetRelativeRotation(FRotator(FMath::Sin(Phase) * 22.f, 0.f, 0.f));
	}

	// Hull reacts: tilt back when launched, shake when stunned, slump when knocked out.
	FRotator BodyTilt = FRotator::ZeroRotator;
	if (!bGrounded)
	{
		BodyTilt.Pitch = FMath::Clamp(Velocity.Z * 0.03f, -20.f, 25.f);
	}
	if (Combat.IsStunned() && !bKnockedOut)
	{
		BodyTilt.Roll = FMath::Sin(GetWorld()->GetTimeSeconds() * 60.f) * 2.f;
	}
	if (bKnockedOut)
	{
		BodyTilt = FRotator(-4.f, 0.f, 6.f);
	}
	Body->SetRelativeRotation(FMath::RInterpTo(Body->GetRelativeRotation(), BodyTilt, Dt, 12.f));
}

// ---------------------------------------------------------------------------
// Effects

void ASCBotPawn::EmitSparks(const FVector& At, const FVector& Away, int32 Count, float Speed)
{
	for (int32 i = 0; i < Count && Sparks.Num() < MaxParticles; ++i)
	{
		FFxParticle P;
		P.Position = At;
		P.Velocity = FMath::VRandCone(Away.GetSafeNormal(), FMath::DegreesToRadians(60.f)) * Speed * FMath::FRandRange(0.4f, 1.f) + FVector(0.f, 0.f, 150.f);
		P.MaxLife = P.Life = FMath::FRandRange(0.2f, 0.55f);
		P.Size = FMath::FRandRange(0.015f, 0.03f);
		P.Gravity = Gravity;
		P.Drag = 0.5f;
		Sparks.Add(P);
	}
}

void ASCBotPawn::EmitSmoke(const FVector& At, float Size)
{
	if (Smoke.Num() >= MaxParticles)
	{
		return;
	}
	FFxParticle P;
	P.Position = At + FMath::VRand() * 4.f;
	P.Velocity = FVector(FMath::FRandRange(-15.f, 15.f), FMath::FRandRange(-15.f, 15.f), FMath::FRandRange(50.f, 90.f));
	P.MaxLife = P.Life = FMath::FRandRange(1.4f, 2.2f);
	P.Size = 0.12f * Size;
	P.Grow = 0.35f * Size;
	P.Gravity = -10.f;
	P.Drag = 0.6f;
	Smoke.Add(P);
}

void ASCBotPawn::StepParticles(TArray<FFxParticle>& Particles, float Dt)
{
	for (int32 i = Particles.Num() - 1; i >= 0; --i)
	{
		FFxParticle& P = Particles[i];
		P.Life -= Dt;
		if (P.Life <= 0.f)
		{
			Particles.RemoveAtSwap(i);
			continue;
		}
		P.Velocity.Z -= P.Gravity * Dt;
		P.Velocity *= FMath::Max(0.f, 1.f - P.Drag * Dt);
		P.Position += P.Velocity * Dt;
		P.Size += P.Grow * Dt;
	}
}

void ASCBotPawn::DrawParticles(const TArray<FFxParticle>& Particles, UInstancedStaticMeshComponent* Component)
{
	TArray<FTransform> Transforms;
	Transforms.Reserve(Particles.Num());
	for (const FFxParticle& P : Particles)
	{
		// Shrink out over the last third of life.
		const float Fade = FMath::Clamp(P.Life / (P.MaxLife * 0.33f), 0.f, 1.f);
		const FVector Stretch = P.Gravity > 100.f ? FVector(1.f, 1.f, 2.5f) : FVector(1.f);
		Transforms.Add(FTransform(FRotator::ZeroRotator, P.Position, Stretch * P.Size * Fade));
	}
	Component->ClearInstances();
	if (Transforms.Num() > 0)
	{
		Component->AddInstances(Transforms, false, true);
	}
}

void ASCBotPawn::UpdateFx(float Dt)
{
	// Disabled parts smoke; the whole bot smokes when knocked out.
	SmokeTimer += Dt;
	if (SmokeTimer > 0.12f)
	{
		SmokeTimer = 0.f;
		for (int32 i = 0; i < FSCDamageModel::NumSlots; ++i)
		{
			const ESCPartSlot Slot = static_cast<ESCPartSlot>(i);
			if (Damage.GetPart(Slot).IsDisabled())
			{
				EmitSmoke(SlotWorldLocation(Slot), 1.f);
				if (FMath::FRand() < 0.15f)
				{
					EmitSparks(SlotWorldLocation(Slot), FVector::UpVector, 3, 300.f);
				}
			}
		}
		if (bKnockedOut)
		{
			EmitSmoke(GetActorLocation() + FVector(0.f, 0.f, 20.f), 1.4f);
		}
		else if (Combat.IsOverheated())
		{
			EmitSmoke(SlotWorldLocation(ESCPartSlot::Weapon) + FVector(0.f, 0.f, 15.f), 0.5f);
		}
	}

	StepParticles(Smoke, Dt);
	StepParticles(Sparks, Dt);
	StepParticles(Flames, Dt);
	DrawParticles(Smoke, SmokeFx);
	DrawParticles(Sparks, SparkFx);
	DrawParticles(Flames, FlameFx);
}

// ---------------------------------------------------------------------------
// Player input

void ASCBotPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	ASCPlayerController* PC = Cast<ASCPlayerController>(GetController());
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!PC || !Input)
	{
		return;
	}
	USCInputConfig* Config = PC->GetInputConfig();
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
	{
		Subsystem->RemoveMappingContext(Config->OnFootContext);
		Subsystem->AddMappingContext(Config->BotContext, 0);
	}

	Input->BindAction(Config->Move, ETriggerEvent::Triggered, this, &ASCBotPawn::OnMove);
	Input->BindAction(Config->Move, ETriggerEvent::Completed, this, &ASCBotPawn::OnMoveDone);
	Input->BindAction(Config->Look, ETriggerEvent::Triggered, this, &ASCBotPawn::OnLook);
	Input->BindAction(Config->LightAttack, ETriggerEvent::Started, this, &ASCBotPawn::OnLight);
	Input->BindAction(Config->HeavyAttack, ETriggerEvent::Started, this, &ASCBotPawn::OnHeavy);
	Input->BindAction(Config->SpecialAttack, ETriggerEvent::Started, this, &ASCBotPawn::OnSpecial);
	Input->BindAction(Config->Overcharge, ETriggerEvent::Started, this, &ASCBotPawn::OnOvercharge);
	Input->BindAction(Config->Block, ETriggerEvent::Started, this, &ASCBotPawn::OnBlockStart);
	Input->BindAction(Config->Block, ETriggerEvent::Completed, this, &ASCBotPawn::OnBlockEnd);
	Input->BindAction(Config->Dash, ETriggerEvent::Started, this, &ASCBotPawn::OnDash);
	Input->BindAction(Config->LockOn, ETriggerEvent::Started, this, &ASCBotPawn::OnLockOn);
	Input->BindAction(Config->TrainingOverlay, ETriggerEvent::Started, this, &ASCBotPawn::OnTrainingOverlay);
	Input->BindAction(Config->TrainingDummy, ETriggerEvent::Started, this, &ASCBotPawn::OnTrainingDummy);
	Input->BindAction(Config->TrainingReset, ETriggerEvent::Started, this, &ASCBotPawn::OnTrainingReset);
	Input->BindAction(Config->TrainingWeapon, ETriggerEvent::Started, this, &ASCBotPawn::OnTrainingWeapon);
	Input->BindAction(Config->TrainingMoveset, ETriggerEvent::Started, this, &ASCBotPawn::OnTrainingMoveset);
	Input->BindAction(Config->BroadcastCamera, ETriggerEvent::Started, this, &ASCBotPawn::OnBroadcastCamera);
}

bool ASCBotPawn::RouteToMatch(uint8 InInput)
{
	ASCArenaGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASCArenaGameMode>() : nullptr;
	return Mode && Mode->HandleMatchInput(static_cast<ESCMatchInput>(InInput));
}

void ASCBotPawn::OnLight()
{
	if (!RouteToMatch(static_cast<uint8>(ESCMatchInput::Confirm)))
	{
		PressAttack(ESCAttackButton::Light);
	}
}

void ASCBotPawn::OnHeavy()
{
	if (!RouteToMatch(static_cast<uint8>(ESCMatchInput::OptionA)))
	{
		PressAttack(ESCAttackButton::Heavy);
	}
}

void ASCBotPawn::OnSpecial()
{
	if (!RouteToMatch(static_cast<uint8>(ESCMatchInput::OptionB)))
	{
		PressAttack(ESCAttackButton::Special);
	}
}

void ASCBotPawn::OnDash()
{
	if (!RouteToMatch(static_cast<uint8>(ESCMatchInput::Back)))
	{
		PressDash();
	}
}

void ASCBotPawn::OnBroadcastCamera()
{
	if (ASCArenaGameMode* Mode = GetWorld()->GetAuthGameMode<ASCArenaGameMode>())
	{
		Mode->ToggleBroadcastCamera();
	}
}

void ASCBotPawn::OnMove(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (!Controller)
	{
		return;
	}
	// In a menu (the pit stop, the results) the stick moves the selection, one line per push.
	const int32 Stick = Axis.Y > 0.6f ? 1 : (Axis.Y < -0.6f ? -1 : 0);
	if (Stick != MenuStick)
	{
		MenuStick = Stick;
		if (Stick != 0 && RouteToMatch(static_cast<uint8>(Stick > 0 ? ESCMatchInput::Up : ESCMatchInput::Down)))
		{
			return;
		}
	}
	// Camera-relative: forward is where the camera looks.
	const FRotator Yaw(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FVector Forward = FRotationMatrix(Yaw).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
	SetMoveInput(Forward * Axis.Y + Right * Axis.X);
}

void ASCBotPawn::OnMoveDone(const FInputActionValue& Value)
{
	MenuStick = 0;
	SetMoveInput(FVector::ZeroVector);
}

void ASCBotPawn::OnLook(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	// Locked on, the camera frames the fight; only pitch is free.
	if (!bLockOn)
	{
		AddControllerYawInput(Axis.X);
	}
	AddControllerPitchInput(Axis.Y);
}

void ASCBotPawn::OnTrainingOverlay()
{
	if (ASCArenaGameMode* Mode = GetWorld()->GetAuthGameMode<ASCArenaGameMode>())
	{
		Mode->ToggleTrainingOverlay();
	}
}

void ASCBotPawn::OnTrainingDummy()
{
	if (ASCArenaGameMode* Mode = GetWorld()->GetAuthGameMode<ASCArenaGameMode>())
	{
		Mode->CycleDummyBehavior();
	}
}

void ASCBotPawn::OnTrainingReset()
{
	if (ASCArenaGameMode* Mode = GetWorld()->GetAuthGameMode<ASCArenaGameMode>())
	{
		Mode->ResetRound();
	}
}

void ASCBotPawn::OnTrainingWeapon()
{
	if (ASCArenaGameMode* Mode = GetWorld()->GetAuthGameMode<ASCArenaGameMode>())
	{
		Mode->CyclePracticeWeapon();
	}
}

void ASCBotPawn::OnTrainingMoveset()
{
	if (ASCArenaGameMode* Mode = GetWorld()->GetAuthGameMode<ASCArenaGameMode>())
	{
		Mode->ToggleFullMoveset();
	}
}

#undef LOCTEXT_NAMESPACE
