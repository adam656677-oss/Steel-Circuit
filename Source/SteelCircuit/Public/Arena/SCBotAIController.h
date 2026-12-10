#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Controller.h"
#include "League/SCLeagueData.h"
#include "Math/RandomStream.h"
#include "SCBotAIController.generated.h"

class ASCBotPawn;

/** What the Training Mode dummy does (GDD section 11: dummy settings). */
UENUM(BlueprintType)
enum class ESCDummyBehavior : uint8
{
	/** Stands still. */
	Stand,
	/** Holds block. */
	Block,
	/** Walks in and throws its light string. */
	Attack,
	/** Does something random every half second. */
	Random,
	/** Fights properly. */
	CPU
};

/**
 * Drives an opponent bot through the same control calls the player uses: no special powers,
 * it presses the same buttons on the same frames. Difficulty sets its reaction time and how
 * often it reads the right answer.
 */
UCLASS()
class STEELCIRCUIT_API ASCBotAIController : public AController
{
	GENERATED_BODY()

public:
	ASCBotAIController();

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI")
	ESCDummyBehavior Behavior = ESCDummyBehavior::CPU;

	/** 0 to 1: reaction speed, block and punish accuracy. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI", meta = (ClampMin = 0, ClampMax = 1))
	float Difficulty = 0.5f;

	static FText BehaviorLabel(ESCDummyBehavior InBehavior);

	/** How this pilot fights: the team's personality. */
	void SetStyle(ESCAIStyle InStyle);
	ESCAIStyle GetStyle() const { return Style; }

private:
	void ThinkCPU(ASCBotPawn* Bot, ASCBotPawn* Foe, float Dt);
	void ThinkAttack(ASCBotPawn* Bot, ASCBotPawn* Foe);
	void ThinkRandom(ASCBotPawn* Bot, ASCBotPawn* Foe, float Dt);
	/** Steers toward a hull gap of Range metres, stepping in from the edge. */
	void Approach(ASCBotPawn* Bot, ASCBotPawn* Foe, float Range);

	ESCAIStyle Style = ESCAIStyle::Balanced;
	FSCAIStyleTuning Tuning;
	float CircleTimer = 0.f;
	FRandomStream Random;
	float Timer = 0.f;
	/** Seconds until the AI notices what the foe is doing. */
	float ReactionDelay = 0.f;
	/** The foe was attacking last think: lets the AI react once per attack. */
	bool bSawAttack = false;
	bool bBlocking = false;
	float BlockTimer = 0.f;
	int32 StringCount = 0;
};
