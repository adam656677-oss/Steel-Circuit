#include "League/SCLeagueSubsystem.h"

#include "Campaign/SCCampaignSubsystem.h"
#include "Engine/GameInstance.h"

DEFINE_LOG_CATEGORY_STATIC(LogSCLeague, Log, All);

void USCLeagueSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<USCCampaignSubsystem>();
	bLoaded = FSCLeagueData::LoadDefault(Data, LoadError);
	if (!bLoaded)
	{
		UE_LOG(LogSCLeague, Error, TEXT("League data not loaded: %s"), *LoadError);
	}
}

const FSCSeries* USCLeagueSubsystem::GetCurrentSeries() const
{
	const USCCampaignSubsystem* Campaign = GetGameInstance()->GetSubsystem<USCCampaignSubsystem>();
	const FSCStoryBeat* Beat = Campaign ? Campaign->GetCurrentBeatPtr() : nullptr;
	if (!Beat || (Beat->Kind != ESCBeatKind::SchoolMatch && Beat->Kind != ESCBeatKind::PitFight))
	{
		return nullptr;
	}
	return Data.FindSeriesForBeat(Beat->BeatId);
}

FString USCLeagueSubsystem::GetCurrentMatchMap() const
{
	const FSCSeries* Series = GetCurrentSeries();
	const FSCVenue* Venue = Series ? Data.FindVenue(Series->Venue) : nullptr;
	return Venue ? Venue->Map : FString();
}
