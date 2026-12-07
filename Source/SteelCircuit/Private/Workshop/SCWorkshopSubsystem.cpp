#include "Workshop/SCWorkshopSubsystem.h"

#include "Bots/SCBotPartDefinition.h"
#include "Campaign/SCCampaignSubsystem.h"
#include "Campaign/SCSaveGame.h"
#include "Circuit/SCCircuitSimulator.h"
#include "Coding/SCAssistCode.h"
#include "Core/SCGameSettings.h"
#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "SteelCircuit.h"

#define LOCTEXT_NAMESPACE "SCWorkshop"

void USCWorkshopSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<USCCampaignSubsystem>();
	Super::Initialize(Collection);

	LoadCatalog();
	ResetBots();

	// The campaign loads its save before this subsystem exists, so read the bots from the same slot here.
	const FString& Slot = GetDefault<USCGameSettings>()->CampaignSaveSlot;
	if (UGameplayStatics::DoesSaveGameExist(Slot, 0))
	{
		if (const USCSaveGame* Save = Cast<USCSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot, 0)))
		{
			if (Save->Edition == USCGameSettings::GetActiveEdition())
			{
				ReadFromSave(*Save);
			}
		}
	}
	UE_LOG(LogSteelCircuit, Log, TEXT("Workshop: %d parts in the catalog."), Catalog.Num());
}

void USCWorkshopSubsystem::LoadCatalog()
{
	Catalog.Reset();
	if (!UAssetManager::IsInitialized())
	{
		return;
	}
	UAssetManager& Assets = UAssetManager::Get();
	TArray<FPrimaryAssetId> Ids;
	Assets.GetPrimaryAssetIdList(FPrimaryAssetType(TEXT("BotPart")), Ids);
	for (const FPrimaryAssetId& Id : Ids)
	{
		const FSoftObjectPath Path = Assets.GetPrimaryAssetPath(Id);
		if (USCBotPartDefinition* Part = Cast<USCBotPartDefinition>(Path.TryLoad()))
		{
			Catalog.Add(Part);
		}
	}
	if (Catalog.Num() == 0)
	{
		UE_LOG(LogSteelCircuit, Warning, TEXT("Workshop: no bot parts found. Run the editor build script (sc_build_all)."));
	}
}

void USCWorkshopSubsystem::SetCatalog(const TArray<USCBotPartDefinition*>& InCatalog)
{
	Catalog.Reset();
	for (USCBotPartDefinition* Part : InCatalog)
	{
		Catalog.Add(Part);
	}
}

USCBotPartDefinition* USCWorkshopSubsystem::FindPartByName(FName AssetName) const
{
	for (USCBotPartDefinition* Part : Catalog)
	{
		if (Part && Part->GetFName() == AssetName)
		{
			return Part;
		}
	}
	return nullptr;
}

void USCWorkshopSubsystem::ResetBots()
{
	// Andrew's bot starts as an empty frame on the bench: D1.1 builds it with Dad.
	DayBot = FSCWorkshopBot();
	DayBot.Nickname = LOCTEXT("DayBotName", "Hornet");
	DayBot.Board = FSCWiringEditor::MakeSchoolBoard();
	DayBot.Program = FSCAssistCode::MakeEmptyProgram();

	// Adam has fought small-time for a while: his bot is built, wired and coded.
	NightBot = FSCWorkshopBot();
	NightBot.Nickname = LOCTEXT("NightBotName", "Hawk");
	NightBot.Cosmetics.Paint = FLinearColor(0.08f, 0.08f, 0.1f);
	NightBot.Cosmetics.Trim = FLinearColor(1.f, 0.1f, 0.65f);
	NightBot.Board = USCCircuitSimulator::MakeStarterBoard();
	NightBot.Program = FSCAssistCode::MakeHawkProgram();
	for (const FName& Name : GetDefault<USCGameSettings>()->NightStarterParts)
	{
		if (USCBotPartDefinition* Part = FindPartByName(Name))
		{
			NightBot.Loadout.Parts.Add(Part->Slot, Part);
		}
	}

	WiringEditor = FSCWiringEditor();
	TutorialProgress.Reset();
	Milestones.Reset();
	JustFinishedFlag = NAME_None;
	OnChanged.Broadcast();
}

USCCampaignSubsystem* USCWorkshopSubsystem::GetCampaign() const
{
	const UGameInstance* GameInstance = Cast<UGameInstance>(GetOuter());
	return GameInstance ? GameInstance->GetSubsystem<USCCampaignSubsystem>() : nullptr;
}

bool USCWorkshopSubsystem::IsNightTrack() const
{
	if (NightTrackOverride.IsSet())
	{
		return NightTrackOverride.GetValue();
	}
	const USCCampaignSubsystem* Campaign = GetCampaign();
	const FSCStoryBeat* Beat = Campaign ? Campaign->GetCurrentBeatPtr() : nullptr;
	return Beat && Beat->Track == ESCStoryTrack::Night && USCGameSettings::IsNeonLeagueAvailable();
}

TArray<USCBotPartDefinition*> USCWorkshopSubsystem::GetPartsForSlot(ESCPartSlot Slot) const
{
	return FSCBuildBench::PartsForSlot(Catalog, Slot, IsNightTrack());
}

bool USCWorkshopSubsystem::Equip(USCBotPartDefinition* Part)
{
	if (!FSCBuildBench::IsAvailable(Part, IsNightTrack()))
	{
		return false;
	}
	FSCWorkshopBot& Bot = GetActiveBot();
	const USCBotPartDefinition* Previous = Bot.Loadout.GetPart(Part->Slot);
	if (Previous == Part)
	{
		return true;
	}
	if (Previous)
	{
		Milestones.Add(SCMilestones::SwappedPart);
	}
	Bot.Loadout.Parts.Add(Part->Slot, Part);
	Changed();
	return true;
}

void USCWorkshopSubsystem::Unequip(ESCPartSlot Slot)
{
	if (GetActiveBot().Loadout.Parts.Remove(Slot) > 0)
	{
		Changed();
	}
}

void USCWorkshopSubsystem::SetCosmetics(const FSCBotCosmetics& Cosmetics)
{
	GetActiveBot().Cosmetics = Cosmetics;
	Changed();
}

FSCWiringEditor& USCWorkshopSubsystem::BeginWiring()
{
	const FSCCircuitBoard Reference = AreWiringHintsEnabled() ? USCCircuitSimulator::MakeStarterBoard() : FSCCircuitBoard();
	WiringEditor.Begin(GetActiveBot().Board, Reference, FSCWiringEditor::MakeStarterLayout());
	return WiringEditor;
}

void USCWorkshopSubsystem::CommitWiring()
{
	GetActiveBot().Board = WiringEditor.Board;
	Changed();
}

void USCWorkshopSubsystem::SetProgram(const FSCAssistProgram& Program)
{
	GetActiveBot().Program = Program;
	Changed();
}

void USCWorkshopSubsystem::RecordMilestone(FName Milestone)
{
	bool bAlreadyThere = false;
	Milestones.Add(Milestone, &bAlreadyThere);
	if (!bAlreadyThere)
	{
		Changed();
	}
}

const FSCTutorial* USCWorkshopSubsystem::GetActiveTutorial(ESCBench Bench) const
{
	const USCCampaignSubsystem* Campaign = GetCampaign();
	const FSCStoryBeat* Beat = Campaign ? Campaign->GetCurrentBeatPtr() : nullptr;
	if (!Beat || Beat->GrantsFlag.IsNone() || Campaign->HasFlag(Beat->GrantsFlag))
	{
		return nullptr;
	}
	const FSCTutorial* Tutorial = FSCTutorials::FindByFlag(Beat->GrantsFlag);
	return Tutorial && Tutorial->Bench == Bench ? Tutorial : nullptr;
}

int32 USCWorkshopSubsystem::GetTutorialStep(const FSCTutorial& Tutorial) const
{
	const int32* Step = TutorialProgress.Find(Tutorial.Flag);
	return Step ? *Step : 0;
}

const FSCTutorial* USCWorkshopSubsystem::GetJustFinishedTutorial(ESCBench Bench) const
{
	const FSCTutorial* Tutorial = JustFinishedFlag.IsNone() ? nullptr : FSCTutorials::FindByFlag(JustFinishedFlag);
	return Tutorial && Tutorial->Bench == Bench ? Tutorial : nullptr;
}

void USCWorkshopSubsystem::Changed()
{
	UpdateTutorials();
	OnChanged.Broadcast();
}

void USCWorkshopSubsystem::UpdateTutorials()
{
	for (const ESCBench Bench : { ESCBench::Build, ESCBench::Wiring, ESCBench::Coding })
	{
		const FSCTutorial* Tutorial = GetActiveTutorial(Bench);
		if (!Tutorial)
		{
			continue;
		}
		const int32 Step = FSCTutorials::Advance(*Tutorial, GetTutorialStep(*Tutorial), GetActiveBot(), Milestones);
		TutorialProgress.Add(Tutorial->Flag, Step);
		if (Step < Tutorial->Steps.Num() || !bDriveCampaign)
		{
			continue;
		}

		// Finished: grant the flag, and if this tutorial was the beat itself (D1.1), move the story on.
		JustFinishedFlag = Tutorial->Flag;
		USCCampaignSubsystem* Campaign = GetCampaign();
		if (!Campaign)
		{
			continue;
		}
		const FSCStoryBeat* Beat = Campaign->GetCurrentBeatPtr();
		const bool bTutorialBeat = Beat && Beat->Kind == ESCBeatKind::Tutorial && Beat->GrantsFlag == Tutorial->Flag;
		Campaign->SetFlag(Tutorial->Flag);
		if (bTutorialBeat)
		{
			Campaign->CompleteCurrentBeat();
		}
		UE_LOG(LogSteelCircuit, Log, TEXT("Workshop: tutorial %s complete."), *Tutorial->Flag.ToString());
	}
}

void USCWorkshopSubsystem::WriteToSave(USCSaveGame& Save) const
{
	Save.bHasWorkshop = true;
	Save.DayBot = DayBot;
	Save.NightBot = NightBot;
}

void USCWorkshopSubsystem::ReadFromSave(const USCSaveGame& Save)
{
	if (!Save.bHasWorkshop)
	{
		return;
	}
	DayBot = Save.DayBot;
	NightBot = Save.NightBot;
	// Parts deleted from the project since the save leave empty slots rather than dangling entries.
	for (FSCWorkshopBot* Bot : { &DayBot, &NightBot })
	{
		for (auto It = Bot->Loadout.Parts.CreateIterator(); It; ++It)
		{
			if (!It.Value())
			{
				It.RemoveCurrent();
			}
		}
	}
	OnChanged.Broadcast();
}

#undef LOCTEXT_NAMESPACE
