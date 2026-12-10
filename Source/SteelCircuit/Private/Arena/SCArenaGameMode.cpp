#include "Arena/SCArenaGameMode.h"

#include "Arena/SCArenaHUD.h"
#include "Arena/SCArenaHazard.h"
#include "Arena/SCBroadcastCamera.h"
#include "Arena/SCCrowd.h"
#include "Bots/SCBotPartDefinition.h"
#include "Bots/SCBotPawn.h"
#include "Campaign/SCCampaignSubsystem.h"
#include "Circuit/SCCircuitSimulator.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Hub/SCPlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "League/SCLeagueSubsystem.h"
#include "Misc/PackageName.h"
#include "Workshop/SCWorkshopSubsystem.h"

#define LOCTEXT_NAMESPACE "SCArena"

DEFINE_LOG_CATEGORY_STATIC(LogSCArena, Log, All);

namespace SCMatch
{
	const FName TagCenter(TEXT("SC_ArenaCenter"));
	const FName TagPlayer(TEXT("SC_PlayerStart"));
	const FName TagOpponent(TEXT("SC_OpponentStart"));
	constexpr float BannerSeconds = 2.5f;
	constexpr float TrainingResetDelay = 1.5f;
	/** Seconds each bot's entrance lasts. */
	constexpr float EntranceSeconds = 4.5f;
	constexpr float CountdownSeconds = 3.f;
	/** Real seconds of slow motion after a knockout, and how slow. */
	constexpr float FinishSeconds = 1.6f;
	constexpr float FinishDilation = 0.25f;
	/** The replay shows this many seconds before the knockout, at this speed. */
	constexpr float ReplaySeconds = 4.f;
	constexpr float ReplaySpeed = 0.4f;
	/** Driving toward the other bot faster than this (cm/s) counts as advancing. */
	constexpr float AdvanceSpeed = 60.f;
}

ASCArenaGameMode::ASCArenaGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	// Bots are spawned and possessed by hand; no default pawn.
	DefaultPawnClass = nullptr;
	PlayerControllerClass = ASCPlayerController::StaticClass();
	HUDClass = ASCArenaHUD::StaticClass();
}

// Setup ------------------------------------------------------------------------

void ASCArenaGameMode::StartPlay()
{
	Super::StartPlay();
	FindArena();
	SpawnOpponent();
	LinkBots();
	BeginFirstPhase();
}

void ASCArenaGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	// Not calling Super: it would spawn a default pawn. The player drives their workshop bot.
	FindArena();
	SpawnPlayerBot(NewPlayer);
	LinkBots();
	BeginFirstPhase();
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
		if (It->ActorHasTag(SCMatch::TagCenter))
		{
			ArenaCenter = It->GetActorLocation();
		}
		else if (It->ActorHasTag(SCMatch::TagPlayer))
		{
			PlayerStart = It->GetActorTransform();
			bPlayer = true;
		}
		else if (It->ActorHasTag(SCMatch::TagOpponent))
		{
			OpponentStart = It->GetActorTransform();
			bOpponent = true;
		}
	}
	for (TActorIterator<ASCArenaHazard> It(GetWorld()); It; ++It)
	{
		Hazards.Add(*It);
	}
	for (TActorIterator<ASCCrowd> It(GetWorld()); It; ++It)
	{
		Crowds.Add(*It);
	}
	SetupLeague();
	if (!bPlayer)
	{
		PlayerStart = FTransform(FRotator::ZeroRotator, ArenaCenter + FVector(-ArenaHalfExtent * 0.5f, 0.f, 40.f));
	}
	if (!bOpponent)
	{
		OpponentStart = FTransform(FRotator(0.f, 180.f, 0.f), ArenaCenter + FVector(ArenaHalfExtent * 0.5f, 0.f, 40.f));
	}
}

void ASCArenaGameMode::SetupLeague()
{
	const USCLeagueSubsystem* LeagueSys = GetGameInstance() ? GetGameInstance()->GetSubsystem<USCLeagueSubsystem>() : nullptr;
	if (LeagueSys && LeagueSys->IsLoaded())
	{
		League = LeagueSys->GetData();
	}
	else
	{
		FString Error;
		if (!FSCLeagueData::LoadDefault(League, Error))
		{
			UE_LOG(LogSCArena, Warning, TEXT("No league data (%s): this arena plays as training."), *Error);
			return;
		}
	}

	// Which venue is this level? By package path, or by its short name as a fallback.
	const FString Package = UWorld::RemovePIEPrefix(GetWorld()->GetPackage()->GetName());
	const FSCVenue* Found = League.FindVenueByMap(Package);
	if (!Found)
	{
		Found = League.FindVenue(FName(*FPackageName::GetShortName(Package)));
	}
	if (!Found)
	{
		return;
	}
	Venue = *Found;
	bHasVenue = true;
	bTrainingMode = false;
	ArenaHalfExtent = Venue.RingHalf;

	// The campaign's match if it is due here; otherwise an exhibition of this venue's first series.
	const FSCSeries* Current = LeagueSys ? LeagueSys->GetCurrentSeries() : nullptr;
	if (Current && Current->Venue == Venue.Id)
	{
		Series = *Current;
		bStorySeries = true;
	}
	else if (const FSCSeries* First = League.FindFirstSeriesAt(Venue.Id))
	{
		Series = *First;
		bStorySeries = false;
	}
	else
	{
		return;
	}
	bHasSeries = true;
	for (const FName& Id : Series.Opponents)
	{
		FSCMatchRecord Record;
		Record.Opponent = Id;
		Records.Add(Record);
	}
	for (ASCArenaHazard* Hazard : Hazards)
	{
		if (Hazard)
		{
			Hazard->SetVenueScale(Venue.HazardScale);
			Hazard->SetHazardEnabled(false);
		}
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
	if (bTrainingMode && PracticeWeapon != ESCWeaponArchetype::None)
	{
		if (USCBotPartDefinition* Weapon = FirstPart(ESCPartSlot::Weapon, PracticeWeapon))
		{
			Bot.Loadout.Parts.Add(ESCPartSlot::Weapon, Weapon);
		}
	}
	return Bot;
}

FSCWorkshopBot ASCArenaGameMode::MakeTrainingDummy() const
{
	FSCWorkshopBot Bot;
	Bot.Nickname = !OpponentName.IsEmpty() ? OpponentName
		: (bTrainingMode ? LOCTEXT("Dummy", "Training Dummy") : LOCTEXT("Scrapper", "Yard Scrapper"));
	Bot.Cosmetics.Paint = OpponentPaint;
	Bot.Cosmetics.Trim = FLinearColor(0.15f, 0.15f, 0.16f);
	TArray<FName> Names = OpponentParts;
	if (Names.Num() == 0)
	{
		Names = { TEXT("BP_Chassis_SalvageTank"), TEXT("BP_Drive_MowerTreads"), TEXT("BP_Weapon_DoorHammer"),
			TEXT("BP_Armor_SteelPlate"), TEXT("BP_Power_DrillPack"), TEXT("BP_Controller_ClubBoard") };
	}
	for (const FName& Name : Names)
	{
		if (USCBotPartDefinition* Part = FindPart(Name))
		{
			Bot.Loadout.Parts.Add(Part->Slot, Part);
		}
	}
	Bot.Board = FSCCircuitSimulator::MakeStarterBoard();
	return Bot;
}

FSCWorkshopBot ASCArenaGameMode::MakeLeagueBot(const FSCOpponent& Foe) const
{
	FSCWorkshopBot Bot;
	Bot.Nickname = Foe.BotName;
	if (const FSCTeam* Team = League.FindTeam(Foe.Team))
	{
		Bot.Cosmetics.Paint = Team->Paint;
		Bot.Cosmetics.Trim = Team->Trim;
	}
	for (const TPair<ESCPartSlot, FName>& Pair : Foe.Parts)
	{
		USCBotPartDefinition* Part = FindPart(Pair.Value);
		if (!Part)
		{
			UE_LOG(LogSCArena, Warning, TEXT("%s: no part %s; using the first %s in the catalog."),
				*Foe.Id.ToString(), *Pair.Value.ToString(), *StaticEnum<ESCPartSlot>()->GetNameStringByValue(static_cast<int64>(Pair.Key)));
			Part = FirstPart(Pair.Key);
		}
		if (Part)
		{
			Bot.Loadout.Parts.Add(Pair.Key, Part);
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
	// The league bot is set up when its match begins; training gets the dummy now.
	OpponentBot->SetupBot(MakeTrainingDummy(), IsFullMoveset());
	OpponentBot->bInfiniteHealth = bTrainingMode;
	OpponentBot->OnKnockedOut.AddUObject(this, &ASCArenaGameMode::OnBotKnockedOut);
	OpponentBot->OnDamageDealt.AddUObject(this, &ASCArenaGameMode::OnDamageDealt);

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
		PlayerBot->OnDamageDealt.AddUObject(this, &ASCArenaGameMode::OnDamageDealt);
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

APlayerController* ASCArenaGameMode::GetPlayerController() const
{
	return PlayerBot ? Cast<APlayerController>(PlayerBot->GetController()) : nullptr;
}

void ASCArenaGameMode::BeginFirstPhase()
{
	// StartPlay and the player's arrival can come in either order: start once both bots exist.
	if (bStarted || !PlayerBot || !OpponentBot || !HasActorBegunPlay())
	{
		return;
	}
	bStarted = true;

	if (!bTrainingMode && bHasVenue)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Broadcast = GetWorld()->SpawnActor<ASCBroadcastCamera>(ASCBroadcastCamera::StaticClass(), FTransform(ArenaCenter + FVector(0.f, 0.f, 600.f)), Params);
		if (Broadcast)
		{
			Broadcast->SetArena(ArenaCenter, ArenaHalfExtent);
			Broadcast->SetSubjects(PlayerBot, OpponentBot);
		}
	}

	if (bTrainingMode || !bHasSeries)
	{
		StartTraining();
	}
	else
	{
		BeginMatch(0);
	}
}

// Phases -----------------------------------------------------------------------

void ASCArenaGameMode::SetPhase(ESCMatchPhase InPhase)
{
	Phase = InPhase;
	PhaseTime = 0.f;
}

void ASCArenaGameMode::ShowBanner(const FText& Text, float Seconds)
{
	BannerText = Text;
	BannerTime = Seconds;
}

void ASCArenaGameMode::StartTraining()
{
	SetPhase(ESCMatchPhase::Training);
	bTrainingRoundOver = false;
	ResetTimer = 0.f;
	TimeLeft = RoundSeconds;
	ShowBanner(bTrainingMode ? LOCTEXT("Training", "TRAINING") : LOCTEXT("Fight", "FIGHT!"), SCMatch::BannerSeconds);
	PlayerBot->SetInputLocked(false);
	OpponentBot->SetInputLocked(false);
	PlayerBot->StartMatch();
	OpponentBot->StartMatch();
	SetHazards(true);
}

const FSCOpponent* ASCArenaGameMode::GetCurrentOpponent() const
{
	return bHasSeries && Series.Opponents.IsValidIndex(MatchIndex) ? League.FindOpponent(Series.Opponents[MatchIndex]) : nullptr;
}

void ASCArenaGameMode::BeginMatch(int32 Index)
{
	MatchIndex = Index;
	const FSCOpponent* Foe = GetCurrentOpponent();
	if (!Foe || !PlayerBot || !OpponentBot)
	{
		StartTraining();
		return;
	}

	// The opponent: team paint, its parts, its school's fighting style.
	OpponentBot->SetDamageBoost(Foe->Boost);
	OpponentBot->SetupBot(MakeLeagueBot(*Foe), IsFullMoveset());
	OpponentBot->bInfiniteHealth = false;
	OpponentBot->ResetForRound(OpponentStart.GetLocation(), OpponentStart.Rotator());
	if (OpponentAI)
	{
		OpponentAI->Behavior = ESCDummyBehavior::CPU;
		OpponentAI->Difficulty = Foe->Difficulty;
		OpponentAI->SetStyle(Foe->Style);
	}

	// The player, with whatever the last match and the pit stop left them.
	PlayerBot->SetupBot(MakePlayerBot(), IsFullMoveset());
	PlayerBot->ResetForRound(PlayerStart.GetLocation(), PlayerStart.Rotator());
	if (bCarryDamage)
	{
		PlayerBot->RestoreDamage(CarriedDamage);
	}

	PlayerBot->SetInputLocked(true);
	OpponentBot->SetInputLocked(true);
	SetHazards(false);
	for (ASCArenaHazard* Hazard : Hazards)
	{
		if (Hazard)
		{
			Hazard->ResetCycle();
		}
	}
	Judges.Reset();
	ReplayBuffer.Reset();
	bHasDecision = false;
	bPlayerWon = false;
	bDraw = false;
	ResultHow = FText::GetEmpty();
	TimeLeft = RoundSeconds;
	BannerTime = 0.f;

	SetPhase(ESCMatchPhase::Entrance);
	EntranceSubject = 0;
	ViewBroadcast(0, static_cast<uint8>(ESCBroadcastShot::Entrance), false);
	Cheer(0.6f);
}

void ASCArenaGameMode::TickEntrance(float RealDt)
{
	if (PhaseTime < SCMatch::EntranceSeconds)
	{
		return;
	}
	if (EntranceSubject == 0)
	{
		EntranceSubject = 1;
		PhaseTime = 0.f;
		ViewBroadcast(1, static_cast<uint8>(ESCBroadcastShot::Entrance), false);
		Cheer(0.8f);
		return;
	}
	SetPhase(ESCMatchPhase::Countdown);
	ViewBroadcast(-1, static_cast<uint8>(ESCBroadcastShot::Wide), false);
}

int32 ASCArenaGameMode::GetCountdown() const
{
	if (Phase != ESCMatchPhase::Countdown)
	{
		return 0;
	}
	return FMath::Clamp(FMath::CeilToInt(SCMatch::CountdownSeconds - PhaseTime), 0, 3);
}

void ASCArenaGameMode::StartFight()
{
	SetPhase(ESCMatchPhase::Fight);
	TimeLeft = RoundSeconds;
	ShowBanner(LOCTEXT("Fight", "FIGHT!"), 1.2f);
	PlayerBot->SetInputLocked(false);
	OpponentBot->SetInputLocked(false);
	PlayerBot->StartMatch();
	OpponentBot->StartMatch();
	SetHazards(true);
	Cheer(1.f);
	if (bBroadcastView)
	{
		ViewBroadcast(-1, static_cast<uint8>(ESCBroadcastShot::Tracking), true);
	}
	else
	{
		ViewBot();
	}
}

FSCJudgeSample ASCArenaGameMode::SampleFor(const ASCBotPawn* Bot) const
{
	FSCJudgeSample S;
	if (!Bot || !Bot->GetOpponent())
	{
		return S;
	}
	const ESCCombatPhase P = Bot->GetCombat().GetPhase();
	S.bAttacking = P == ESCCombatPhase::Startup || P == ESCCombatPhase::Active || P == ESCCombatPhase::Recovery;
	const FVector ToOther = (Bot->GetOpponent()->GetActorLocation() - Bot->GetActorLocation()).GetSafeNormal2D();
	S.bAdvancing = FVector::DotProduct(Bot->GetPlanarVelocity(), ToOther) > SCMatch::AdvanceSpeed;
	S.EdgeMetres = Bot->GetEdgeDistance();
	return S;
}

void ASCArenaGameMode::TickFight(float Dt)
{
	if (!PlayerBot || !OpponentBot)
	{
		return;
	}
	Judges.Tick(Dt, SampleFor(PlayerBot), SampleFor(OpponentBot));

	ReplayBuffer.Record(GetWorld()->GetTimeSeconds(), PlayerBot->CapturePose(), OpponentBot->CapturePose());

	TimeLeft = FMath::Max(0.f, TimeLeft - Dt);
	if (TimeLeft > 0.f)
	{
		return;
	}
	Decision = Judges.Decide();
	bHasDecision = true;
	ASCBotPawn* Winner = Decision.Winner == 0 ? PlayerBot.Get() : (Decision.Winner == 1 ? OpponentBot.Get() : nullptr);
	EndFight(Winner, Decision.Describe(), true);
}

void ASCArenaGameMode::OnBotKnockedOut(ASCBotPawn* Bot, bool bRingOut)
{
	if (Phase == ESCMatchPhase::Training)
	{
		if (!bTrainingRoundOver)
		{
			bTrainingRoundOver = true;
			ResetTimer = SCMatch::TrainingResetDelay;
			ShowBanner(bRingOut ? LOCTEXT("RingOut", "RING OUT") : LOCTEXT("KO", "KNOCKOUT"), ResetTimer);
		}
		return;
	}
	if (Phase != ESCMatchPhase::Fight)
	{
		return;
	}
	ASCBotPawn* Winner = Bot == PlayerBot ? OpponentBot.Get() : PlayerBot.Get();
	EndFight(Winner, bRingOut ? LOCTEXT("RingOut", "RING OUT") : LOCTEXT("KO", "KNOCKOUT"), false);
}

void ASCArenaGameMode::OnDamageDealt(ASCBotPawn* Attacker, float Amount)
{
	if (Phase != ESCMatchPhase::Fight)
	{
		return;
	}
	Judges.AddDamage(Attacker == PlayerBot ? 0 : 1, Amount);
	Cheer(FMath::Clamp(Amount / 20.f, 0.1f, 1.f));
	if (Amount >= 15.f && Broadcast && bBroadcastView)
	{
		Broadcast->Punch();
	}
}

void ASCArenaGameMode::EndFight(ASCBotPawn* Winner, const FText& How, bool bByDecision)
{
	bPlayerWon = Winner && Winner == PlayerBot;
	bDraw = Winner == nullptr;
	ResultHow = How;
	if (Records.IsValidIndex(MatchIndex))
	{
		Records[MatchIndex].bPlayed = true;
		Records[MatchIndex].bWon = bPlayerWon;
		Records[MatchIndex].How = How;
	}
	PlayerBot->SetInputLocked(true);
	OpponentBot->SetInputLocked(true);
	SetHazards(false);
	Cheer(1.f);
	ShowBanner(How, SCMatch::FinishSeconds + 0.5f);

	if (bByDecision)
	{
		ShowResult();
		return;
	}
	// The knockout plays out in slow motion, then the replay.
	SetPhase(ESCMatchPhase::Finish);
	SetSlowMotion(SCMatch::FinishDilation);
	if (Broadcast)
	{
		ViewBroadcast(-1, static_cast<uint8>(ESCBroadcastShot::LowCorner), false);
		Broadcast->Punch();
	}
}

void ASCArenaGameMode::StartReplay()
{
	SetSlowMotion(1.f);
	if (ReplayBuffer.GetDuration() < 1.f)
	{
		ShowResult();
		return;
	}
	SetPhase(ESCMatchPhase::Replay);
	ReplayStart = FMath::Max(ReplayBuffer.GetStartTime(), ReplayBuffer.GetEndTime() - SCMatch::ReplaySeconds);
	ReplayClock = ReplayStart;
	PlayerBot->SetReplayMode(true);
	OpponentBot->SetReplayMode(true);
	ViewBroadcast(-1, static_cast<uint8>(ESCBroadcastShot::Orbit), false);
}

void ASCArenaGameMode::TickReplay(float RealDt)
{
	ReplayClock += RealDt * SCMatch::ReplaySpeed;
	const FSCReplayFrame Frame = ReplayBuffer.Sample(ReplayClock);
	PlayerBot->ApplyPose(Frame.Bots[0]);
	OpponentBot->ApplyPose(Frame.Bots[1]);
	if (ReplayClock >= ReplayBuffer.GetEndTime())
	{
		StopReplay();
		ShowResult();
	}
}

void ASCArenaGameMode::StopReplay()
{
	// Leave the bots where the fight left them.
	const FSCReplayFrame Last = ReplayBuffer.Sample(ReplayBuffer.GetEndTime());
	PlayerBot->ApplyPose(Last.Bots[0]);
	OpponentBot->ApplyPose(Last.Bots[1]);
	PlayerBot->SetReplayMode(false);
	OpponentBot->SetReplayMode(false);
}

float ASCArenaGameMode::GetReplayProgress() const
{
	const float Length = ReplayBuffer.GetEndTime() - ReplayStart;
	return Phase == ESCMatchPhase::Replay && Length > 0.f ? FMath::Clamp((ReplayClock - ReplayStart) / Length, 0.f, 1.f) : 0.f;
}

void ASCArenaGameMode::ShowResult()
{
	SetSlowMotion(1.f);
	SetPhase(ESCMatchPhase::Result);
	BannerTime = 0.f;
	ViewBroadcast(bPlayerWon ? 0 : 1, static_cast<uint8>(ESCBroadcastShot::Orbit), false);
}

void ASCArenaGameMode::StartPitStop()
{
	SetPhase(ESCMatchPhase::PitStop);
	const int32 Seed = static_cast<int32>(GetTypeHash(Series.Beat)) + MatchIndex * 31;
	PitStop.Start(PlayerBot->GetDamage(), Series.PitStopSeconds, Seed);
	PitSelection = 0;
	PitMessage = PitStop.GetTasks().Num() == 0
		? LOCTEXT("NoRepairs", "Not a scratch. Catch your breath.")
		: LOCTEXT("PitIntro", "Pick a job. Light jobs are quick patches; a disabled part needs a diagnosis first.");
	bPitMessageGood = true;
	ViewBroadcast(0, static_cast<uint8>(ESCBroadcastShot::Entrance), false);
}

void ASCArenaGameMode::FinishPitStop()
{
	CarriedDamage = PlayerBot->GetDamage();
	PitStop.ApplyTo(CarriedDamage);
	bCarryDamage = true;
	BeginMatch(MatchIndex + 1);
}

void ASCArenaGameMode::FinishSeries(bool bComplete)
{
	SetPhase(ESCMatchPhase::SeriesOver);
	bSeriesComplete = bComplete;
	if (bComplete && bStorySeries)
	{
		if (USCCampaignSubsystem* Campaign = GetGameInstance() ? GetGameInstance()->GetSubsystem<USCCampaignSubsystem>() : nullptr)
		{
			Campaign->CompleteCurrentBeat();
		}
	}
	Cheer(bComplete ? 1.f : 0.3f);
	ViewBroadcast(0, static_cast<uint8>(ESCBroadcastShot::Orbit), false);
}

void ASCArenaGameMode::ReturnToGarage()
{
	SetSlowMotion(1.f);
	UGameplayStatics::OpenLevel(this, FName(*GarageMap));
}

// Input --------------------------------------------------------------------------

bool ASCArenaGameMode::HandleMatchInput(ESCMatchInput Input)
{
	switch (Phase)
	{
	case ESCMatchPhase::Entrance:
		if (Input == ESCMatchInput::Confirm || Input == ESCMatchInput::Back)
		{
			// Skip this bot's entrance (Dash skips both).
			PhaseTime = SCMatch::EntranceSeconds;
			if (Input == ESCMatchInput::Back)
			{
				EntranceSubject = 1;
			}
		}
		return true;

	case ESCMatchPhase::Countdown:
	case ESCMatchPhase::Finish:
		return true;

	case ESCMatchPhase::Replay:
		if (Input == ESCMatchInput::Confirm || Input == ESCMatchInput::Back)
		{
			StopReplay();
			ShowResult();
		}
		return true;

	case ESCMatchPhase::Result:
		if (PhaseTime < 0.6f)
		{
			return true; // Don't let a mashed attack button skip the result.
		}
		if (bPlayerWon)
		{
			if (Input == ESCMatchInput::Confirm)
			{
				if (Series.Opponents.IsValidIndex(MatchIndex + 1))
				{
					StartPitStop();
				}
				else
				{
					FinishSeries(true);
				}
			}
		}
		else if (Input == ESCMatchInput::Confirm)
		{
			if (Series.bCompleteOnLoss)
			{
				FinishSeries(true);
			}
			else
			{
				// Same match again, repaired as the bot came into it.
				BeginMatch(MatchIndex);
			}
		}
		else if (Input == ESCMatchInput::Back)
		{
			ReturnToGarage();
		}
		return true;

	case ESCMatchPhase::PitStop:
		HandlePitInput(Input);
		return true;

	case ESCMatchPhase::SeriesOver:
		if (PhaseTime > 0.6f && (Input == ESCMatchInput::Confirm || Input == ESCMatchInput::Back))
		{
			ReturnToGarage();
		}
		return true;

	default:
		return false;
	}
}

void ASCArenaGameMode::HandlePitInput(ESCMatchInput Input)
{
	const TArray<FSCRepairTask>& Tasks = PitStop.GetTasks();
	if (Input == ESCMatchInput::Back)
	{
		PitStop.Finish();
		return;
	}
	if (Tasks.Num() == 0)
	{
		if (Input == ESCMatchInput::Confirm)
		{
			PitStop.Finish();
		}
		return;
	}
	if (Input == ESCMatchInput::Up || Input == ESCMatchInput::Down)
	{
		const int32 Step = Input == ESCMatchInput::Up ? -1 : 1;
		PitSelection = (PitSelection + Step + Tasks.Num()) % Tasks.Num();
		return;
	}
	if (!Tasks.IsValidIndex(PitSelection) || PitStop.GetWorkingTask() != INDEX_NONE)
	{
		return;
	}
	const FSCRepairTask& Task = Tasks[PitSelection];
	if (Task.bDone)
	{
		return;
	}
	if (Task.Depth == ESCRepairDepth::Heavy && !Task.bDiagnosed)
	{
		const int32 Fix = Input == ESCMatchInput::Confirm ? 0 : (Input == ESCMatchInput::OptionA ? 1 : 2);
		if (Task.WrongTries.Contains(Fix))
		{
			return;
		}
		const FText Lesson = Task.Fault.Lesson;
		if (PitStop.ChooseFix(PitSelection, Fix))
		{
			PitMessage = Lesson;
			bPitMessageGood = true;
		}
		else
		{
			PitMessage = FText::Format(LOCTEXT("WrongFix", "That wasn't it. -{0} seconds. Read the symptom again."),
				FText::AsNumber(FMath::RoundToInt(FSCPitStop::WrongFixPenalty)));
			bPitMessageGood = false;
		}
		return;
	}
	if (Input == ESCMatchInput::Confirm)
	{
		PitStop.StartWork(PitSelection);
	}
}

void ASCArenaGameMode::ToggleBroadcastCamera()
{
	if (bTrainingMode || !Broadcast)
	{
		return;
	}
	bBroadcastView = !bBroadcastView;
	if (Phase == ESCMatchPhase::Fight)
	{
		if (bBroadcastView)
		{
			ViewBroadcast(-1, static_cast<uint8>(ESCBroadcastShot::Tracking), true);
		}
		else
		{
			ViewBot();
		}
	}
	ShowBanner(bBroadcastView ? LOCTEXT("BroadcastOn", "BROADCAST CAMERA") : LOCTEXT("BroadcastOff", "BOT CAMERA"), 1.f);
}

void ASCArenaGameMode::ViewBot()
{
	if (APlayerController* PC = GetPlayerController())
	{
		PC->SetViewTargetWithBlend(PlayerBot, 0.35f, VTBlend_Cubic);
	}
}

void ASCArenaGameMode::ViewBroadcast(int32 Focus, uint8 Shot, bool bAuto)
{
	if (!Broadcast)
	{
		return;
	}
	Broadcast->SetFocus(Focus);
	Broadcast->Cut(static_cast<ESCBroadcastShot>(Shot), bAuto);
	if (APlayerController* PC = GetPlayerController())
	{
		if (PC->GetViewTarget() != Broadcast)
		{
			PC->SetViewTargetWithBlend(Broadcast, 0.f);
		}
	}
}

// World --------------------------------------------------------------------------

void ASCArenaGameMode::SetHazards(bool bOn)
{
	for (ASCArenaHazard* Hazard : Hazards)
	{
		if (Hazard)
		{
			Hazard->SetHazardEnabled(bOn);
		}
	}
}

void ASCArenaGameMode::Cheer(float Amount)
{
	for (ASCCrowd* Crowd : Crowds)
	{
		if (Crowd)
		{
			Crowd->Cheer(Amount);
		}
	}
}

void ASCArenaGameMode::SetSlowMotion(float Dilation)
{
	UGameplayStatics::SetGlobalTimeDilation(this, Dilation);
}

void ASCArenaGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Menus, entrances and replays run on real time, so slow motion doesn't slow them.
	const float RealDt = GetWorld()->DeltaRealTimeSeconds;
	PhaseTime += RealDt;
	BannerTime = FMath::Max(0.f, BannerTime - RealDt);

	switch (Phase)
	{
	case ESCMatchPhase::Training:
		if (bTrainingRoundOver)
		{
			ResetTimer -= DeltaSeconds;
			if (ResetTimer <= 0.f)
			{
				ResetRound();
			}
		}
		break;

	case ESCMatchPhase::Entrance:
		TickEntrance(RealDt);
		break;

	case ESCMatchPhase::Countdown:
		if (PhaseTime >= SCMatch::CountdownSeconds)
		{
			StartFight();
		}
		break;

	case ESCMatchPhase::Fight:
		TickFight(DeltaSeconds);
		break;

	case ESCMatchPhase::Finish:
		if (PhaseTime >= SCMatch::FinishSeconds)
		{
			StartReplay();
		}
		break;

	case ESCMatchPhase::Replay:
		TickReplay(RealDt);
		break;

	case ESCMatchPhase::PitStop:
		if (!PitStop.Tick(RealDt))
		{
			FinishPitStop();
		}
		break;

	default:
		break;
	}
}

FText ASCArenaGameMode::GetBanner() const
{
	return BannerTime > 0.f ? BannerText : FText::GetEmpty();
}

FText ASCArenaGameMode::GetPrompt() const
{
	switch (Phase)
	{
	case ESCMatchPhase::Entrance:
		return LOCTEXT("PromptEntrance", "Light: skip    Dash: skip both");
	case ESCMatchPhase::Fight:
		return Broadcast ? LOCTEXT("PromptFight", "V / L3: broadcast camera") : FText::GetEmpty();
	case ESCMatchPhase::Replay:
		return LOCTEXT("PromptReplay", "Light: skip replay");
	case ESCMatchPhase::Result:
		if (bPlayerWon)
		{
			return Series.Opponents.IsValidIndex(MatchIndex + 1)
				? LOCTEXT("PromptPit", "Light: to the Arena Workshop")
				: LOCTEXT("PromptSeries", "Light: continue");
		}
		return Series.bCompleteOnLoss
			? LOCTEXT("PromptLossContinue", "Light: continue")
			: LOCTEXT("PromptRetry", "Light: rematch    Dash: back to the garage");
	case ESCMatchPhase::PitStop:
		return LOCTEXT("PromptPitStop", "Up/Down: pick a job    Light: start / fix 1    Heavy: fix 2    Special: fix 3    Dash: done");
	case ESCMatchPhase::SeriesOver:
		return LOCTEXT("PromptHome", "Light: back to the garage");
	default:
		return FText::GetEmpty();
	}
}

// Training Mode ----------------------------------------------------------------

void ASCArenaGameMode::ResetRound()
{
	if (Phase != ESCMatchPhase::Training)
	{
		return;
	}
	if (PlayerBot)
	{
		PlayerBot->SetupBot(MakePlayerBot(), IsFullMoveset());
		PlayerBot->ResetForRound(PlayerStart.GetLocation(), PlayerStart.Rotator());
	}
	if (OpponentBot)
	{
		OpponentBot->SetupBot(MakeTrainingDummy(), IsFullMoveset());
		OpponentBot->ResetForRound(OpponentStart.GetLocation(), OpponentStart.Rotator());
		OpponentBot->bInfiniteHealth = bTrainingMode;
	}
	StartTraining();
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
	ShowBanner(FText::Format(LOCTEXT("DummyIs", "DUMMY: {0}"), ASCBotAIController::BehaviorLabel(TrainingBehavior)), 1.2f);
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
	ResetRound();
	ShowBanner(PracticeWeapon == ESCWeaponArchetype::None
		? LOCTEXT("OwnWeapon", "YOUR OWN WEAPON")
		: FText::Format(LOCTEXT("Practice", "PRACTICE: {0}"), FSCMovesets::For(PracticeWeapon).Name), 1.2f);
}

void ASCArenaGameMode::ToggleFullMoveset()
{
	if (!bTrainingMode)
	{
		return;
	}
	FullMovesetOverride = !IsFullMoveset();
	ResetRound();
	ShowBanner(*FullMovesetOverride ? LOCTEXT("Full", "FULL MOVESET") : LOCTEXT("Simple", "SCHOOL LEAGUE MOVESET"), 1.2f);
}

bool ASCArenaGameMode::IsFullMoveset() const
{
	if (FullMovesetOverride.IsSet())
	{
		return *FullMovesetOverride;
	}
	// The Neon pits use the full moveset; the School League starts simplified.
	if (bHasVenue)
	{
		return Venue.League == ESCLeague::Neon;
	}
	const USCWorkshopSubsystem* Workshop = GetGameInstance() ? GetGameInstance()->GetSubsystem<USCWorkshopSubsystem>() : nullptr;
	return Workshop ? Workshop->IsNightTrack() : true;
}

#undef LOCTEXT_NAMESPACE
