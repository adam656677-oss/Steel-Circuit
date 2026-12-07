#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "SCCharacter.generated.h"

class ASCInteractionStation;
class UCameraComponent;
class USpringArmComponent;
class UStaticMeshComponent;
struct FInputActionValue;

/**
 * On-foot third-person character for hubs (Andrew by day, Adam by night).
 * The cylinder body is a stand-in until the MetaHuman cast arrives in the characters phase.
 */
UCLASS()
class STEELCIRCUIT_API ASCCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ASCCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	/** The station in reach, if any. */
	UFUNCTION(BlueprintPure, Category = "Interaction")
	ASCInteractionStation* GetFocusedStation() const { return FocusedStation.Get(); }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body")
	TObjectPtr<UStaticMeshComponent> StandInBody;

private:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void Interact();
	void UpdateFocus();

	TWeakObjectPtr<ASCInteractionStation> FocusedStation;
};
