#include "Arena/SCCrowd.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RandomStream.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FName ParamBaseColor(TEXT("BaseColor"));
	const FName ParamMetallic(TEXT("Metallic"));
	const FName ParamRoughness(TEXT("Roughness"));
	const FName ParamEmissiveColor(TEXT("EmissiveColor"));
	const FName ParamEmissiveStrength(TEXT("EmissiveStrength"));

	/** Seconds between instance updates: the crowd doesn't need every frame. */
	constexpr float AnimStep = 1.f / 30.f;
	constexpr float BodyHeight = 70.f;
}

ASCCrowd::ASCCrowd()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));

	auto MakeIsm = [this](const TCHAR* Name, UStaticMesh* Mesh)
	{
		UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		C->SetupAttachment(Root);
		C->SetStaticMesh(Mesh);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		return C;
	};
	Bodies.Add(MakeIsm(TEXT("Bodies0"), CylinderFinder.Object));
	Bodies.Add(MakeIsm(TEXT("Bodies1"), CylinderFinder.Object));
	Bodies.Add(MakeIsm(TEXT("Bodies2"), CylinderFinder.Object));
	Bodies.Add(MakeIsm(TEXT("Bodies3"), CylinderFinder.Object));
	Heads = MakeIsm(TEXT("Heads"), SphereFinder.Object);
	Phones = MakeIsm(TEXT("Phones"), CubeFinder.Object);
	Phones->SetCastShadow(false);
}

void ASCCrowd::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Populate();
}

void ASCCrowd::BeginPlay()
{
	Super::BeginPlay();
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_SC_Surface.M_SC_Surface"), nullptr, LOAD_NoWarn);
	if (Base)
	{
		TArray<FLinearColor> Palette = Shirts;
		if (Palette.Num() == 0)
		{
			Palette = { FLinearColor(0.3f, 0.3f, 0.32f), FLinearColor(0.08f, 0.1f, 0.2f), FLinearColor(0.4f, 0.08f, 0.06f), FLinearColor(0.75f, 0.72f, 0.65f) };
		}
		for (int32 i = 0; i < Bodies.Num(); ++i)
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
			M->SetVectorParameterValue(ParamBaseColor, Palette[i % Palette.Num()]);
			M->SetScalarParameterValue(ParamMetallic, 0.f);
			M->SetScalarParameterValue(ParamRoughness, 0.85f);
			Bodies[i]->SetMaterial(0, M);
			Materials.Add(M);
		}
		UMaterialInstanceDynamic* Skin = UMaterialInstanceDynamic::Create(Base, this);
		Skin->SetVectorParameterValue(ParamBaseColor, FLinearColor(0.32f, 0.2f, 0.13f));
		Skin->SetScalarParameterValue(ParamRoughness, 0.6f);
		Heads->SetMaterial(0, Skin);
		Materials.Add(Skin);
		UMaterialInstanceDynamic* Screen = UMaterialInstanceDynamic::Create(Base, this);
		Screen->SetVectorParameterValue(ParamBaseColor, FLinearColor::Black);
		Screen->SetVectorParameterValue(ParamEmissiveColor, FLinearColor(0.7f, 0.85f, 1.f));
		Screen->SetScalarParameterValue(ParamEmissiveStrength, 25.f);
		Phones->SetMaterial(0, Screen);
		Materials.Add(Screen);
	}
	Populate();
}

void ASCCrowd::Populate()
{
	FRandomStream Random(Seed);
	Fans.Reset();
	const int32 PerRow = FMath::Max(1, FMath::CeilToInt(static_cast<float>(Count) / FMath::Max(1, Rows)));
	const float Spacing = Width / PerRow;
	for (int32 i = 0; i < Count; ++i)
	{
		const int32 Row = i / PerRow;
		const int32 Col = i % PerRow;
		FFan& Fan = Fans.AddDefaulted_GetRef();
		// Skip a few seats so the stand doesn't look like a grid.
		const float Jitter = Random.FRandRange(-0.25f, 0.25f) * Spacing;
		Fan.Seat = FVector(-Row * RowDepth, -Width * 0.5f + (Col + 0.5f) * Spacing + Jitter, Row * RowRise);
		Fan.Group = Random.RandRange(0, ShirtGroups - 1);
		Fan.Height = Random.FRandRange(0.85f, 1.12f);
		Fan.Phase = Random.FRandRange(0.f, 2.f * PI);
		Fan.Energy = Random.FRandRange(0.5f, 1.3f);
		Fan.bPhone = bPhoneLights && Random.FRand() < 0.18f;
	}
	Animate();
}

void ASCCrowd::Cheer(float Amount)
{
	Excitement = FMath::Clamp(FMath::Max(Excitement, Amount), 0.f, 1.f);
}

void ASCCrowd::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	Excitement = FMath::Max(0.f, Excitement - DeltaSeconds * 0.45f);
	AnimTimer += DeltaSeconds;
	if (AnimTimer >= AnimStep)
	{
		AnimTimer = 0.f;
		Animate();
	}
}

void ASCCrowd::Animate()
{
	TArray<FTransform> BodyXf[ShirtGroups];
	TArray<FTransform> HeadXf;
	TArray<FTransform> PhoneXf;
	HeadXf.Reserve(Fans.Num());
	for (const FFan& Fan : Fans)
	{
		// Seated sway, standing jumps when excited.
		const float Sway = FMath::Sin(Time * 1.6f + Fan.Phase) * 3.f;
		const float Jump = Excitement * Fan.Energy * FMath::Max(0.f, FMath::Sin(Time * 9.f + Fan.Phase)) * 28.f;
		const float Stand = FMath::Clamp(Excitement * 2.f * Fan.Energy, 0.f, 1.f) * 18.f;
		const float H = BodyHeight * Fan.Height;
		const FVector Base = Fan.Seat + FVector(0.f, Sway, Stand + Jump);
		BodyXf[Fan.Group].Add(FTransform(FQuat::Identity, Base + FVector(0.f, 0.f, H * 0.5f), FVector(0.34f, 0.4f, H / 100.f)));
		HeadXf.Add(FTransform(FQuat::Identity, Base + FVector(0.f, 0.f, H + 11.f), FVector(0.22f)));
		if (Fan.bPhone)
		{
			const float Raise = 10.f + Excitement * 30.f;
			PhoneXf.Add(FTransform(FRotator(0.f, 0.f, 0.f).Quaternion(), Base + FVector(14.f, 8.f, H + Raise), FVector(0.02f, 0.07f, 0.12f)));
		}
	}
	// Same counts as last time: move the instances in place rather than rebuilding them.
	auto Write = [](UInstancedStaticMeshComponent* C, const TArray<FTransform>& Xf)
	{
		if (C->GetInstanceCount() == Xf.Num())
		{
			if (Xf.Num() > 0)
			{
				C->BatchUpdateInstancesTransforms(0, Xf, false, true, true);
			}
		}
		else
		{
			C->ClearInstances();
			C->AddInstances(Xf, false);
		}
	};
	for (int32 g = 0; g < ShirtGroups; ++g)
	{
		Write(Bodies[g], BodyXf[g]);
	}
	Write(Heads, HeadXf);
	Write(Phones, PhoneXf);
}
