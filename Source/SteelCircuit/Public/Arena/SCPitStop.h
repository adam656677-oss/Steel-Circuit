#pragma once

#include "Bots/SCBotTypes.h"
#include "Combat/SCDamageModel.h"
#include "CoreMinimal.h"

/** What a heavy repair asks the player to diagnose: one symptom, three possible fixes. */
struct STEELCIRCUIT_API FSCRepairFault
{
	FText Symptom;
	/** Shuffled; Correct indexes the right one. */
	TArray<FText> Fixes;
	int32 Correct = 0;
	/** Why the right fix is right, shown after it is chosen. */
	FText Lesson;
};

/** One job on the Arena Workshop board. */
struct STEELCIRCUIT_API FSCRepairTask
{
	ESCPartSlot Slot = ESCPartSlot::Chassis;
	ESCRepairDepth Depth = ESCRepairDepth::Light;
	/** Countdown seconds the work takes. */
	float WorkSeconds = 0.f;
	/** Health fraction the part is restored to. */
	float RestoreTo = 1.f;
	/** Heavy jobs only. */
	FSCRepairFault Fault;
	/** Fixes already tried and wrong (heavy jobs): they stay crossed out. */
	TArray<int32> WrongTries;
	bool bDiagnosed = false;
	bool bDone = false;
};

/**
 * The Arena Workshop pit stop between matches of a series (GDD section 7): a countdown, and a
 * board of repair jobs worked out from the damage the bot took. Light damage is a quick patch:
 * confirm and go. A disabled part is a heavy job: a short wiring diagnostic where the player
 * reads the symptom and picks the fix; a wrong guess costs time. Work runs against the clock;
 * whatever isn't finished when it runs out goes into the next fight broken.
 * Pure logic, so it is unit-tested.
 */
class STEELCIRCUIT_API FSCPitStop
{
public:
	/** Seconds a wrong diagnosis costs. */
	static constexpr float WrongFixPenalty = 10.f;
	/** A part below this health gets a light job. */
	static constexpr float LightJobBelow = 0.9f;

	/** The repair board for a damaged bot. */
	static TArray<FSCRepairTask> PlanRepairs(const FSCDamageModel& Damage, int32 Seed);

	/** The diagnosis for a disabled part. Seed picks the fault and shuffles the fixes. */
	static FSCRepairFault MakeFault(ESCPartSlot Slot, int32 Seed);

	void Start(const FSCDamageModel& Damage, float Seconds, int32 Seed);

	/** Runs the clock and any job in progress. False once time is up. */
	bool Tick(float Dt);

	/** Starts a light job, or a heavy job that has been diagnosed. False if it can't start. */
	bool StartWork(int32 TaskIndex);

	/** Picks a fix for a heavy job. True if it was the right one (the job is then diagnosed and work starts). */
	bool ChooseFix(int32 TaskIndex, int32 FixIndex);

	/** Writes finished jobs into the damage model. */
	void ApplyTo(FSCDamageModel& Damage) const;

	void Finish() { TimeLeft = 0.f; Working = INDEX_NONE; }

	const TArray<FSCRepairTask>& GetTasks() const { return Tasks; }
	float GetTimeLeft() const { return TimeLeft; }
	bool IsOver() const { return TimeLeft <= 0.f; }
	int32 GetWorkingTask() const { return Working; }
	/** 0 to 1 through the job in progress. */
	float GetWorkProgress() const;
	bool AllDone() const;

private:
	TArray<FSCRepairTask> Tasks;
	float TimeLeft = 0.f;
	int32 Working = INDEX_NONE;
	float WorkDone = 0.f;
};
