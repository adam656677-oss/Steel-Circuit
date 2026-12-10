#include "Arena/SCArenaHazard.h"

#include "Bots/SCBotPawn.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FName ParamBaseColor(TEXT("BaseColor"));
	const FName ParamMetallic(TEXT("Metallic"));
	const FName ParamRoughness(TEXT("Roughness"));
	const FName ParamEmissiveColor(TEXT("EmissiveColor"));
	const FName ParamEmissiveStrength(TEXT("EmissiveStrength"));

	const FLinearColor Steel(0.55f, 0.57f, 0.6f);
	const FLinearColor DarkSteel(0.08f, 0.085f, 0.09f);
	const FLinearColor Hazard(0.85f, 0.65f, 0.04f);
	const FLinearColor WarnRed(1.f, 0.08f, 0.02f);
	const FLinearColor FlameOrange(1.f, 0.38f, 0.05f);
	const FLinearColor ShockBlue(0.4f, 0.85f, 1.f);

	constexpr int32 MaxParticles = 160;
	constexpr float HookPivotHeight = 900.f;
	constexpr float HookLowHeight = 55.f;

	/** Bot centre in the hazard's local space. */
	FVector LocalOf(const AActor* Hazard, const AActor* Bot)
	{
		return Hazard->GetActorTransform().InverseTransformPosition(Bot->GetActorLocation());
	}
}

ASCArenaHazard::ASCArenaHazard()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Frame = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Frame"));
	Frame->SetupAttachment(Root);
	Frame->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Mover = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mover"));
	Mover->SetupAttachment(Root);
	Mover->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Lamp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(Root);
	Lamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Root);
	Glow->SetIntensityUnits(ELightUnits::Lumens);
	Glow->SetIntensity(0.f);
	Glow->SetAttenuationRadius(450.f);
	Glow->SetCastShadows(false);

	Fx = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Fx"));
	Fx->SetupAttachment(Root);
	Fx->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Fx->SetCastShadow(false);
	Fx->SetAbsolute(true, true, true);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Frame->SetStaticMesh(CubeFinder.Object);
	Lamp->SetStaticMesh(SphereFinder.Object);
	Fx->SetStaticMesh(SphereFinder.Object);
	Mover->SetStaticMesh(CylinderFinder.Object);
}

void ASCArenaHazard::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	BuildShape();
}

void ASCArenaHazard::BuildShape()
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Frame->ClearInstances();
	Frame->SetStaticMesh(Cube);
	Lamp->SetVisibility(true);
	Lamp->SetStaticMesh(Sphere);
	Mover->SetVisibility(true);

	// Basic shapes are 100 cm; scales below are in metres of size.
	auto Box = [this](const FVector& Centre, const FVector& SizeCm, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		Frame->AddInstance(FTransform(Rotation, Centre, SizeCm / 100.f));
	};

	switch (HazardType)
	{
	case ESCHazardType::FloorSaw:
		Box(FVector(0.f, 0.f, 0.6f), FVector(Size * 2.3f, 26.f, 1.2f));
		Box(FVector(0.f, 0.f, 0.4f), FVector(Size * 2.5f, 46.f, 0.8f));
		Mover->SetStaticMesh(Cylinder);
		Mover->SetRelativeScale3D(FVector(Size * 0.02f, Size * 0.02f, 0.05f));
		Lamp->SetRelativeLocation(FVector(Size * 1.3f, 0.f, 4.f));
		Lamp->SetRelativeScale3D(FVector(0.12f));
		break;
	case ESCHazardType::FlameJet:
		Box(FVector(0.f, 0.f, 25.f), FVector(40.f, 40.f, 50.f));
		Box(FVector(-30.f, 0.f, 15.f), FVector(40.f, 16.f, 16.f));
		Mover->SetStaticMesh(Cylinder);
		Mover->SetRelativeLocation(FVector(26.f, 0.f, 34.f));
		Mover->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
		Mover->SetRelativeScale3D(FVector(0.16f, 0.16f, 0.2f));
		Lamp->SetRelativeLocation(FVector(0.f, 0.f, 56.f));
		Lamp->SetRelativeScale3D(FVector(0.12f));
		break;
	case ESCHazardType::DropHammer:
		for (const float Side : { -1.f, 1.f })
		{
			Box(FVector(0.f, Side * (Size + 60.f), 330.f), FVector(30.f, 30.f, 660.f));
		}
		Box(FVector(0.f, 0.f, 670.f), FVector(40.f, Size * 2.f + 150.f, 40.f));
		Box(FVector(0.f, 0.f, 0.5f), FVector(Size * 2.f, Size * 2.f, 1.f));
		Mover->SetStaticMesh(Cube);
		Mover->SetRelativeScale3D(FVector(Size * 0.017f, Size * 0.017f, 0.8f));
		Mover->SetRelativeLocation(FVector(0.f, 0.f, 520.f));
		Lamp->SetRelativeLocation(FVector(0.f, Size + 60.f, 690.f));
		Lamp->SetRelativeScale3D(FVector(0.18f));
		break;
	case ESCHazardType::ShockRail:
		for (const float Side : { -1.f, 1.f })
		{
			Box(FVector(0.f, Side * (Size - 8.f), 9.f), FVector(Size * 2.f, 8.f, 8.f));
			Box(FVector(Side * (Size - 8.f), 0.f, 9.f), FVector(8.f, Size * 2.f, 8.f));
		}
		for (int32 i = -4; i <= 4; ++i)
		{
			const float T = i * Size / 4.5f;
			for (const float Side : { -1.f, 1.f })
			{
				Box(FVector(T, Side * (Size - 8.f), 5.f), FVector(10.f, 10.f, 10.f));
				Box(FVector(Side * (Size - 8.f), T, 5.f), FVector(10.f, 10.f, 10.f));
			}
		}
		Mover->SetVisibility(false);
		Lamp->SetVisibility(false);
		break;
	case ESCHazardType::FloorFlipper:
		for (const float Side : { -1.f, 1.f })
		{
			Box(FVector(0.f, Side * (Size + 6.f), 0.6f), FVector(Size * 2.f + 24.f, 12.f, 1.2f));
			Box(FVector(Side * (Size + 6.f), 0.f, 0.6f), FVector(12.f, Size * 2.f, 1.2f));
		}
		Mover->SetStaticMesh(Cube);
		Mover->SetRelativeScale3D(FVector(Size * 0.02f, Size * 0.02f, 0.05f));
		Mover->SetRelativeLocation(FVector(0.f, 0.f, 1.f));
		Lamp->SetRelativeLocation(FVector(-Size - 20.f, Size + 20.f, 4.f));
		Lamp->SetRelativeScale3D(FVector(0.12f));
		break;
	case ESCHazardType::CargoHook:
		Box(FVector(0.f, 0.f, HookPivotHeight + 20.f), FVector(Size * 2.4f, 40.f, 40.f));
		Mover->SetStaticMesh(Cube);
		Mover->SetRelativeScale3D(FVector(0.9f, 0.5f, 0.7f));
		// The lamp is the chain.
		Lamp->SetStaticMesh(Cylinder);
		break;
	}
	Glow->SetRelativeLocation(Lamp->GetRelativeLocation() + FVector(0.f, 0.f, 20.f));
	UpdateVisual(0.f);
}

UMaterialInstanceDynamic* ASCArenaHazard::MakeMaterial(UPrimitiveComponent* Component, const FLinearColor& Color, float Metallic, float Roughness)
{
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_SC_Surface.M_SC_Surface"), nullptr, LOAD_NoWarn);
	if (!Base || !Component)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
	M->SetVectorParameterValue(ParamBaseColor, Color);
	M->SetScalarParameterValue(ParamMetallic, Metallic);
	M->SetScalarParameterValue(ParamRoughness, Roughness);
	M->SetScalarParameterValue(ParamEmissiveStrength, 0.f);
	Component->SetMaterial(0, M);
	return M;
}

void ASCArenaHazard::BeginPlay()
{
	Super::BeginPlay();
	BuildShape();
	const bool bHot = HazardType == ESCHazardType::FlameJet;
	FrameMaterial = MakeMaterial(Frame, HazardType == ESCHazardType::FloorFlipper || HazardType == ESCHazardType::FloorSaw ? Hazard : DarkSteel, 0.8f, 0.45f);
	MoverMaterial = MakeMaterial(Mover, HazardType == ESCHazardType::FloorSaw ? Steel : (bHot ? DarkSteel : FLinearColor(0.2f, 0.18f, 0.16f)), 1.f, 0.3f);
	LampMaterial = MakeMaterial(Lamp, HazardType == ESCHazardType::CargoHook ? DarkSteel : WarnRed * 0.2f, 0.f, 0.4f);
	FxMaterial = MakeMaterial(Fx, FLinearColor::Black, 0.f, 0.5f);
	if (FxMaterial)
	{
		FxMaterial->SetVectorParameterValue(ParamEmissiveColor, HazardType == ESCHazardType::ShockRail ? ShockBlue : FlameOrange);
		FxMaterial->SetScalarParameterValue(ParamEmissiveStrength, 40.f);
	}
	Glow->SetLightColor(HazardType == ESCHazardType::ShockRail ? ShockBlue : (bHot ? FlameOrange : WarnRed));
	ResetCycle();
}

void ASCArenaHazard::SetHazardEnabled(bool bOn)
{
	bEnabled = bOn;
	if (!bOn)
	{
		Stage = EStage::Idle;
		StageTime = 0.f;
		Particles.Reset();
		Fx->ClearInstances();
		UpdateVisual(0.f);
	}
}

void ASCArenaHazard::ResetCycle()
{
	CycleTime = PhaseOffset;
	Stage = EStage::Idle;
	StageTime = 0.f;
	bFiredThisCycle = false;
	LastHitTime.Reset();
}

float ASCArenaHazard::ActiveSeconds() const
{
	switch (HazardType)
	{
	case ESCHazardType::FloorSaw: return 2.2f;
	case ESCHazardType::FlameJet: return 1.6f;
	case ESCHazardType::DropHammer: return 1.6f;
	case ESCHazardType::ShockRail: return 1.5f;
	case ESCHazardType::FloorFlipper: return 0.7f;
	default: return Period;
	}
}

void ASCArenaHazard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	if (bEnabled)
	{
		UpdateStage(Dt);
		ApplyEffects(Dt);
	}
	UpdateVisual(Dt);
}

void ASCArenaHazard::UpdateStage(float Dt)
{
	CycleTime += Dt;
	if (HazardType == ESCHazardType::CargoHook)
	{
		// The hook never stops: its danger is always visible.
		Stage = EStage::Active;
		return;
	}
	const float Active = FMath::Min(ActiveSeconds(), Period * 0.6f);
	const float T = FMath::Fmod(CycleTime, Period);
	const float ActiveStart = Period - Active;
	const float WarningStart = FMath::Max(0.f, ActiveStart - WarningSeconds);
	const EStage NewStage = T >= ActiveStart ? EStage::Active : (T >= WarningStart ? EStage::Warning : EStage::Idle);
	if (NewStage != Stage)
	{
		Stage = NewStage;
		StageTime = 0.f;
		TickTimer = 0.f;
		bFiredThisCycle = false;
	}
	else
	{
		StageTime += Dt;
	}
}

FVector ASCArenaHazard::HookLocation() const
{
	// A pendulum: Size either side of the middle, rising a little at each end.
	const float Angle = FMath::Sin(CycleTime * 2.f * PI / FMath::Max(1.f, Period));
	const float Swing = Angle * Size;
	const float Rise = (1.f - FMath::Cos(Angle * 0.6f)) * 200.f;
	return FVector(Swing, 0.f, HookLowHeight + Rise);
}

bool ASCArenaHazard::CanHit(const ASCBotPawn* Bot, float Cooldown)
{
	const float Now = GetWorld()->GetTimeSeconds();
	float& Last = LastHitTime.FindOrAdd(const_cast<ASCBotPawn*>(Bot), -1000.f);
	if (Now - Last < Cooldown)
	{
		return false;
	}
	Last = Now;
	return true;
}

void ASCArenaHazard::HitBot(ASCBotPawn* Bot, float InDamage, const FVector& Shove, int32 Stun)
{
	const ESCHitZone Zone = (HazardType == ESCHazardType::DropHammer || HazardType == ESCHazardType::FloorFlipper) ? ESCHitZone::Top : ESCHitZone::Side;
	Bot->ApplyHazardHit(InDamage * DamageScale * VenueScale, Zone, Shove, Stun);
}

void ASCArenaHazard::ApplyEffects(float Dt)
{
	if (Stage != EStage::Active)
	{
		return;
	}
	const FTransform& Xf = GetActorTransform();
	const FVector Forward = GetActorForwardVector();

	for (TActorIterator<ASCBotPawn> It(GetWorld()); It; ++It)
	{
		ASCBotPawn* Bot = *It;
		if (Bot->IsKnockedOut() || Bot->IsInReplayMode())
		{
			continue;
		}
		const FVector Local = LocalOf(this, Bot);
		if (FMath::Abs(Local.Z) > 160.f && HazardType != ESCHazardType::CargoHook)
		{
			continue;
		}
		switch (HazardType)
		{
		case ESCHazardType::FloorSaw:
			if (StageTime > 0.3f && FMath::Abs(Local.X) < Size + ASCBotPawn::HalfLength && FMath::Abs(Local.Y) < 60.f && CanHit(Bot, 0.25f))
			{
				// The blade throws along its spin and up.
				HitBot(Bot, 6.f, Xf.TransformVectorNoScale(FVector(320.f, 0.f, 0.f)) + FVector(0.f, 0.f, 260.f), 12);
			}
			break;
		case ESCHazardType::FlameJet:
			if (Local.X > 0.f && Local.X < Size && FMath::Abs(Local.Y) < 60.f + Local.X * 0.15f && CanHit(Bot, 0.2f))
			{
				HitBot(Bot, 4.f, Forward * 140.f, 6);
			}
			break;
		case ESCHazardType::DropHammer:
			if (!bFiredThisCycle && StageTime >= 0.12f)
			{
				if (FVector2D(Local.X, Local.Y).Size() < Size + ASCBotPawn::HalfWidth)
				{
					const FVector Out = Xf.TransformVectorNoScale(FVector(Local.X, Local.Y, 0.f)).GetSafeNormal2D();
					HitBot(Bot, 30.f, Out * 500.f + FVector(0.f, 0.f, 220.f), 45);
				}
			}
			break;
		case ESCHazardType::ShockRail:
		{
			const float Edge = FMath::Max(FMath::Abs(Local.X), FMath::Abs(Local.Y));
			if (Edge > Size - 95.f && CanHit(Bot, 0.3f))
			{
				const FVector In = -Xf.TransformVectorNoScale(FVector(Local.X, Local.Y, 0.f)).GetSafeNormal2D();
				HitBot(Bot, 8.f, In * 260.f, 20);
			}
			break;
		}
		case ESCHazardType::FloorFlipper:
			if (!bFiredThisCycle && StageTime >= 0.05f && FMath::Abs(Local.X) < Size + 20.f && FMath::Abs(Local.Y) < Size + 20.f)
			{
				HitBot(Bot, 6.f, Forward * 450.f + FVector(0.f, 0.f, 650.f), 30);
			}
			break;
		case ESCHazardType::CargoHook:
		{
			const FVector Hook = HookLocation();
			const FVector2D Gap(Local.X - Hook.X, Local.Y - Hook.Y);
			if (Gap.Size() < 85.f && Local.Z < Hook.Z + 60.f && CanHit(Bot, 1.f))
			{
				// Shoved the way the hook is swinging.
				const float Direction = FMath::Cos(CycleTime * 2.f * PI / FMath::Max(1.f, Period)) >= 0.f ? 1.f : -1.f;
				HitBot(Bot, 14.f, Forward * Direction * 650.f + FVector(0.f, 0.f, 140.f), 25);
			}
			break;
		}
		}
	}
	if ((HazardType == ESCHazardType::DropHammer && StageTime >= 0.12f) || (HazardType == ESCHazardType::FloorFlipper && StageTime >= 0.05f))
	{
		bFiredThisCycle = true;
	}
}

void ASCArenaHazard::UpdateVisual(float Dt)
{
	const bool bActive = bEnabled && Stage == EStage::Active;
	const bool bWarning = bEnabled && Stage == EStage::Warning;
	const float Blink = bWarning ? (FMath::Fmod(StageTime * 6.f, 1.f) < 0.5f ? 1.f : 0.f) : (bActive ? 1.f : 0.f);
	if (LampMaterial && HazardType != ESCHazardType::CargoHook)
	{
		LampMaterial->SetVectorParameterValue(ParamEmissiveColor, WarnRed);
		LampMaterial->SetScalarParameterValue(ParamEmissiveStrength, Blink * 60.f);
	}
	Glow->SetIntensity(HazardType == ESCHazardType::CargoHook ? 0.f : Blink * 1800.f);

	switch (HazardType)
	{
	case ESCHazardType::FloorSaw:
	{
		// Rises during the warning, spins hard while active, sinks back.
		const float Raised = bActive ? 1.f : (bWarning ? FMath::Clamp(StageTime / WarningSeconds, 0.f, 1.f) * 0.3f : 0.f);
		Spin = FMath::Fmod(Spin + (bActive ? 2400.f : (bWarning ? 600.f : 0.f)) * Dt, 360.f);
		const float Z = FMath::Lerp(-Size - 8.f, -Size * 0.35f, Raised);
		Mover->SetRelativeLocationAndRotation(FVector(0.f, 0.f, Z), FRotator(Spin, 0.f, 90.f));
		if (bActive)
		{
			for (int32 i = 0; i < 3 && Particles.Num() < MaxParticles; ++i)
			{
				const FVector P = GetActorTransform().TransformPosition(FVector(FMath::FRandRange(-Size, Size) * 0.4f, 0.f, 4.f));
				Particles.Add({ P, FMath::VRandCone(FVector::UpVector, 0.8f) * FMath::FRandRange(300.f, 700.f), 0.4f, 0.4f });
			}
		}
		break;
	}
	case ESCHazardType::FlameJet:
		if (bActive)
		{
			for (int32 i = 0; i < 6 && Particles.Num() < MaxParticles; ++i)
			{
				const FVector Nozzle = GetActorTransform().TransformPosition(FVector(40.f, 0.f, 34.f));
				const FVector Dir = FMath::VRandCone(GetActorForwardVector(), 0.12f);
				const float Life = FMath::FRandRange(0.35f, 0.5f);
				Particles.Add({ Nozzle, Dir * Size * 2.2f + FVector(0.f, 0.f, 30.f), Life, Life });
			}
		}
		else if (bWarning && FMath::FRand() < 0.3f)
		{
			// Pilot flame flickers before the blast.
			const FVector Nozzle = GetActorTransform().TransformPosition(FVector(40.f, 0.f, 34.f));
			Particles.Add({ Nozzle, GetActorForwardVector() * 60.f + FVector(0.f, 0.f, 40.f), 0.25f, 0.25f });
		}
		break;
	case ESCHazardType::DropHammer:
	{
		float Z = 520.f;
		if (bWarning)
		{
			Z = 520.f + FMath::Clamp(StageTime / WarningSeconds, 0.f, 1.f) * 50.f + FMath::Sin(StageTime * 80.f) * 2.f;
		}
		else if (bActive)
		{
			const float Fall = FMath::Clamp(StageTime / 0.12f, 0.f, 1.f);
			const float Lift = FMath::Clamp((StageTime - 0.6f) / 1.f, 0.f, 1.f);
			Z = FMath::Lerp(FMath::Lerp(570.f, 40.f, Fall * Fall), 520.f, Lift);
		}
		Mover->SetRelativeLocation(FVector(0.f, 0.f, Z));
		break;
	}
	case ESCHazardType::ShockRail:
		if (FrameMaterial)
		{
			const float Flicker = bActive ? 25.f + FMath::FRand() * 35.f : (bWarning ? Blink * 6.f : 0.f);
			FrameMaterial->SetVectorParameterValue(ParamEmissiveColor, ShockBlue);
			FrameMaterial->SetScalarParameterValue(ParamEmissiveStrength, Flicker);
		}
		Glow->SetIntensity(0.f);
		if (bActive && Particles.Num() < MaxParticles)
		{
			// Arcs jump off random points along the rails.
			const float T = FMath::FRandRange(-Size, Size);
			const float Side = FMath::RandBool() ? 1.f : -1.f;
			const FVector LocalPoint = FMath::RandBool() ? FVector(T, Side * (Size - 8.f), 14.f) : FVector(Side * (Size - 8.f), T, 14.f);
			for (int32 i = 0; i < 4; ++i)
			{
				Particles.Add({ GetActorTransform().TransformPosition(LocalPoint), FMath::VRand() * 500.f, 0.15f, 0.15f });
			}
		}
		break;
	case ESCHazardType::FloorFlipper:
	{
		float Angle = 0.f;
		if (bActive)
		{
			const float Up = FMath::Clamp(StageTime / 0.1f, 0.f, 1.f);
			const float Down = FMath::Clamp((StageTime - 0.35f) / 0.3f, 0.f, 1.f);
			Angle = 65.f * Up * (1.f - Down);
		}
		else if (bWarning)
		{
			Angle = FMath::Sin(StageTime * 60.f) * 0.8f;
		}
		// Hinged on the panel's back (-X) edge.
		const float Rad = FMath::DegreesToRadians(Angle);
		Mover->SetRelativeLocationAndRotation(FVector(-Size + Size * FMath::Cos(Rad), 0.f, 1.f + Size * FMath::Sin(Rad)), FRotator(Angle, 0.f, 0.f));
		break;
	}
	case ESCHazardType::CargoHook:
	{
		const FVector Hook = HookLocation();
		Mover->SetRelativeLocation(Hook);
		const FVector Pivot(0.f, 0.f, HookPivotHeight);
		const FVector Chain = Pivot - Hook;
		Lamp->SetRelativeLocationAndRotation((Pivot + Hook) * 0.5f, FRotationMatrix::MakeFromZ(Chain.GetSafeNormal()).Rotator());
		Lamp->SetRelativeScale3D(FVector(0.06f, 0.06f, Chain.Size() / 100.f));
		break;
	}
	}

	// Particles: world space, drawn as small glowing spheres.
	if (Particles.Num() || Fx->GetInstanceCount())
	{
		TArray<FTransform> Instances;
		Instances.Reserve(Particles.Num());
		for (int32 i = Particles.Num() - 1; i >= 0; --i)
		{
			FParticle& P = Particles[i];
			P.Life -= Dt;
			if (P.Life <= 0.f)
			{
				Particles.RemoveAtSwap(i);
				continue;
			}
			P.Velocity *= FMath::Max(0.f, 1.f - 2.f * Dt);
			P.Velocity.Z += (HazardType == ESCHazardType::FlameJet ? 200.f : -900.f) * Dt;
			P.Position += P.Velocity * Dt;
			const float Age = 1.f - P.Life / P.MaxLife;
			const float Scale = HazardType == ESCHazardType::FlameJet ? 0.12f + 0.45f * Age : 0.04f * (1.f - Age) + 0.01f;
			Instances.Add(FTransform(FQuat::Identity, P.Position, FVector(Scale)));
		}
		Fx->ClearInstances();
		Fx->AddInstances(Instances, false, true);
	}
}
