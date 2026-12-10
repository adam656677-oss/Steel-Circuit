#include "Arena/SCJudges.h"

#define LOCTEXT_NAMESPACE "SCJudges"

namespace
{
	constexpr int32 NumCategories = static_cast<int32>(ESCJudgeCategory::Count);

	// Damage, aggression, control. Every judge counts damage most; they differ on the rest.
	const int32 JudgeWeights[3][NumCategories] = { { 3, 1, 2 }, { 3, 2, 1 }, { 2, 2, 2 } };

	FText JudgeName(int32 Index)
	{
		switch (Index)
		{
		case 0: return LOCTEXT("Judge0", "Judge Abernathy, retired NASA engineer");
		case 1: return LOCTEXT("Judge1", "Judge Breaux, builder for 30 years");
		default: return LOCTEXT("Judge2", "Judge Lindqvist, head referee");
		}
	}
}

void FSCJudges::Reset()
{
	FMemory::Memzero(Tally);
}

void FSCJudges::AddDamage(int32 Attacker, float Amount)
{
	if ((Attacker == 0 || Attacker == 1) && Amount > 0.f)
	{
		Tally[Attacker][static_cast<int32>(ESCJudgeCategory::Damage)] += Amount;
	}
}

void FSCJudges::Tick(float Dt, const FSCJudgeSample& Bot0, const FSCJudgeSample& Bot1)
{
	if (Dt <= 0.f)
	{
		return;
	}
	const FSCJudgeSample* Samples[2] = { &Bot0, &Bot1 };
	for (int32 i = 0; i < 2; ++i)
	{
		const FSCJudgeSample& Me = *Samples[i];
		const FSCJudgeSample& Them = *Samples[1 - i];
		if (Me.bAttacking || Me.bAdvancing)
		{
			Tally[i][static_cast<int32>(ESCJudgeCategory::Aggression)] += Dt;
		}
		if (Me.EdgeMetres > Them.EdgeMetres + ControlMarginMetres)
		{
			Tally[i][static_cast<int32>(ESCJudgeCategory::Control)] += Dt;
		}
	}
}

void FSCJudges::SplitTen(float A, float B, int32& OutA, int32& OutB)
{
	A = FMath::Max(0.f, A);
	B = FMath::Max(0.f, B);
	if (A + B <= KINDA_SMALL_NUMBER)
	{
		OutA = OutB = 5;
		return;
	}
	OutA = FMath::Clamp(FMath::RoundToInt(10.f * A / (A + B)), 0, 10);
	OutB = 10 - OutA;
}

FSCJudgesDecision FSCJudges::Decide() const
{
	FSCJudgesDecision Decision;
	int32 Points[2][NumCategories];
	for (int32 c = 0; c < NumCategories; ++c)
	{
		SplitTen(Tally[0][c], Tally[1][c], Points[0][c], Points[1][c]);
	}

	int32 Wins[2] = { 0, 0 };
	for (int32 j = 0; j < 3; ++j)
	{
		FSCJudgeCard& Card = Decision.Cards[j];
		Card.Judge = JudgeName(j);
		for (int32 c = 0; c < NumCategories; ++c)
		{
			Card.Weights[c] = JudgeWeights[j][c];
			for (int32 b = 0; b < 2; ++b)
			{
				Card.Points[b][c] = Points[b][c];
				Card.Total[b] += Points[b][c] * Card.Weights[c];
			}
		}
		if (Card.Total[0] != Card.Total[1])
		{
			Card.Winner = Card.Total[0] > Card.Total[1] ? 0 : 1;
		}
		else if (Points[0][0] != Points[1][0])
		{
			// Level on the card: damage settles it.
			Card.Winner = Points[0][0] > Points[1][0] ? 0 : 1;
		}
		if (Card.Winner != INDEX_NONE)
		{
			++Wins[Card.Winner];
		}
	}

	if (Wins[0] != Wins[1])
	{
		Decision.Winner = Wins[0] > Wins[1] ? 0 : 1;
		Decision.bUnanimous = Wins[Decision.Winner] == 3;
	}
	return Decision;
}

FText FSCJudgesDecision::Describe() const
{
	if (Winner == INDEX_NONE)
	{
		return LOCTEXT("Draw", "DRAW");
	}
	if (bUnanimous)
	{
		return LOCTEXT("Unanimous", "UNANIMOUS DECISION");
	}
	int32 Even = 0;
	for (const FSCJudgeCard& Card : Cards)
	{
		Even += Card.Winner == INDEX_NONE ? 1 : 0;
	}
	return Even > 0 ? LOCTEXT("Majority", "MAJORITY DECISION") : LOCTEXT("Split", "SPLIT DECISION");
}

#undef LOCTEXT_NAMESPACE
