#include "Campaign/SCCampaignSubsystem.h"

#include "Campaign/SCSaveGame.h"
#include "Core/SCGameSettings.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "SteelCircuit.h"
#include "Workshop/SCWorkshopSubsystem.h"

void USCCampaignSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (!LoadBeatsFromSettings())
	{
		UE_LOG(LogSteelCircuit, Warning, TEXT("Campaign: no story beat table yet. Run the editor build script (sc_build_all)."));
		return;
	}
	if (!LoadCampaign())
	{
		StartNewCampaign();
	}
}

TArray<FSCStoryBeat> USCCampaignSubsystem::BuildPlaythroughOrder(TArrayView<const FSCStoryBeat> AllBeats, bool bNeonLeagueAvailable)
{
	TArray<FSCStoryBeat> Result;
	for (const FSCStoryBeat& Beat : AllBeats)
	{
		if (Beat.IsInEdition(bNeonLeagueAvailable))
		{
			Result.Add(Beat);
		}
	}
	// Stable so beats sharing an Order keep their table order.
	Result.StableSort([](const FSCStoryBeat& A, const FSCStoryBeat& B) { return A.Order < B.Order; });
	return Result;
}

void USCCampaignSubsystem::SetBeats(TArray<FSCStoryBeat> InBeats)
{
	Beats = MoveTemp(InBeats);
	CurrentIndex = 0;
	CompletedBeats.Reset();
	StoryFlags.Reset();
}

bool USCCampaignSubsystem::LoadBeatsFromSettings()
{
	const USCGameSettings* Settings = GetDefault<USCGameSettings>();
	UDataTable* Table = Settings->StoryBeatTable.LoadSynchronous();
	if (!Table)
	{
		return false;
	}

	TArray<FSCStoryBeat> AllBeats;
	Table->ForeachRow<FSCStoryBeat>(TEXT("LoadBeatsFromSettings"), [&AllBeats](const FName& RowName, const FSCStoryBeat& Row)
	{
		FSCStoryBeat& Beat = AllBeats.Add_GetRef(Row);
		Beat.BeatId = RowName;
	});

	SetBeats(BuildPlaythroughOrder(AllBeats, USCGameSettings::IsNeonLeagueAvailable()));
	UE_LOG(LogSteelCircuit, Log, TEXT("Campaign: %d beats for this edition."), Beats.Num());
	return Beats.Num() > 0;
}

void USCCampaignSubsystem::StartNewCampaign()
{
	CurrentIndex = 0;
	CompletedBeats.Reset();
	StoryFlags.Reset();
	if (USCWorkshopSubsystem* Workshop = GetWorkshop())
	{
		Workshop->ResetBots();
	}
	if (bAutoSave)
	{
		SaveCampaign();
	}
	BroadcastBeatChanged();
}

bool USCCampaignSubsystem::HasSave() const
{
	return UGameplayStatics::DoesSaveGameExist(GetDefault<USCGameSettings>()->CampaignSaveSlot, 0);
}

bool USCCampaignSubsystem::LoadCampaign()
{
	const FString& Slot = GetDefault<USCGameSettings>()->CampaignSaveSlot;
	if (!UGameplayStatics::DoesSaveGameExist(Slot, 0))
	{
		return false;
	}

	const USCSaveGame* Save = Cast<USCSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
	if (!Save || Save->Version > USCSaveGame::CurrentVersion || Save->Edition != USCGameSettings::GetActiveEdition())
	{
		UE_LOG(LogSteelCircuit, Warning, TEXT("Campaign: save in slot '%s' is missing, newer, or from the other edition."), *Slot);
		return false;
	}

	CompletedBeats.Reset();
	CompletedBeats.Append(Save->CompletedBeats);
	StoryFlags.Reset();
	StoryFlags.Append(Save->StoryFlags);

	CurrentIndex = Beats.Num();
	if (!Save->CurrentBeatId.IsNone())
	{
		const int32 Found = Beats.IndexOfByPredicate([&Save](const FSCStoryBeat& Beat) { return Beat.BeatId == Save->CurrentBeatId; });
		// A beat removed from the table falls back to the first beat not yet completed.
		CurrentIndex = Found != INDEX_NONE
			? Found
			: Beats.IndexOfByPredicate([this](const FSCStoryBeat& Beat) { return !CompletedBeats.Contains(Beat.BeatId); });
		if (CurrentIndex == INDEX_NONE)
		{
			CurrentIndex = Beats.Num();
		}
	}

	if (USCWorkshopSubsystem* Workshop = GetWorkshop())
	{
		Workshop->ReadFromSave(*Save);
	}

	BroadcastBeatChanged();
	return true;
}

USCWorkshopSubsystem* USCCampaignSubsystem::GetWorkshop() const
{
	// Null in tests (no game instance) and while the game instance is still creating its subsystems.
	const UGameInstance* GameInstance = Cast<UGameInstance>(GetOuter());
	return GameInstance ? GameInstance->GetSubsystem<USCWorkshopSubsystem>() : nullptr;
}

bool USCCampaignSubsystem::SaveCampaign() const
{
	USCSaveGame* Save = Cast<USCSaveGame>(UGameplayStatics::CreateSaveGameObject(USCSaveGame::StaticClass()));
	Save->Edition = USCGameSettings::GetActiveEdition();
	const FSCStoryBeat* Current = GetCurrentBeatPtr();
	Save->CurrentBeatId = Current ? Current->BeatId : NAME_None;
	Save->CompletedBeats = CompletedBeats.Array();
	Save->StoryFlags = StoryFlags.Array();
	if (const USCWorkshopSubsystem* Workshop = GetWorkshop())
	{
		Workshop->WriteToSave(*Save);
	}
	return UGameplayStatics::SaveGameToSlot(Save, GetDefault<USCGameSettings>()->CampaignSaveSlot, 0);
}

const FSCStoryBeat* USCCampaignSubsystem::GetCurrentBeatPtr() const
{
	return Beats.IsValidIndex(CurrentIndex) ? &Beats[CurrentIndex] : nullptr;
}

bool USCCampaignSubsystem::GetCurrentBeat(FSCStoryBeat& OutBeat) const
{
	if (const FSCStoryBeat* Beat = GetCurrentBeatPtr())
	{
		OutBeat = *Beat;
		return true;
	}
	return false;
}

bool USCCampaignSubsystem::CompleteCurrentBeat()
{
	const FSCStoryBeat* Beat = GetCurrentBeatPtr();
	if (!Beat)
	{
		return false;
	}

	CompletedBeats.Add(Beat->BeatId);
	if (!Beat->GrantsFlag.IsNone())
	{
		StoryFlags.Add(Beat->GrantsFlag);
	}
	++CurrentIndex;

	if (bAutoSave)
	{
		SaveCampaign();
	}
	BroadcastBeatChanged();
	return true;
}

void USCCampaignSubsystem::SetFlag(FName Flag)
{
	if (!Flag.IsNone())
	{
		StoryFlags.Add(Flag);
	}
}

void USCCampaignSubsystem::BroadcastBeatChanged()
{
	const FSCStoryBeat* Beat = GetCurrentBeatPtr();
	OnBeatChanged.Broadcast(Beat ? Beat->BeatId : NAME_None);
}
