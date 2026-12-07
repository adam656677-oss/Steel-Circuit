#pragma once

#include "CoreMinimal.h"
#include "Core/SCGameSettings.h"
#include "GameFramework/SaveGame.h"
#include "SCSaveGame.generated.h"

/** Campaign progress on disk. Bump Version when fields change and migrate in USCCampaignSubsystem. */
UCLASS()
class STEELCIRCUIT_API USCSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentVersion = 1;

	UPROPERTY()
	int32 Version = CurrentVersion;

	UPROPERTY()
	ESCEdition Edition = ESCEdition::Full;

	/** The beat the player is on. None once the campaign is finished. */
	UPROPERTY()
	FName CurrentBeatId;

	UPROPERTY()
	TArray<FName> CompletedBeats;

	UPROPERTY()
	TArray<FName> StoryFlags;
};
