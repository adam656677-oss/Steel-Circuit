#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Workshop/SCWorkshopTypes.h"
#include "SCPlayerController.generated.h"

class SSCBenchScreen;
class USCInputConfig;

UCLASS()
class STEELCIRCUIT_API ASCPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/** Built on first use, so the pawn can bind even if it is possessed before BeginPlay. */
	USCInputConfig* GetInputConfig();

	/** Opens a bench screen over the game, hands input to it, and stops the character. False if one is already open. */
	bool OpenBench(ESCBench Bench);

	/** Closes the open bench screen, returns input to the character, and saves. */
	void CloseBench();

	UFUNCTION(BlueprintPure, Category = "Workshop")
	bool IsBenchOpen() const { return BenchScreen.IsValid(); }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void RemoveBenchWidget();

	UPROPERTY()
	TObjectPtr<USCInputConfig> InputConfig;

	TSharedPtr<SSCBenchScreen> BenchScreen;
};
