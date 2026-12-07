#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "SCPlayerController.generated.h"

class USCInputConfig;

UCLASS()
class STEELCIRCUIT_API ASCPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/** Built on first use, so the pawn can bind even if it is possessed before BeginPlay. */
	USCInputConfig* GetInputConfig();

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TObjectPtr<USCInputConfig> InputConfig;
};
