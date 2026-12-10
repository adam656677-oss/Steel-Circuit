#pragma once

#include "CoreMinimal.h"

/** What one bot was doing this tick, for the judges. */
struct STEELCIRCUIT_API FSCJudgeSample
{
	/** Winding up, swinging or recovering from an attack. */
	bool bAttacking = false;
	/** Driving toward the other bot. */
	bool bAdvancing = false;
	/** Metres to the ring edge. */
	float EdgeMetres = 0.f;
};

/** The three things the judges score (GDD section 11). */
enum class ESCJudgeCategory : uint8
{
	Damage,
	Aggression,
	Control,
	Count
};

/** One judge's card: points per category for each bot (they sum to 10 per category) and weighted totals. */
struct STEELCIRCUIT_API FSCJudgeCard
{
	FText Judge;
	int32 Points[2][static_cast<int32>(ESCJudgeCategory::Count)] = {};
	int32 Weights[static_cast<int32>(ESCJudgeCategory::Count)] = { 1, 1, 1 };
	int32 Total[2] = { 0, 0 };
	/** 0 or 1, or -1 when the card is even. */
	int32 Winner = INDEX_NONE;
};

struct STEELCIRCUIT_API FSCJudgesDecision
{
	FSCJudgeCard Cards[3];
	/** 0 or 1, or -1 for a draw. */
	int32 Winner = INDEX_NONE;
	/** All three cards agree. */
	bool bUnanimous = false;

	/** "Unanimous decision", "Split decision", "Majority decision" or "Draw". */
	FText Describe() const;
};

/**
 * The judges' decision when time runs out with both bots standing (GDD section 11): damage dealt,
 * aggression and arena control. The game mode feeds it every tick and every hit; three judges
 * weigh the categories differently, so a close fight can split. Pure, so it is unit-tested.
 */
class STEELCIRCUIT_API FSCJudges
{
public:
	void Reset();

	/** Bot Attacker (0 or 1) landed Amount of damage (after armor). */
	void AddDamage(int32 Attacker, float Amount);

	/** One tick of the fight. Advancing or attacking counts as aggression; holding the middle while the other bot is pinned near the edge counts as control. */
	void Tick(float Dt, const FSCJudgeSample& Bot0, const FSCJudgeSample& Bot1);

	/** Splits 10 points between two tallies in proportion (5-5 when both are zero). */
	static void SplitTen(float A, float B, int32& OutA, int32& OutB);

	FSCJudgesDecision Decide() const;

	float GetTally(int32 Bot, ESCJudgeCategory Category) const { return Tally[Bot][static_cast<int32>(Category)]; }

	/** Being this many metres further from the edge than the other bot counts as holding the ring. */
	static constexpr float ControlMarginMetres = 0.75f;

private:
	float Tally[2][static_cast<int32>(ESCJudgeCategory::Count)] = {};
};
