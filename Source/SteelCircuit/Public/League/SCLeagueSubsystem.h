#pragma once

#include "CoreMinimal.h"
#include "League/SCLeagueData.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SCLeagueSubsystem.generated.h"

/**
 * Holds the league data (venues, teams, opposing bots, which matches each beat plays) for the
 * whole session, and answers "where is the next match?" for the garage's driveway door.
 */
UCLASS()
class STEELCIRCUIT_API USCLeagueSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	const FSCLeagueData& GetData() const { return Data; }
	bool IsLoaded() const { return bLoaded; }
	const FString& GetLoadError() const { return LoadError; }

	/** The series the campaign's current beat plays, or null when the current beat is not a match. */
	const FSCSeries* GetCurrentSeries() const;

	/** The level the current beat's matches are played in. Empty when the current beat is not a match. */
	FString GetCurrentMatchMap() const;

private:
	FSCLeagueData Data;
	bool bLoaded = false;
	FString LoadError;
};
