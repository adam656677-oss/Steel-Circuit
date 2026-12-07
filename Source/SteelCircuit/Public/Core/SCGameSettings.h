#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Engine/DeveloperSettings.h"
#include "SCGameSettings.generated.h"

/** The two editions built from this one codebase (story bible decision #9). */
UENUM(BlueprintType)
enum class ESCEdition : uint8
{
	/** Steel Circuit, rated M: School League days and Neon League nights. */
	Full UMETA(DisplayName = "Steel Circuit (Full, M)"),
	/** Steel Circuit: School League, rated E10+: the days only. No Neon League content. */
	SchoolLeague UMETA(DisplayName = "Steel Circuit: School League (E10+)")
};

/**
 * Project-wide game settings, editable under Project Settings > Game > Steel Circuit
 * and stored in Config/DefaultGame.ini.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Steel Circuit"))
class STEELCIRCUIT_API USCGameSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Which edition this build is. Launching with -SchoolEdition forces the School League edition. */
	UPROPERTY(Config, EditAnywhere, Category = "Edition")
	ESCEdition Edition = ESCEdition::Full;

	/** Data table of FSCStoryBeat rows: the whole campaign calendar. Built from Data/Campaign/StoryBeats.csv. */
	UPROPERTY(Config, EditAnywhere, Category = "Campaign")
	TSoftObjectPtr<UDataTable> StoryBeatTable;

	/** Save slot the campaign is written to. */
	UPROPERTY(Config, EditAnywhere, Category = "Campaign")
	FString CampaignSaveSlot = TEXT("Campaign");

	/** Asset names of the parts on Adam's bot at the start of the nights. */
	UPROPERTY(Config, EditAnywhere, Category = "Workshop")
	TArray<FName> NightStarterParts;

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** The edition in effect right now (settings value, overridden by the -SchoolEdition switch). */
	static ESCEdition GetActiveEdition();

	/** False in the School League edition: night story, pits and on-foot set pieces must never load. */
	static bool IsNeonLeagueAvailable();
};
