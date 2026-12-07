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
};
