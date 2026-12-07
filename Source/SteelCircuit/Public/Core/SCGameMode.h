#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SCGameMode.generated.h"

/** Default game mode for hub levels: on-foot character, Enhanced Input controller, Phase 0 HUD. */
UCLASS()
class STEELCIRCUIT_API ASCGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASCGameMode();
};
