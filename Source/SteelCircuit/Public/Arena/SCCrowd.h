#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SCCrowd.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * A block of spectators on stepped bleachers, built from instanced basic shapes so a whole
 * arena of them costs a handful of draw calls. They sway while the fight is on and jump up
 * on big hits and knockouts. The arena scripts place one per stand; the game mode calls Cheer.
 * Real crowd characters arrive in the cast and art phases.
 */
UCLASS()
class STEELCIRCUIT_API ASCCrowd : public AActor
{
	GENERATED_BODY()

public:
	ASCCrowd();

	/** How many spectators. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crowd", meta = (ClampMin = 0, ClampMax = 2000))
	int32 Count = 120;

	/** Rows front to back. Rows step back along -X and up by RowRise. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crowd", meta = (ClampMin = 1))
	int32 Rows = 5;

	/** Width of the stand along Y, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crowd")
	float Width = 1800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crowd")
	float RowDepth = 80.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crowd")
	float RowRise = 45.f;

	/** Shirt colours; the crowd wears a mix (team colours for a school gym). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crowd")
	TArray<FLinearColor> Shirts;

	/** Phone screens glowing in the crowd (the Underpass livestream, night pits). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crowd")
	bool bPhoneLights = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crowd")
	int32 Seed = 7;

	/** 0 to 1: how hard they react. Decays over a couple of seconds. */
	void Cheer(float Amount);

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	static constexpr int32 ShirtGroups = 4;

	void Populate();
	void Animate();

	UPROPERTY(VisibleAnywhere, Category = "Crowd")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Crowd")
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Bodies;

	UPROPERTY(VisibleAnywhere, Category = "Crowd")
	TObjectPtr<UInstancedStaticMeshComponent> Heads;

	UPROPERTY(VisibleAnywhere, Category = "Crowd")
	TObjectPtr<UInstancedStaticMeshComponent> Phones;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	struct FFan
	{
		FVector Seat;
		int32 Group = 0;
		float Height = 1.f;
		float Phase = 0.f;
		float Energy = 1.f;
		bool bPhone = false;
	};
	TArray<FFan> Fans;

	float Excitement = 0.f;
	float Time = 0.f;
	float AnimTimer = 0.f;
};
