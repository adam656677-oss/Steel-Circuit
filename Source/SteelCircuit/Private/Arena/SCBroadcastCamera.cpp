#include "Arena/SCBroadcastCamera.h"

#include "Bots/SCBotPawn.h"
#include "Camera/CameraComponent.h"

ASCBroadcastCamera::ASCBroadcastCamera()
{
	PrimaryActorTick.bCanEverTick = true;
	// Tick after the bots move so the camera never lags a frame behind them.
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	GetCameraComponent()->SetConstraintAspectRatio(false);
	GetCameraComponent()->PostProcessSettings.bOverride_DepthOfFieldFocalDistance = true;
	GetCameraComponent()->PostProcessSettings.bOverride_DepthOfFieldFstop = true;
	GetCameraComponent()->PostProcessSettings.DepthOfFieldFstop = 2.8f;
}

void ASCBroadcastCamera::SetSubjects(ASCBotPawn* InA, ASCBotPawn* InB)
{
	A = InA;
	B = InB;
}

void ASCBroadcastCamera::SetArena(const FVector& Center, float HalfExtent)
{
	ArenaCenter = Center;
	ArenaHalf = HalfExtent;
}

void ASCBroadcastCamera::Cut(ESCBroadcastShot InShot, bool bInAuto)
{
	Shot = InShot;
	bAuto = bInAuto;
	bSnap = true;
	ShotTime = 0.f;
	NextCut = FMath::FRandRange(4.f, 6.5f);
	Angle = (Angle + 1 + FMath::RandRange(0, 2)) % 4;
}

void ASCBroadcastCamera::Punch()
{
	if (bAuto && Shot != ESCBroadcastShot::Tracking && ShotTime > 1.f)
	{
		Cut(ESCBroadcastShot::Tracking, true);
	}
}

FVector ASCBroadcastCamera::SubjectPoint() const
{
	const ASCBotPawn* BotA = A.Get();
	const ASCBotPawn* BotB = B.Get();
	if (Focus == 0 && BotA)
	{
		return BotA->GetActorLocation();
	}
	if (Focus == 1 && BotB)
	{
		return BotB->GetActorLocation();
	}
	if (BotA && BotB)
	{
		return (BotA->GetActorLocation() + BotB->GetActorLocation()) * 0.5f;
	}
	return BotA ? BotA->GetActorLocation() : (BotB ? BotB->GetActorLocation() : ArenaCenter);
}

float ASCBroadcastCamera::SubjectSpread() const
{
	const ASCBotPawn* BotA = A.Get();
	const ASCBotPawn* BotB = B.Get();
	return (BotA && BotB && Focus < 0) ? FVector::Dist2D(BotA->GetActorLocation(), BotB->GetActorLocation()) : 0.f;
}

void ASCBroadcastCamera::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ShotTime += DeltaSeconds;
	if (bAuto && ShotTime > NextCut)
	{
		static const ESCBroadcastShot Rotation[] = { ESCBroadcastShot::Wide, ESCBroadcastShot::Tracking, ESCBroadcastShot::LowCorner, ESCBroadcastShot::Tracking, ESCBroadcastShot::Overhead };
		const int32 Pick = FMath::RandRange(0, UE_ARRAY_COUNT(Rotation) - 1);
		Cut(Rotation[Pick] == Shot ? ESCBroadcastShot::Wide : Rotation[Pick], true);
	}
	Frame(DeltaSeconds, bSnap);
	bSnap = false;
}

void ASCBroadcastCamera::Frame(float Dt, bool bSnapNow)
{
	const FVector Look = SubjectPoint();
	const float Spread = SubjectSpread();
	static const FVector2D Corners[] = { FVector2D(1, 1), FVector2D(-1, 1), FVector2D(-1, -1), FVector2D(1, -1) };
	const FVector2D Corner = Corners[Angle];

	FVector Eye = Look;
	float Fov = 50.f;
	switch (Shot)
	{
	case ESCBroadcastShot::Entrance:
	{
		const float Yaw = ShotTime * 22.f + Angle * 90.f;
		Eye = Look + FRotator(0.f, Yaw, 0.f).Vector() * 300.f + FVector(0.f, 0.f, 70.f);
		Fov = 42.f;
		break;
	}
	case ESCBroadcastShot::Wide:
		Eye = ArenaCenter + FVector(Corner.X, Corner.Y, 0.f) * ArenaHalf * 1.25f + FVector(0.f, 0.f, ArenaHalf * 0.95f);
		Fov = 55.f;
		break;
	case ESCBroadcastShot::Tracking:
	{
		const ASCBotPawn* BotA = A.Get();
		const ASCBotPawn* BotB = B.Get();
		FVector Line = (BotA && BotB) ? (BotB->GetActorLocation() - BotA->GetActorLocation()).GetSafeNormal2D() : FVector::ForwardVector;
		if (Line.IsNearlyZero())
		{
			Line = FVector::ForwardVector;
		}
		const FVector Side = FVector::CrossProduct(Line, FVector::UpVector) * (Angle % 2 == 0 ? 1.f : -1.f);
		Eye = Look + Side * (380.f + Spread * 0.8f) + FVector(0.f, 0.f, 75.f);
		Fov = 48.f;
		break;
	}
	case ESCBroadcastShot::LowCorner:
		Eye = ArenaCenter + FVector(Corner.X, Corner.Y, 0.f) * (ArenaHalf * 0.95f) + FVector(0.f, 0.f, 25.f);
		Fov = 40.f;
		break;
	case ESCBroadcastShot::Overhead:
		Eye = Look + FVector(-60.f, 0.f, 700.f + Spread * 0.6f);
		Fov = 50.f;
		break;
	case ESCBroadcastShot::Orbit:
	{
		const float Yaw = ShotTime * 14.f + Angle * 90.f;
		Eye = Look + FRotator(0.f, Yaw, 0.f).Vector() * (360.f + Spread * 0.5f) + FVector(0.f, 0.f, 120.f);
		Fov = 45.f;
		break;
	}
	}

	if (bSnapNow)
	{
		SmoothedLook = Look;
		SetActorLocation(Eye);
	}
	else
	{
		// Operators ease after the action rather than locking on.
		SmoothedLook = FMath::VInterpTo(SmoothedLook, Look, Dt, 6.f);
		const bool bMovingShot = Shot == ESCBroadcastShot::Entrance || Shot == ESCBroadcastShot::Orbit;
		SetActorLocation(FMath::VInterpTo(GetActorLocation(), Eye, Dt, bMovingShot ? 20.f : 3.f));
	}
	SetActorRotation((SmoothedLook + FVector(0.f, 0.f, 15.f) - GetActorLocation()).Rotation());
	GetCameraComponent()->SetFieldOfView(Fov);
	GetCameraComponent()->PostProcessSettings.DepthOfFieldFocalDistance = FVector::Dist(GetActorLocation(), SmoothedLook);
}
