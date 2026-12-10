#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "SCInputConfig.generated.h"

class UInputAction;
class UInputMappingContext;

/**
 * On-foot input, built in code so every binding is readable and reviewable as text.
 * Keyboard/mouse and gamepad are mapped side by side (GDD section 13: full parity).
 */
UCLASS()
class STEELCIRCUIT_API USCInputConfig : public UObject
{
	GENERATED_BODY()

public:
	/** Creates every action and the mapping context. */
	void Build();

private:
	void BuildBot();

public:

	UPROPERTY()
	TObjectPtr<UInputAction> Move;

	UPROPERTY()
	TObjectPtr<UInputAction> Look;

	UPROPERTY()
	TObjectPtr<UInputAction> Jump;

	UPROPERTY()
	TObjectPtr<UInputAction> Interact;

	UPROPERTY()
	TObjectPtr<UInputMappingContext> OnFootContext;

	// Driving a bot (arena). Move and Look are shared with on foot.

	UPROPERTY()
	TObjectPtr<UInputAction> LightAttack;

	UPROPERTY()
	TObjectPtr<UInputAction> HeavyAttack;

	UPROPERTY()
	TObjectPtr<UInputAction> SpecialAttack;

	UPROPERTY()
	TObjectPtr<UInputAction> Block;

	UPROPERTY()
	TObjectPtr<UInputAction> Dash;

	UPROPERTY()
	TObjectPtr<UInputAction> Overcharge;

	UPROPERTY()
	TObjectPtr<UInputAction> LockOn;

	/** Switches the fight to the broadcast camera and back (GDD section 12). */
	UPROPERTY()
	TObjectPtr<UInputAction> BroadcastCamera;

	// Training Mode (GDD section 11)

	UPROPERTY()
	TObjectPtr<UInputAction> TrainingOverlay;

	UPROPERTY()
	TObjectPtr<UInputAction> TrainingDummy;

	UPROPERTY()
	TObjectPtr<UInputAction> TrainingReset;

	UPROPERTY()
	TObjectPtr<UInputAction> TrainingWeapon;

	UPROPERTY()
	TObjectPtr<UInputAction> TrainingMoveset;

	UPROPERTY()
	TObjectPtr<UInputMappingContext> BotContext;
};
