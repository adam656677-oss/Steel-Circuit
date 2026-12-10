#pragma once

#include "Arena/SCReplay.h"
#include "Bots/SCBotTypes.h"
#include "Coding/SCAssistRuntime.h"
#include "Combat/SCCombatState.h"
#include "Combat/SCDamageModel.h"
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Workshop/SCWorkshopTypes.h"
#include "SCBotPawn.generated.h"

class UBoxComponent;
class UCameraComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USpringArmComponent;
class UStaticMesh;
class UStaticMeshComponent;
struct FInputActionValue;

/** One recent button press, for the Training Mode input display. */
struct FSCInputRecord
{
	FString Label;
	int32 Frame = 0;
};

/** The last attack this bot landed, for the Training Mode frame data readout. */
struct FSCHitLog
{
	FText MoveName;
	ESCHitOutcome Outcome = ESCHitOutcome::Ignored;
	float Damage = 0.f;
	int32 Startup = 0;
	int32 Active = 0;
	int32 Recovery = 0;
	/** Frames this bot is ahead (+) or behind (-) after the hit. */
	int32 Advantage = 0;
	bool bValid = false;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FSCBotKnockedOut, class ASCBotPawn* /*Bot*/, bool /*bRingOut*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FSCBotDamageDealt, class ASCBotPawn* /*Attacker*/, float /*Damage*/);

/**
 * A fighting bot. Built at runtime from a workshop bot (parts, paint, wiring, assist code),
 * driven by a player or an AI controller through the same control calls.
 *
 * Combat logic lives in FSCCombatState and FSCDamageModel (pure, unit-tested); this actor adds
 * movement, reach checks, visuals, sparks and smoke. Visuals are built from engine basic shapes
 * until the art phase brings real meshes; a part with a Mesh set uses it instead.
 */
UCLASS()
class STEELCIRCUIT_API ASCBotPawn : public APawn
{
	GENERATED_BODY()

public:
	ASCBotPawn();

	/** Collision half size, cm. */
	static constexpr float HalfLength = 45.f;
	static constexpr float HalfWidth = 40.f;
	static constexpr float HalfHeight = 18.f;

	// Setup ------------------------------------------------------------------

	/** Assembles the bot. bFullMoveset is false for School League (no parries, two-hit strings). */
	void SetupBot(const FSCWorkshopBot& Bot, bool bFullMoveset);

	/** The ring: a square of HalfExtent around Center. Falling off it is a ring-out. */
	void SetArena(const FVector& Center, float InHalfExtent);

	void SetOpponent(ASCBotPawn* InOpponent) { Opponent = InOpponent; }
	ASCBotPawn* GetOpponent() const { return Opponent.Get(); }

	/** Fires the assist code's match_start handler. */
	void StartMatch();

	/** Full repair and a fresh state at a spawn point. */
	void ResetForRound(const FVector& Location, const FRotator& Rotation);

	/** Carries damage over from the last match of a series (after the pit stop). Call after ResetForRound. */
	void RestoreDamage(const FSCDamageModel& InDamage);

	/** Weapon damage multiplier for bots running parts nobody else can get. Applies at the next SetupBot. */
	void SetDamageBoost(float InBoost) { DamageBoost = FMath::Max(0.1f, InBoost); }

	/** While locked the bot ignores its controller: entrances, countdowns, the pit stop. */
	void SetInputLocked(bool bLocked);
	bool IsInputLocked() const { return bInputLocked; }

	// Arena hazards ------------------------------------------------------------

	/** A hazard hit: damage to the zone (armor applies), a shove in cm/s, and stun frames. Returns damage dealt. */
	float ApplyHazardHit(float InDamage, ESCHitZone Zone, const FVector& Shove, int32 StunFrames);

	// Replays ------------------------------------------------------------------

	FSCBotPose CapturePose() const;
	/** In replay mode the bot stops simulating and shows recorded poses. */
	void SetReplayMode(bool bOn);
	void ApplyPose(const FSCBotPose& Pose);
	bool IsInReplayMode() const { return bReplayMode; }

	// Control: the player and the AI both drive the bot through these -------

	/** World-space move direction; length up to 1. */
	void SetMoveInput(const FVector& WorldDirection);
	void PressAttack(ESCAttackButton Button);
	void SetBlock(bool bHeld);
	void PressDash();
	void ToggleLockOn();
	bool IsLockedOn() const { return bLockOn; }

	// State ------------------------------------------------------------------

	const FSCCombatState& GetCombat() const { return Combat; }
	const FSCDamageModel& GetDamage() const { return Damage; }
	const FSCWorkshopBot& GetBot() const { return Bot; }
	const FSCBotStats& GetStats() const { return Stats; }
	const FSCCircuitResult& GetCircuit() const { return Circuit; }
	float GetBattery() const { return Battery; }
	bool IsKnockedOut() const { return bKnockedOut; }
	bool WasRingedOut() const { return bRingedOut; }
	bool IsAssistActive() const { return Assist.IsLoaded() && Damage.IsAssistOnline(); }
	const FSCAssistRuntime& GetAssist() const { return Assist; }
	/** Metres to the ring edge. */
	float GetEdgeDistance() const;
	const FVector& GetArenaCenter() const { return ArenaCenter; }
	/** Metres between hulls. */
	float GetHullGap(const ASCBotPawn* Other) const;
	FVector GetPlanarVelocity() const { return FVector(Velocity.X, Velocity.Y, 0.f); }
	FText GetDisplayName() const;
	const TArray<FSCInputRecord>& GetInputHistory() const { return InputHistory; }
	const FSCHitLog& GetLastHit() const { return LastHit; }
	/** Last assist actions, newest last, for the HUD. */
	const TArray<FString>& GetAssistLog() const { return AssistLog; }

	FSCBotKnockedOut OnKnockedOut;

	/** This bot's attack connected (hit or blocked): the judges count it. */
	FSCBotDamageDealt OnDamageDealt;

	/** Training dummy: parts refill when the bot would be knocked out. */
	bool bInfiniteHealth = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bot")
	TObjectPtr<UBoxComponent> Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bot")
	TObjectPtr<USceneComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> Camera;

	/** Smoke, sparks and flame: world-space instanced spheres. */
	UPROPERTY(VisibleAnywhere, Category = "Effects")
	TObjectPtr<UInstancedStaticMeshComponent> SmokeFx;

	UPROPERTY(VisibleAnywhere, Category = "Effects")
	TObjectPtr<UInstancedStaticMeshComponent> SparkFx;

	UPROPERTY(VisibleAnywhere, Category = "Effects")
	TObjectPtr<UInstancedStaticMeshComponent> FlameFx;

	virtual void Tick(float DeltaSeconds) override;
	virtual FVector GetVelocity() const override { return Velocity; }
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

protected:
	virtual void BeginPlay() override;

private:
	// Combat
	void FixedStep();
	void TryLandHit(const FSCAttackHit& Hit);
	FSCHitResult ReceiveAttack(const FSCAttackHit& Hit, ASCBotPawn* Attacker);
	ESCHitZone ZoneFrom(const ASCBotPawn* Attacker, const FSCMove* Move) const;
	void ApplyReport(const FSCDamageReport& Report);
	void RefreshProfile();
	void KnockOut(bool bRingOut);
	void RecordInput(const TCHAR* Label);

	// Movement
	void UpdateMovement(float Dt);
	void UpdateFacing(float Dt, float Control);
	void UpdateCamera(float Dt);
	float ControlFactor() const;

	// Assist code
	void UpdateAssist(float Dt);
	void FireAssist(ESCAssistEvent Event);
	void ApplyAssist(const TArray<FSCAssistOutput>& Actions);
	FSCAssistSensors ReadSensors() const;

	// Visuals
	void LoadMaterials();
	void BuildVisuals();
	void ClearVisuals();
	UStaticMeshComponent* AddShape(USceneComponent* Parent, UStaticMesh* Mesh, const FVector& Location, const FRotator& Rotation,
		const FVector& Scale, UMaterialInstanceDynamic* Material);
	USceneComponent* AddPivot(USceneComponent* Parent, const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator);
	UMaterialInstanceDynamic* MakeMaterial(const FLinearColor& Color, float Metallic, float Roughness,
		const FLinearColor& Emissive = FLinearColor::Black, float EmissiveStrength = 0.f);
	UStaticMesh* PartMeshOr(ESCPartSlot Slot, UStaticMesh* Fallback) const;
	void UpdateVisuals(float Dt);
	void ScorchSlot(ESCPartSlot Slot);
	/** Weapon pose: -1 full windup, 0 rest, +1 full strike. */
	float WeaponPose() const;
	FVector SlotWorldLocation(ESCPartSlot Slot) const;

	// Effects
	struct FFxParticle
	{
		FVector Position = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		float Life = 0.f;
		float MaxLife = 1.f;
		float Size = 1.f;
		float Grow = 0.f;
		float Gravity = 0.f;
		float Drag = 0.f;
	};
	void EmitSparks(const FVector& At, const FVector& Away, int32 Count, float Speed);
	void EmitSmoke(const FVector& At, float Size);
	void UpdateFx(float Dt);
	static void StepParticles(TArray<FFxParticle>& Particles, float Dt);
	static void DrawParticles(const TArray<FFxParticle>& Particles, UInstancedStaticMeshComponent* Component);

	// Input handlers
	void OnMove(const FInputActionValue& Value);
	void OnMoveDone(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnLight();
	void OnHeavy();
	void OnSpecial();
	void OnOvercharge() { PressAttack(ESCAttackButton::Overcharge); }
	void OnBlockStart() { SetBlock(true); }
	void OnBlockEnd() { SetBlock(false); }
	void OnDash();
	void OnLockOn() { ToggleLockOn(); }
	void OnTrainingOverlay();
	void OnTrainingDummy();
	void OnTrainingReset();
	void OnTrainingWeapon();
	void OnTrainingMoveset();
	void OnBroadcastCamera();
	/** Passes a press to the match (menus, skipping the entrance). True if the match used it. */
	bool RouteToMatch(uint8 Input);

	// Data
	FSCWorkshopBot Bot;
	FSCBotStats Stats;
	FSCCircuitResult Circuit;
	FSCCombatProfile BaseProfile;
	FSCCombatState Combat;
	FSCDamageModel Damage;
	FSCAssistRuntime Assist;
	bool bFullMoveset = true;
	float DamageBoost = 1.f;
	bool bInputLocked = false;
	bool bReplayMode = false;
	/** Menu stick: true while pushed past the threshold, so one push moves one line. */
	int32 MenuStick = 0;

	TWeakObjectPtr<ASCBotPawn> Opponent;
	TWeakObjectPtr<ASCBotPawn> HeldBy;

	FVector ArenaCenter = FVector::ZeroVector;
	float ArenaHalfExtent = 600.f;
	bool bHasArena = false;

	float StepAccumulator = 0.f;
	FVector Velocity = FVector::ZeroVector;
	FVector MoveInput = FVector::ZeroVector;
	bool bGrounded = false;
	bool bLockOn = true;
	float DashCooldown = 0.f;
	float AutoBrakeTime = 0.f;
	float Battery = 100.f;
	bool bKnockedOut = false;
	bool bRingedOut = false;

	// Assist sensor edges (events fire when a reading crosses its threshold)
	float LastImpact = 0.f;
	bool bWasNearEdge = false;
	bool bWasHeatCritical = false;
	bool bWasBatteryLow = false;
	bool bWasEnemyClose = false;
	TArray<FString> AssistLog;

	TArray<FSCInputRecord> InputHistory;
	FSCHitLog LastHit;

	// Visual state
	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> VisualComponents;

	UPROPERTY()
	TObjectPtr<USceneComponent> WeaponPivot;

	/** Second moving weapon piece: the clamp's other jaw, the saw's disc. */
	UPROPERTY()
	TObjectPtr<USceneComponent> WeaponPivotB;

	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> Wheels;

	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> Legs;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> FlameNozzle;

	TMap<ESCPartSlot, TObjectPtr<UMaterialInstanceDynamic>> SlotMaterials;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	TMap<ESCPartSlot, TArray<TObjectPtr<USceneComponent>>> SlotComponents;

	float WeaponAngle = 0.f;
	float WeaponSpin = 0.f;
	float WheelRoll = 0.f;
	float WalkCycle = 0.f;
	float SmokeTimer = 0.f;
	float FlameTimer = 0.f;

	TArray<FFxParticle> Smoke;
	TArray<FFxParticle> Sparks;
	TArray<FFxParticle> Flames;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CylinderMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> SphereMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> SurfaceMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> SmokeMaterial;
};
