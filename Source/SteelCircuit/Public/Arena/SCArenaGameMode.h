#pragma once

#include "Arena/SCBotAIController.h"
#include "Bots/SCBotTypes.h"
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Misc/Optional.h"
#include "Workshop/SCWorkshopTypes.h"
#include "SCArenaGameMode.generated.h"

class ASCBotPawn;
class USCBotPartDefinition;

/**
 * A bot fight: the player's workshop bot against an AI bot in a square ring (GDD section 11:
 * single three-minute round, knockout or ring-out wins, judges' decision on time).
 * With bTrainingMode on it is the Training Mode: no clock, an unkillable dummy, frame data,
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

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arena")
	bool bTrainingMode = true;

	/** Half the ring's side, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arena")
	float ArenaHalfExtent = 650.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arena")
	float RoundSeconds = 180.f;

	/** Part asset names for the AI bot. Empty: a salvage-yard hammer bot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Opponent")
	TArray<FName> OpponentParts;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Opponent")
	FText OpponentName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Opponent")
	FLinearColor OpponentPaint = FLinearColor(0.55f, 0.08f, 0.06f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Opponent", meta = (ClampMin = 0, ClampMax = 1))
	float OpponentDifficulty = 0.45f;

	// Training Mode ----------------------------------------------------------

	void ToggleTrainingOverlay() { bOverlay = !bOverlay; }
	bool IsTrainingOverlayOn() const { return bTrainingMode && bOverlay; }

	void CycleDummyBehavior();
	ESCDummyBehavior GetDummyBehavior() const;

	/** Both bots back to their marks, fully repaired. */
	void ResetRound();

	/** Swaps the player's weapon through all six archetypes, then back to their own. */
	void CyclePracticeWeapon();
	ESCWeaponArchetype GetPracticeWeapon() const { return PracticeWeapon; }

	/** School League simplified moveset or the full one. */
	void ToggleFullMoveset();
	bool IsFullMoveset() const;

	// Match state --------------------------------------------------------------

	ASCBotPawn* GetPlayerBot() const { return PlayerBot; }
	ASCBotPawn* GetOpponentBot() const { return OpponentBot; }
	float GetTimeLeft() const { return TimeLeft; }
	/** Centre-screen message: FIGHT, KO, RING OUT, the decision. Empty when nothing to say. */
	FText GetBanner() const;

private:
	void FindArena();
	void SpawnOpponent();
	void SpawnPlayerBot(APlayerController* Player);
	void LinkBots();
	void StartRound();
	void EndRound(ASCBotPawn* Winner, const FText& How);
	void OnBotKnockedOut(ASCBotPawn* Bot, bool bRingOut);

	FSCWorkshopBot MakePlayerBot() const;
	FSCWorkshopBot MakeOpponentBot() const;
	USCBotPartDefinition* FindPart(FName AssetName) const;
	USCBotPartDefinition* FirstPart(ESCPartSlot Slot, ESCWeaponArchetype Weapon = ESCWeaponArchetype::None) const;
	TArray<USCBotPartDefinition*> GetCatalog() const;

	UPROPERTY()
	TObjectPtr<ASCBotPawn> PlayerBot;

	UPROPERTY()
	TObjectPtr<ASCBotPawn> OpponentBot;

	UPROPERTY()
	TObjectPtr<ASCBotAIController> OpponentAI;

	FVector ArenaCenter = FVector::ZeroVector;
	FTransform PlayerStart;
	FTransform OpponentStart;
	bool bArenaFound = false;

	bool bOverlay = true;
	ESCDummyBehavior TrainingBehavior = ESCDummyBehavior::Stand;
	ESCWeaponArchetype PracticeWeapon = ESCWeaponArchetype::None;
	TOptional<bool> FullMovesetOverride;

	float TimeLeft = 0.f;
	bool bRoundOver = false;
	float ResetTimer = 0.f;
	FText BannerText;
	float BannerTime = 0.f;
};
