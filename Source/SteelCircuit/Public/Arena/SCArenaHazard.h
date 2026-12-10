#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SCArenaHazard.generated.h"

class ASCBotPawn;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/** The arena hazards (GDD section 12: Arena Elimination with environmental hazards). */
UENUM(BlueprintType)
enum class ESCHazardType : uint8
{
	/** A saw blade rises out of a floor slot and spins. */
	FloorSaw,
	/** A nozzle blasts flame along its forward direction. */
	FlameJet,
	/** A foundry drop hammer slams a circle of the deck. */
	DropHammer,
	/** The ring's edge rails go live and zap anything close to them. */
	ShockRail,
	/** A floor panel flips up and throws whatever is on it. */
	FloorFlipper,
	/** A cargo hook swings back and forth across the ring along the actor's forward axis. */
	CargoHook
};

/**
 * One arena hazard. Every hazard telegraphs before it fires (a warning lamp and a rising sound
 * cue later), so a good pilot can use it: shove the other bot onto the saw slot as it lights up.
 * Placed by the arena build scripts; the arena game mode turns hazards off during entrances,
 * replays and the pit stop, and scales their damage per venue (gentler in the School League).
 */
UCLASS()
class STEELCIRCUIT_API ASCArenaHazard : public AActor
{
	GENERATED_BODY()

public:
	ASCArenaHazard();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hazard")
	ESCHazardType HazardType = ESCHazardType::FloorSaw;

	/** Size in cm: saw and hammer radius, flame length, flipper half size, hook swing amplitude. Shock rails: the ring's half size. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hazard", meta = (ClampMin = 20))
	float Size = 90.f;

	/** Seconds between firings (the hook's full swing). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hazard", meta = (ClampMin = 1))
	float Period = 8.f;

	/** Seconds into the cycle at the start, so hazards don't all fire together. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hazard")
	float PhaseOffset = 0.f;

	/** Damage multiplier on top of the venue's. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hazard", meta = (ClampMin = 0))
	float DamageScale = 1.f;

	/** Turned off during entrances, replays and the pit stop. Off, the hazard rests safely. */
	void SetHazardEnabled(bool bOn);
	bool IsHazardEnabled() const { return bEnabled; }

	/** The venue's hazard scale (School League venues are gentler). */
	void SetVenueScale(float InScale) { VenueScale = InScale; }

	/** Restarts the cycle (new match). */
	void ResetCycle();

	/** Seconds of warning before each firing. */
	static constexpr float WarningSeconds = 1.2f;

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	enum class EStage : uint8 { Idle, Warning, Active };

	float ActiveSeconds() const;
	void BuildShape();
	void UpdateStage(float Dt);
	void UpdateVisual(float Dt);
	void ApplyEffects(float Dt);
	void HitBot(ASCBotPawn* Bot, float Damage, const FVector& Shove, int32 Stun);
	bool CanHit(const ASCBotPawn* Bot, float Cooldown);
	FVector HookLocation() const;
	UMaterialInstanceDynamic* MakeMaterial(UPrimitiveComponent* Component, const FLinearColor& Color, float Metallic, float Roughness);

	UPROPERTY(VisibleAnywhere, Category = "Hazard")
	TObjectPtr<USceneComponent> Root;

	/** The fixed parts: slot, nozzle, frame, rails. */
	UPROPERTY(VisibleAnywhere, Category = "Hazard")
	TObjectPtr<UInstancedStaticMeshComponent> Frame;

	/** The moving part: blade, hammer head, panel, hook. */
	UPROPERTY(VisibleAnywhere, Category = "Hazard")
	TObjectPtr<UStaticMeshComponent> Mover;

	UPROPERTY(VisibleAnywhere, Category = "Hazard")
	TObjectPtr<UStaticMeshComponent> Lamp;

	UPROPERTY(VisibleAnywhere, Category = "Hazard")
	TObjectPtr<UPointLightComponent> Glow;

	/** Flame and spark particles. */
	UPROPERTY(VisibleAnywhere, Category = "Hazard")
	TObjectPtr<UInstancedStaticMeshComponent> Fx;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> LampMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> MoverMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> FrameMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> FxMaterial;

	struct FParticle
	{
		FVector Position;
		FVector Velocity;
		float Life;
		float MaxLife;
	};
	TArray<FParticle> Particles;

	EStage Stage = EStage::Idle;
	float StageTime = 0.f;
	float CycleTime = 0.f;
	float Spin = 0.f;
	float TickTimer = 0.f;
	bool bEnabled = true;
	bool bFiredThisCycle = false;
	float VenueScale = 1.f;
	TMap<TWeakObjectPtr<ASCBotPawn>, float> LastHitTime;
};
