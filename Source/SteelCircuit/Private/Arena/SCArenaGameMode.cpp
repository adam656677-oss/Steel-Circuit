#include "Arena/SCArenaGameMode.h"

#include "Arena/SCArenaHUD.h"
#include "Bots/SCBotPartDefinition.h"
#include "Bots/SCBotPawn.h"
#include "Circuit/SCCircuitSimulator.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Hub/SCPlayerController.h"
#include "Workshop/SCWorkshopSubsystem.h"

#define LOCTEXT_NAMESPACE "SCArena"

namespace
{
	const FName TagCenter(TEXT("SC_ArenaCenter"));
	const FName TagPlayer(TEXT("SC_PlayerStart"));
	const FName TagOpponent(TEXT("SC_OpponentStart"));
	constexpr float BannerSeconds = 2.5f;
	constexpr float ResetDelay = 4.f;
	constexpr float TrainingResetDelay = 1.5f;
}

ASCArenaGameMode::ASCArenaGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	// Bots are spawned and possessed by hand; no default pawn.
	DefaultPawnClass = nullptr;
	PlayerControllerClass = ASCPlayerController::StaticClass();
	HUDClass = ASCArenaHUD::StaticClass();
}

void ASCArenaGameMode::StartPlay()
{
	Super::StartPlay();
	FindArena();
	SpawnOpponent();
	LinkBots();
	StartRound();
}

void ASCArenaGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	// Not calling Super: it would spawn a default pawn. The player drives their workshop bot.
	FindArena();
	SpawnPlayerBot(NewPlayer);
	LinkBots();
}

void ASCArenaGameMode::FindArena()
{
	if (bArenaFound)
	{
		return;
	}
	bArenaFound = true;
	bool bPlayer = false, bOpponent = false;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TagCenter))
		{
			ArenaCenter = It->GetActorLocation();
		}
		else if (It->ActorHasTag(TagPlayer))
		{
			PlayerStart = It->GetActorTransform();
			bPlayer = true;
		}
		else if (It->ActorHasTag(TagOpponent))
		{
			OpponentStart = It->GetActorTransform();
			bOpponent = true;
		}
	}
	if (!bPlayer)
	{
		PlayerStart = FTransform(FRotator::ZeroRotator, ArenaCenter + FVector(-300.f, 0.f, 40.f));
	}
	if (!bOpponent)
	{
		OpponentStart = FTransform(FRotator(0.f, 180.f, 0.f), ArenaCenter + FVector(300.f, 0.f, 40.f));
	}
}

TArray<USCBotPartDefinition*> ASCArenaGameMode::GetCatalog() const
{
	TArray<USCBotPartDefinition*> Out;
	if (const USCWorkshopSubsystem* Workshop = GetGameInstance() ? GetGameInstance()->GetSubsystem<USCWorkshopSubsystem>() : nullptr)
	{
		for (USCBotPartDefinition* Part : Workshop->GetCatalog())
		{
			Out.Add(Part);
		}
	}
	return Out;
}

USCBotPartDefinition* ASCArenaGameMode::FindPart(FName AssetName) const
{
	for (USCBotPartDefinition* Part : GetCatalog())
	{
		if (Part && Part->GetFName() == AssetName)
		{
			return Part;
		}
	}
	return nullptr;
}

USCBotPartDefinition* ASCArenaGameMode::FirstPart(ESCPartSlot Slot, ESCWeaponArchetype Weapon) const
{
	for (USCBotPartDefinition* Part : GetCatalog())
	{
		if (Part && Part->Slot == Slot && (Weapon == ESCWeaponArchetype::None || Part->Weapon == Weapon))
		{
			return Part;
		}
	}
	return nullptr;
}

FSCWorkshopBot ASCArenaGameMode::MakePlayerBot() const
{
	FSCWorkshopBot Bot;
	if (const USCWorkshopSubsystem* Workshop = GetGameInstance() ? GetGameInstance()->GetSubsystem<USCWorkshopSubsystem>() : nullptr)
	{
		Bot = Workshop->GetActiveBot();
	}
	// A bot with no chassis can't fight yet: lend the player a practice bot.
	if (!Bot.Loadout.GetPart(ESCPartSlot::Chassis))
	{
		Bot = FSCWorkshopBot();
		Bot.Nickname = LOCTEXT("PracticeBot", "Practice Bot");
		for (ESCPartSlot Slot : { ESCPartSlot::Chassis, ESCPartSlot::Locomotion, ESCPartSlot::Armor, ESCPartSlot::Weapon, ESCPartSlot::PowerCore, ESCPartSlot::Controller })
		{
			if (USCBotPartDefinition* Part = FirstPart(Slot))
			{
				Bot.Loadout.Parts.Add(Slot, Part);
			}
		}
		Bot.Board = FSCCircuitSimulator::MakeStarterBoard();
	}
	if (PracticeWeapon != ESCWeaponArchetype::None)
	{
		if (USCBotPartDefinition* Weapon = FirstPart(ESCPartSlot::Weapon, PracticeWeapon))
		{
			Bot.Loadout.Parts.Add(ESCPartSlot::Weapon, Weapon);
		}
	}
	return Bot;
}

FSCWorkshopBot ASCArenaGameMode::MakeOpponentBot() const
{
	FSCWorkshopBot Bot;
	Bot.Nickname = !OpponentName.IsEmpty() ? OpponentName
		: (bTrainingMode ? LOCTEXT("Dummy", "Training Dummy") : LOCTEXT("Scrapper", "Yard Scrapper"));
	Bot.Cosmetics.Paint = OpponentPaint;
	Bot.Cosmetics.Trim = FLinearColor(0.15f, 0.15f, 0.16f);
	for (const FName& Name : OpponentParts)
	{
		if (USCBotPartDefinition* Part = FindPart(Name))
		{
			Bot.Loadout.Parts.Add(Part->Slot, Part);
		}
	}
	if (Bot.Loadout.Parts.Num() == 0)
	{
		const TArray<FName> Default = { TEXT("BP_Chassis_SalvageTank"), TEXT("BP_Drive_MowerTreads"), TEXT("BP_Weapon_DoorHammer"),
			TEXT("BP_Armor_SteelPlate"), TEXT("BP_Power_DrillPack"), TEXT("BP_Controller_ClubBoard") };
		for (const FName& Name : Default)
		{
			if (USCBotPartDefinition* Part = FindPart(Name))
			{
				Bot.Loadout.Parts.Add(Part->Slot, Part);
			}
		}
	}
	Bot.Board = FSCCircuitSimulator::MakeStarterBoard();
	return Bot;
}

void ASCArenaGameMode::SpawnOpponent()
{
	if (OpponentBot)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	OpponentBot = GetWorld()->SpawnActor<ASCBotPawn>(ASCBotPawn::StaticClass(), OpponentStart, Params);
	if (!OpponentBot)
	{
		return;
	}
	OpponentBot->SetArena(ArenaCenter, ArenaHalfExtent);
	OpponentBot->SetupBot(MakeOpponentBot(), IsFullMoveset());
	OpponentBot->bInfiniteHealth = bTrainingMode;
	OpponentBot->OnKnockedOut.AddUObject(this, &ASCArenaGameMode::OnBotKnockedOut);

	OpponentAI = GetWorld()->SpawnActor<ASCBotAIController>();
	if (OpponentAI)
	{
		OpponentAI->Behavior = bTrainingMode ? TrainingBehavior : ESCDummyBehavior::CPU;
		OpponentAI->Difficulty = OpponentDifficulty;
		OpponentAI->Possess(OpponentBot);
	}
}

void ASCArenaGameMode::SpawnPlayerBot(APlayerController* Player)
{
	if (!Player)
	{
		return;
	}
	if (!PlayerBot)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		PlayerBot = GetWorld()->SpawnActor<ASCBotPawn>(ASCBotPawn::StaticClass(), PlayerStart, Params);
		if (!PlayerBot)
		{
			return;
		}
		PlayerBot->SetArena(ArenaCenter, ArenaHalfExtent);
		PlayerBot->SetupBot(MakePlayerBot(), IsFullMoveset());
		PlayerBot->OnKnockedOut.AddUObject(this, &ASCArenaGameMode::OnBotKnockedOut);
	}
	Player->Possess(PlayerBot);
	Player->SetControlRotation(FRotator(-15.f, PlayerStart.Rotator().Yaw, 0.f));
}

void ASCArenaGameMode::LinkBots()
{
	if (PlayerBot && OpponentBot)
	{
		PlayerBot->SetOpponent(OpponentBot);
		OpponentBot->SetOpponent(PlayerBot);
	}
}

void ASCArenaGameMode::StartRound()
{
	TimeLeft = RoundSeconds;
	bRoundOver = false;
	ResetTimer = 0.f;
	BannerText = bTrainingMode ? LOCTEXT("Training", "TRAINING") : LOCTEXT("Fight", "FIGHT!");
	BannerTime = BannerSeconds;
	if (PlayerBot)
	{
		PlayerBot->StartMatch();
	}
	if (OpponentBot)
	{
		OpponentBot->StartMatch();
	}
}

void ASCArenaGameMode::ResetRound()
{
	if (PlayerBot)
	{
		PlayerBot->SetupBot(MakePlayerBot(), IsFullMoveset());
		PlayerBot->ResetForRound(PlayerStart.GetLocation(), PlayerStart.Rotator());
	}
	if (OpponentBot)
	{
		OpponentBot->SetupBot(MakeOpponentBot(), IsFullMoveset());
		OpponentBot->ResetForRound(OpponentStart.GetLocation(), OpponentStart.Rotator());
		OpponentBot->bInfiniteHealth = bTrainingMode;
	}
	StartRound();
}

void ASCArenaGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	BannerTime = FMath::Max(0.f, BannerTime - DeltaSeconds);

	if (bRoundOver)
	{
		ResetTimer -= DeltaSeconds;
		if (ResetTimer <= 0.f)
		{
			ResetRound();
		}
		return;
	}
	if (bTrainingMode || !PlayerBot || !OpponentBot)
	{
		return;
	}
	TimeLeft = FMath::Max(0.f, TimeLeft - DeltaSeconds);
	if (TimeLeft <= 0.f)
	{
		// Judges' decision: whoever has more of their bot left.
		const float Mine = PlayerBot->GetDamage().TotalFraction();
		const float Theirs = OpponentBot->GetDamage().TotalFraction();
		ASCBotPawn* Winner = FMath::IsNearlyEqual(Mine, Theirs, 0.01f) ? nullptr : (Mine > Theirs ? PlayerBot.Get() : OpponentBot.Get());
		EndRound(Winner, LOCTEXT("Decision", "JUDGES' DECISION"));
	}
}

void ASCArenaGameMode::OnBotKnockedOut(ASCBotPawn* Bot, bool bRingOut)
{
	if (bRoundOver)
	{
		return;
	}
	ASCBotPawn* Winner = Bot == PlayerBot ? OpponentBot.Get() : PlayerBot.Get();
	EndRound(Winner, bRingOut ? LOCTEXT("RingOut", "RING OUT") : LOCTEXT("KO", "KNOCKOUT"));
}

void ASCArenaGameMode::EndRound(ASCBotPawn* Winner, const FText& How)
{
	bRoundOver = true;
	ResetTimer = bTrainingMode ? TrainingResetDelay : ResetDelay;
	BannerText = Winner
		? FText::Format(LOCTEXT("Wins", "{0}\n{1} WINS"), How, Winner->GetDisplayName())
		: FText::Format(LOCTEXT("Draw", "{0}\nDRAW"), How);
	BannerTime = ResetTimer;
}

FText ASCArenaGameMode::GetBanner() const
{
	return BannerTime > 0.f ? BannerText : FText::GetEmpty();
}

void ASCArenaGameMode::CycleDummyBehavior()
{
	if (!bTrainingMode)
	{
		return;
	}
	TrainingBehavior = static_cast<ESCDummyBehavior>((static_cast<int32>(TrainingBehavior) + 1) % (static_cast<int32>(ESCDummyBehavior::CPU) + 1));
	if (OpponentAI)
	{
		OpponentAI->Behavior = TrainingBehavior;
	}
	BannerText = FText::Format(LOCTEXT("DummyIs", "DUMMY: {0}"), ASCBotAIController::BehaviorLabel(TrainingBehavior));
	BannerTime = 1.2f;
}

ESCDummyBehavior ASCArenaGameMode::GetDummyBehavior() const
{
	return OpponentAI ? OpponentAI->Behavior : TrainingBehavior;
}

void ASCArenaGameMode::CyclePracticeWeapon()
{
	if (!bTrainingMode)
	{
		return;
	}
	// Own weapon, then each archetype the catalog has a part for.
	const TArray<ESCWeaponArchetype> All = FSCMovesets::AllArchetypes();
	int32 Index = All.IndexOfByKey(PracticeWeapon);
	for (int32 Tries = 0; Tries <= All.Num(); ++Tries)
	{
		Index = Index + 1;
		if (Index >= All.Num())
		{
			PracticeWeapon = ESCWeaponArchetype::None;
			break;
		}
		if (FirstPart(ESCPartSlot::Weapon, All[Index]))
		{
			PracticeWeapon = All[Index];
			break;
		}
	}
	BannerText = PracticeWeapon == ESCWeaponArchetype::None
		? LOCTEXT("OwnWeapon", "YOUR OWN WEAPON")
		: FText::Format(LOCTEXT("Practice", "PRACTICE: {0}"), FSCMovesets::For(PracticeWeapon).Name);
	BannerTime = 1.2f;
	ResetRound();
}

void ASCArenaGameMode::ToggleFullMoveset()
{
	if (!bTrainingMode)
	{
		return;
	}
	FullMovesetOverride = !IsFullMoveset();
	BannerText = *FullMovesetOverride ? LOCTEXT("Full", "FULL MOVESET") : LOCTEXT("Simple", "SCHOOL LEAGUE MOVESET");
	BannerTime = 1.2f;
	ResetRound();
}

bool ASCArenaGameMode::IsFullMoveset() const
{
	if (FullMovesetOverride.IsSet())
	{
		return *FullMovesetOverride;
	}
	// Night fights use the full moveset; the School League starts simplified.
	const USCWorkshopSubsystem* Workshop = GetGameInstance() ? GetGameInstance()->GetSubsystem<USCWorkshopSubsystem>() : nullptr;
	return Workshop ? Workshop->IsNightTrack() : true;
}

#undef LOCTEXT_NAMESPACE
