#include "Hub/SCCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Hub/SCHUD.h"
#include "Hub/SCInputConfig.h"
#include "Hub/SCInteractionStation.h"
#include "Hub/SCPlayerController.h"
#include "InputActionValue.h"
#include "UObject/ConstructorHelpers.h"

ASCCharacter::ASCCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 92.f);

	// The camera turns with the mouse; the body turns to face where it walks.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 500.f, 0.f);
	Movement->MaxWalkSpeed = 400.f;
	Movement->JumpZVelocity = 450.f;
	Movement->AirControl = 0.3f;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 320.f;
	CameraBoom->SocketOffset = FVector(0.f, 55.f, 60.f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 12.f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->SetFieldOfView(75.f);

	StandInBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StandInBody"));
	StandInBody->SetupAttachment(RootComponent);
	StandInBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// Engine cylinder is 100 x 100 x 100 cm; scale to the capsule.
	StandInBody->SetRelativeScale3D(FVector(0.8f, 0.8f, 1.84f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		StandInBody->SetStaticMesh(Cylinder.Object);
	}
}

void ASCCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	ASCPlayerController* PC = Cast<ASCPlayerController>(GetController());
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!PC || !Input)
	{
		return;
	}

	const USCInputConfig* Config = PC->GetInputConfig();
	Input->BindAction(Config->Move, ETriggerEvent::Triggered, this, &ASCCharacter::Move);
	Input->BindAction(Config->Look, ETriggerEvent::Triggered, this, &ASCCharacter::Look);
	Input->BindAction(Config->Jump, ETriggerEvent::Started, this, &ACharacter::Jump);
	Input->BindAction(Config->Jump, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	Input->BindAction(Config->Interact, ETriggerEvent::Started, this, &ASCCharacter::Interact);
}

void ASCCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateFocus();
}

void ASCCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (!Controller)
	{
		return;
	}
	const FRotator Yaw(0.f, Controller->GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Axis.X);
}

void ASCCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void ASCCharacter::UpdateFocus()
{
	TArray<AActor*> Overlapping;
	GetOverlappingActors(Overlapping, ASCInteractionStation::StaticClass());

	// Nearest station wins when two use volumes overlap.
	ASCInteractionStation* Best = nullptr;
	double BestDistSq = TNumericLimits<double>::Max();
	for (AActor* Actor : Overlapping)
	{
		const double DistSq = FVector::DistSquared(Actor->GetActorLocation(), GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Cast<ASCInteractionStation>(Actor);
		}
	}
	FocusedStation = Best;
}

void ASCCharacter::Interact()
{
	ASCInteractionStation* Station = FocusedStation.Get();
	if (!Station)
	{
		return;
	}
	const ASCPlayerController* SCPC = Cast<ASCPlayerController>(GetController());
	if (SCPC && SCPC->IsBenchOpen())
	{
		return;
	}
	const FText Message = Station->Use(this);
	if (Message.IsEmpty())
	{
		return;
	}
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ASCHUD* HUD = PC->GetHUD<ASCHUD>())
		{
			HUD->ShowPanel(Message);
		}
	}
}
