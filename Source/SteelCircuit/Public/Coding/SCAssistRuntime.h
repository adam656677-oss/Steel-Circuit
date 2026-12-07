#pragma once

#include "Coding/SCAssistCode.h"
#include "CoreMinimal.h"

/**
 * Runs an assist program. Each event starts its handler; handlers run side by side and
 * pause on wait(). The bot (Phase 2) feeds sensors and events in and applies the actions out.
 * The coding bench's test panel drives it the same way, which is how Debug Mode shows
 * the exact blocks that ran.
 */
class STEELCIRCUIT_API FSCAssistRuntime
{
public:
	/** Steps one handler may take in a single update before it is stopped as a runaway. */
	static constexpr int32 StepBudget = 2000;

	/** Loads a program. Returns false (and runs nothing) if the program is not valid. */
	bool Load(const FSCAssistProgram& InProgram);

	bool IsLoaded() const { return bLoaded; }

	/** Starts the handler for Event. A handler already running for that event is left alone. */
	void Fire(ESCAssistEvent Event, const FSCAssistSensors& Sensors, TArray<FSCAssistOutput>& OutActions);

	/** Advances the clock, resuming handlers whose wait is over. */
	void Tick(float DeltaSeconds, const FSCAssistSensors& Sensors, TArray<FSCAssistOutput>& OutActions);

	/** Stops every running handler and resets the clock and trace. */
	void Reset();

	bool IsRunning() const { return Threads.Num() > 0; }
	float GetTime() const { return Clock; }

	/** Every block that ran, in order, since the last Reset (Debug Mode). */
	const TArray<int32>& GetTrace() const { return Trace; }

	/** Set when a handler had to be stopped for running too long. */
	const FText& GetRuntimeError() const { return RuntimeError; }

	/**
	 * Fires Event, then ticks in Step-second slices for up to Seconds.
	 * The coding bench's Run button uses this to show a full timeline at once.
	 */
	static TArray<FSCAssistOutput> Simulate(const FSCAssistProgram& Program, ESCAssistEvent Event, const FSCAssistSensors& Sensors,
		float Seconds, TArray<int32>* OutTrace = nullptr, float Step = 0.05f);

private:
	struct FLoop
	{
		int32 RepeatIndex = INDEX_NONE;
		int32 Remaining = 0;
	};

	struct FThread
	{
		int32 Handler = INDEX_NONE;
		int32 PC = INDEX_NONE;
		float WaitRemaining = 0.f;
		TArray<FLoop> Loops;
	};

	/** Runs until the thread waits or finishes. Returns false when it finished. */
	bool Run(FThread& Thread, const FSCAssistSensors& Sensors, TArray<FSCAssistOutput>& OutActions);

	FSCAssistProgram Program;
	FSCAssistStructure Structure;
	TArray<FThread> Threads;
	TArray<int32> Trace;
	FText RuntimeError;
	float Clock = 0.f;
	bool bLoaded = false;
};
