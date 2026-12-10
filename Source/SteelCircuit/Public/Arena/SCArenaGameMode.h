#pragma once

#include "Arena/SCBotAIController.h"
#include "Arena/SCJudges.h"
#include "Arena/SCPitStop.h"
#include "Arena/SCReplay.h"
#include "Bots/SCBotTypes.h"
#include "Combat/SCDamageModel.h"
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "League/SCLeagueData.h"
#include "Misc/Optional.h"
#include "Workshop/SCWorkshopTypes.h"
#include "SCArenaGameMode.generated.h"

class ASCArenaHazard;
class ASCBotPawn;
class ASCBroadcastCamera;
class ASCCrowd;
class USCBotPartDefinition;

/** Where a match is up to. */
enum class ESCMatchPhase : uint8
{
	/** Waiting for both bots. */
	Setup,
	/** The Warehouse: no clock, an unkillable dummy. */
	Training,
	/** Each bot's entrance, skippable. */
	Entrance,
	/** 3, 2, 1, FIGHT. */
	Countdown,
	Fight,
	/** The knockout, in slow motion. */
	Finish,
	/** Automatic slow-motion replay of the last seconds. */
	Replay,
	/** Winner, and the judges' cards on a decision. Waits for the player. */
	Result,
	/** The Arena Workshop between matches. */
	PitStop,
	/** Every match of the series is done. Waits for the player, then back to the garage. */
	SeriesOver
};

/** Buttons the match uses outside the fight (menus, skipping). The bot routes them here first. */
enum class ESCMatchInput : uint8
{
	/** Light attack: confirm, skip, start a repair, pick fix 1. */
	Confirm,
	/** Heavy attack: pick fix 2. */
	OptionA,
	/** Special: pick fix 3. */
	OptionB,
	/** Dash: leave the pit stop early, go back to the garage after a loss. */
	Back,
	Up,
	Down
};

/** How one match of a series ended, for the series board. */
struct FSCMatchRecord
{
	FName Opponent;
	bool bPlayed = false;
	bool bWon = false;
	FText How;
};

/**
 * A bot fight (GDD sections 11 and 12): the player's workshop bot against AI bots at a venue.
 *
 * In a league arena, the game mode plays the series of matches the campaign's current beat calls
 * for (Data/League/League.json): an entrance for each bot, a three-minute round, knockouts,
 * ring-outs and hazards, a slow-motion replay, the judges' decision on time, and the Arena
 * Workshop pit stop between matches, with damage carrying over. Winning the series completes the
 * beat. In an arena whose series isn't due yet, it plays that venue's first series as an exhibition.
 *
 * In the Warehouse (no venue) it is Training Mode: no clock, an unkillable dummy, frame data,
 * input display, dummy settings and a practice weapon rack.
 *
 * The level marks the ring with actors tagged SC_ArenaCenter, SC_PlayerStart and SC_OpponentStart.
 */
UCLASS()
class STEELCIRCUIT_API ASCArenaGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASCArenaGameMode();

	virtual void StartPlay() override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Training Mode when the level is not a league venue. A venue always turns it off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arena")
	bool bTrainingMode = true;

	/** Half the ring's side, cm. A venue's own size replaces it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arena")
	float ArenaHalfExtent = 650.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arena")
	float RoundSeconds = 180.f;

	/** Where the player goes when the series is over. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arena")
	FString GarageMap = TEXT("/Game/Maps/Garage");

	/** Training dummy parts (asset names). Empty: a salvage-yard hammer bot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Opponent")
	TArray<FName> OpponentParts;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Opponent")
	FText OpponentName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Opponent")
	FLinearColor OpponentPaint = FLinearColor(0.55f, 0.08f, 0.06f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Opponent", meta = (ClampMin = 0, ClampMax = 1))
	float OpponentDifficulty = 0.45f;

	// The match ----------------------------------------------------------------

	/** The bot routes menu and skip presses here first. True if the match used the press. */
	bool HandleMatchInput(ESCMatchInput Input);

	/** Fight view: the bot's own camera or the broadcast director. */
	void ToggleBroadcastCamera();
	bool IsBroadcastView() const { return bBroadcastView; }

	ESCMatchPhase GetPhase() const { return Phase; }
	float GetPhaseTime() const { return PhaseTime; }
	ASCBotPawn* GetPlayerBot() const { return PlayerBot; }
	ASCBotPawn* GetOpponentBot() const { return OpponentBot; }
	float GetTimeLeft() const { return TimeLeft; }
	/** Centre-screen message: FIGHT, KO, RING OUT. Empty when nothing to say. */
	FText GetBanner() const;

	const FSCVenue* GetVenue() const { return bHasVenue ? &Venue : nullptr; }
	const FSCSeries* GetSeries() const { return bHasSeries ? &Series : nullptr; }
	/** True when this series is the campaign's current beat, not an exhibition. */
	bool IsStorySeries() const { return bStorySeries; }
	int32 GetMatchIndex() const { return MatchIndex; }
	const TArray<FSCMatchRecord>& GetRecords() const { return Records; }
	const FSCOpponent* GetCurrentOpponent() const;
	const FSCTeam* FindTeam(FName Id) const { return League.FindTeam(Id); }
	const FSCOpponent* FindOpponent(FName Id) const { return League.FindOpponent(Id); }

	/** Which bot the entrance is showing: 0 the player, 1 the opponent. */
	int32 GetEntranceSubject() const { return EntranceSubject; }
	/** 3, 2, 1, then 0 for FIGHT. */
	int32 GetCountdown() const;
	/** Seconds into the replay and its length, for the HUD's scrub bar. */
	float GetReplayProgress() const;

	bool HasDecision() const { return bHasDecision; }
	const FSCJudgesDecision& GetDecision() const { return Decision; }
	const FSCJudges& GetJudges() const { return Judges; }
	bool DidPlayerWin() const { return bPlayerWon; }
	bool WasDraw() const { return bDraw; }
	FText GetResultHow() const { return ResultHow; }
	/** The series is won (or, for a scripted loss, finished). */
	bool IsSeriesComplete() const { return bSeriesComplete; }

	const FSCPitStop& GetPitStop() const { return PitStop; }
	int32 GetPitSelection() const { return PitSelection; }
	/** The last diagnosis result: the lesson after a right answer, a hint after a wrong one. */
	FText GetPitMessage() const { return PitMessage; }
	bool WasPitMessageGood() const { return bPitMessageGood; }

	/** What the player can press now, for the HUD's prompt line. */
	FText GetPrompt() const;

	// Training Mode ----------------------------------------------------------

	void ToggleTrainingOverlay() { bOverlay = !bOverlay; }
	bool IsTrainingOverlayOn() const { return bTrainingMode && bOverlay; }

	void CycleDummyBehavior();
	ESCDummyBehavior GetDummyBehavior() const;

	/** Training: both bots back to their marks, fully repaired. */
	void ResetRound();

	/** Swaps the player's weapon through all six archetypes, then back to their own. */
	void CyclePracticeWeapon();
	ESCWeaponArchetype GetPracticeWeapon() const { return PracticeWeapon; }

	/** School League simplified moveset or the full one. */
	void ToggleFullMoveset();
	bool IsFullMoveset() const;

private:
	// Setup
	void FindArena();
	void SetupLeague();
	void SpawnOpponent();
	void SpawnPlayerBot(APlayerController* Player);
	void LinkBots();
	void BeginFirstPhase();
	APlayerController* GetPlayerController() const;

	// Match flow
	void SetPhase(ESCMatchPhase InPhase);
	void BeginMatch(int32 Index);
	void StartTraining();
	void StartFight();
	void EndFight(ASCBotPawn* Winner, const FText& How, bool bByDecision);
	void StartReplay();
	void StopReplay();
	void ShowResult();
	void StartPitStop();
	void FinishPitStop();
	void FinishSeries(bool bComplete);
	void ReturnToGarage();
	void TickFight(float Dt);
	void TickEntrance(float RealDt);
	void TickReplay(float RealDt);
	void SetHazards(bool bOn);
	void Cheer(float Amount);
	void SetSlowMotion(float Dilation);
	void ViewBot();
	void ViewBroadcast(int32 Focus, uint8 Shot, bool bAuto);
	void OnBotKnockedOut(ASCBotPawn* Bot, bool bRingOut);
	void OnDamageDealt(ASCBotPawn* Attacker, float Amount);
	void HandlePitInput(ESCMatchInput Input);
	FSCJudgeSample SampleFor(const ASCBotPawn* Bot) const;
	void ShowBanner(const FText& Text, float Seconds);

	// Bots
	FSCWorkshopBot MakePlayerBot() const;
	FSCWorkshopBot MakeTrainingDummy() const;
	FSCWorkshopBot MakeLeagueBot(const FSCOpponent& Opponent) const;
	USCBotPartDefinition* FindPart(FName AssetName) const;
	USCBotPartDefinition* FirstPart(ESCPartSlot Slot, ESCWeaponArchetype Weapon = ESCWeaponArchetype::None) const;
	TArray<USCBotPartDefinition*> GetCatalog() const;

	UPROPERTY()
	TObjectPtr<ASCBotPawn> PlayerBot;

	UPROPERTY()
	TObjectPtr<ASCBotPawn> OpponentBot;

	UPROPERTY()
	TObjectPtr<ASCBotAIController> OpponentAI;

	UPROPERTY()
	TObjectPtr<ASCBroadcastCamera> Broadcast;

	UPROPERTY()
	TArray<TObjectPtr<ASCArenaHazard>> Hazards;

	UPROPERTY()
	TArray<TObjectPtr<ASCCrowd>> Crowds;

	FVector ArenaCenter = FVector::ZeroVector;
	FTransform PlayerStart;
	FTransform OpponentStart;
	bool bArenaFound = false;
	bool bStarted = false;

	// League
	FSCLeagueData League;
	FSCVenue Venue;
	FSCSeries Series;
	bool bHasVenue = false;
	bool bHasSeries = false;
	bool bStorySeries = false;
	int32 MatchIndex = INDEX_NONE;
	TArray<FSCMatchRecord> Records;
	/** The player's damage carried from one match of the series into the next. */
	FSCDamageModel CarriedDamage;
	bool bCarryDamage = false;
	bool bSeriesComplete = false;

	// Phase
	ESCMatchPhase Phase = ESCMatchPhase::Setup;
	float PhaseTime = 0.f;
	int32 EntranceSubject = 0;
	float TimeLeft = 0.f;
	bool bBroadcastView = false;

	// Result
	FSCJudges Judges;
	FSCJudgesDecision Decision;
	bool bHasDecision = false;
	bool bPlayerWon = false;
	bool bDraw = false;
	FText ResultHow;
	FSCReplayBuffer ReplayBuffer;
	float ReplayStart = 0.f;
	float ReplayClock = 0.f;

	// Pit stop
	FSCPitStop PitStop;
	int32 PitSelection = 0;
	FText PitMessage;
	bool bPitMessageGood = false;

	// Training
	bool bOverlay = true;
	ESCDummyBehavior TrainingBehavior = ESCDummyBehavior::Stand;
	ESCWeaponArchetype PracticeWeapon = ESCWeaponArchetype::None;
	TOptional<bool> FullMovesetOverride;
	bool bTrainingRoundOver = false;
	float ResetTimer = 0.f;

	FText BannerText;
	float BannerTime = 0.f;
};
