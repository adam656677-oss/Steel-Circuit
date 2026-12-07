#pragma once

#include "Circuit/SCWiringEditor.h"
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Workshop/SCTutorial.h"
#include "Workshop/SCWorkshopTypes.h"
#include "SCWorkshopSubsystem.generated.h"

class USCBotPartDefinition;
class USCCampaignSubsystem;
class USCSaveGame;

/**
 * The Garage's memory: the part catalog and both bots, the Hornets' (Andrew, by day) and the Hawk's
 * (Adam, by night). The bench screens edit the bot that belongs to the current story beat.
 * Saved with the campaign.
 */
UCLASS()
class STEELCIRCUIT_API USCWorkshopSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Loads every BotPart asset. Safe to call again after new parts are imported. */
	void LoadCatalog();

	/** Tests and tools can supply a catalog directly. */
	void SetCatalog(const TArray<USCBotPartDefinition*>& InCatalog);

	TConstArrayView<TObjectPtr<USCBotPartDefinition>> GetCatalog() const { return Catalog; }

	/** Fresh bots for a new campaign: an empty frame for Andrew, Adam's own fighter for the nights. */
	void ResetBots();

	/** True when the current beat is one of Adam's nights. */
	bool IsNightTrack() const;

	ESCBuildMode GetBuildMode() const { return IsNightTrack() ? ESCBuildMode::Freeform : ESCBuildMode::ModularKit; }

	FSCWorkshopBot& GetActiveBot() { return IsNightTrack() ? NightBot : DayBot; }
	const FSCWorkshopBot& GetActiveBot() const { return IsNightTrack() ? NightBot : DayBot; }

	// Build bench ----------------------------------------------------------

	TArray<USCBotPartDefinition*> GetPartsForSlot(ESCPartSlot Slot) const;

	/** Fits Part in its slot. Returns false if it isn't available in this league. */
	bool Equip(USCBotPartDefinition* Part);

	void Unequip(ESCPartSlot Slot);

	FSCBotStats GetStats() const { return FSCBuildBench::ComputeStats(GetActiveBot()); }

	void SetCosmetics(const FSCBotCosmetics& Cosmetics);

	// Wiring bench ---------------------------------------------------------

	/** Starts an editing session on the active bot's board. */
	FSCWiringEditor& BeginWiring();

	FSCWiringEditor& GetWiringEditor() { return WiringEditor; }

	/** Copies the editor's board back to the bot after a change. */
	void CommitWiring();

	/** Day bots get hints toward the right wiring (School League default); Adam's board does not. */
	bool AreWiringHintsEnabled() const { return !IsNightTrack(); }

	// Coding bench ---------------------------------------------------------

	void SetProgram(const FSCAssistProgram& Program);

	// Tutorials ------------------------------------------------------------

	/** The tutorial the current story beat runs on Bench, if it isn't finished yet. */
	const FSCTutorial* GetActiveTutorial(ESCBench Bench) const;

	/** Index of the current step in the active tutorial; Steps.Num() once complete. */
	int32 GetTutorialStep(const FSCTutorial& Tutorial) const;

	/** Set briefly after a tutorial's last step, so its bench can show the outro. */
	const FSCTutorial* GetJustFinishedTutorial(ESCBench Bench) const;

	void RecordMilestone(FName Milestone);

	// Save -----------------------------------------------------------------

	void WriteToSave(USCSaveGame& Save) const;
	void ReadFromSave(const USCSaveGame& Save);

	/** Fires after any change to the active bot or tutorial progress. */
	FSimpleMulticastDelegate OnChanged;

	/** Off in tests, so nothing touches the campaign or the save. */
	bool bDriveCampaign = true;

	/** Tests can force the track instead of reading the campaign. */
	TOptional<bool> NightTrackOverride;

	/** The bots, visible for saving and tests. */
	UPROPERTY()
	FSCWorkshopBot DayBot;

	UPROPERTY()
	FSCWorkshopBot NightBot;

private:
	void Changed();
	void UpdateTutorials();
	USCCampaignSubsystem* GetCampaign() const;
	USCBotPartDefinition* FindPartByName(FName AssetName) const;

	UPROPERTY()
	TArray<TObjectPtr<USCBotPartDefinition>> Catalog;

	UPROPERTY()
	FSCWiringEditor WiringEditor;

	TMap<FName, int32> TutorialProgress;
	TSet<FName> Milestones;
	FName JustFinishedFlag;
};
