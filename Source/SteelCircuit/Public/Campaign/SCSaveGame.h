#pragma once

#include "CoreMinimal.h"
#include "Core/SCGameSettings.h"
#include "GameFramework/SaveGame.h"
#include "Workshop/SCWorkshopTypes.h"
#include "SCSaveGame.generated.h"

/** Campaign progress on disk. Bump Version when fields change and migrate in USCCampaignSubsystem. */
UCLASS()
class STEELCIRCUIT_API USCSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	/** 2: the workshop bots (parts, paint, wiring, assist code). */
	static constexpr int32 CurrentVersion = 2;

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

	/** False in version 1 saves, which predate the workshop: the bots then start fresh. */
	UPROPERTY()
	bool bHasWorkshop = false;

	UPROPERTY()
	FSCWorkshopBot DayBot;

	UPROPERTY()
	FSCWorkshopBot NightBot;
};
