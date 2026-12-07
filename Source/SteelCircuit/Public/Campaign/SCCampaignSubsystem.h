#pragma once

#include "Campaign/SCStoryBeat.h"
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SCCampaignSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSCOnBeatChanged, FName, BeatId);

/**
 * Owns the campaign calendar: which beat comes next, what is complete, and story flags.
 * Day and night beats share one ordered list; the School League edition simply never sees the nights.
 */
UCLASS()
class STEELCIRCUIT_API USCCampaignSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Sorts by Order and drops beats that do not belong in the edition. Pure, so tests can call it. */
	static TArray<FSCStoryBeat> BuildPlaythroughOrder(TArrayView<const FSCStoryBeat> AllBeats, bool bNeonLeagueAvailable);

	/** Replaces the beat list (already filtered and ordered) and resets progress. */
	void SetBeats(TArray<FSCStoryBeat> InBeats);

	/** Loads beats from the data table named in USCGameSettings. Returns false if the table is missing. */
	bool LoadBeatsFromSettings();

	UFUNCTION(BlueprintCallable, Category = "Campaign")
	void StartNewCampaign();

	/** Restores progress from the save slot. Returns false if there is no compatible save. */
	UFUNCTION(BlueprintCallable, Category = "Campaign")
	bool LoadCampaign();

	UFUNCTION(BlueprintCallable, Category = "Campaign")
	bool SaveCampaign() const;

	UFUNCTION(BlueprintPure, Category = "Campaign")
	bool HasSave() const;

	/** Copies the current beat into OutBeat. False when the campaign is finished or empty. */
	UFUNCTION(BlueprintPure, Category = "Campaign")
	bool GetCurrentBeat(FSCStoryBeat& OutBeat) const;

	const FSCStoryBeat* GetCurrentBeatPtr() const;

	/** Marks the current beat complete, grants its flag, moves to the next beat and autosaves. */
	UFUNCTION(BlueprintCallable, Category = "Campaign")
	bool CompleteCurrentBeat();

	UFUNCTION(BlueprintPure, Category = "Campaign")
	bool HasFlag(FName Flag) const { return StoryFlags.Contains(Flag); }

	UFUNCTION(BlueprintCallable, Category = "Campaign")
	void SetFlag(FName Flag);

	UFUNCTION(BlueprintPure, Category = "Campaign")
	bool IsFinished() const { return Beats.Num() > 0 && CurrentIndex >= Beats.Num(); }

	UFUNCTION(BlueprintPure, Category = "Campaign")
	int32 GetBeatCount() const { return Beats.Num(); }

	UFUNCTION(BlueprintPure, Category = "Campaign")
	int32 GetCurrentIndex() const { return CurrentIndex; }

	/** Fires after the current beat changes (None when the campaign is finished). */
	UPROPERTY(BlueprintAssignable, Category = "Campaign")
	FSCOnBeatChanged OnBeatChanged;

	/** Tests turn this off so they never touch the player's save. */
	bool bAutoSave = true;

private:
	void BroadcastBeatChanged();
	class USCWorkshopSubsystem* GetWorkshop() const;

	UPROPERTY()
	TArray<FSCStoryBeat> Beats;

	int32 CurrentIndex = 0;

	TSet<FName> CompletedBeats;
	TSet<FName> StoryFlags;
};
