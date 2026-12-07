#include "Coding/SCAssistRuntime.h"

#define LOCTEXT_NAMESPACE "SCAssistRuntime"

bool FSCAssistRuntime::Load(const FSCAssistProgram& InProgram)
{
	Reset();
	Program = InProgram;
	Structure = FSCAssistCode::Analyze(Program);
	bLoaded = Structure.IsValid();
	return bLoaded;
}

void FSCAssistRuntime::Reset()
{
	Threads.Reset();
	Trace.Reset();
	RuntimeError = FText::GetEmpty();
	Clock = 0.f;
}

void FSCAssistRuntime::Fire(ESCAssistEvent Event, const FSCAssistSensors& Sensors, TArray<FSCAssistOutput>& OutActions)
{
	if (!bLoaded)
	{
		return;
	}
	const int32 Handler = FSCAssistCode::FindHandler(Program, Event);
	if (Handler == INDEX_NONE || Threads.ContainsByPredicate([Handler](const FThread& T) { return T.Handler == Handler; }))
	{
		return;
	}

	Trace.Add(Handler);
	FThread Thread;
	Thread.Handler = Handler;
	Thread.PC = Handler + 1;
	if (Run(Thread, Sensors, OutActions))
	{
		Threads.Add(MoveTemp(Thread));
	}
}

void FSCAssistRuntime::Tick(float DeltaSeconds, const FSCAssistSensors& Sensors, TArray<FSCAssistOutput>& OutActions)
{
	Clock += DeltaSeconds;
	for (int32 i = 0; i < Threads.Num();)
	{
		FThread& Thread = Threads[i];
		Thread.WaitRemaining -= DeltaSeconds;
		if (Thread.WaitRemaining > 0.f || Run(Thread, Sensors, OutActions))
		{
			++i;
		}
		else
		{
			Threads.RemoveAt(i);
		}
	}
}

bool FSCAssistRuntime::Run(FThread& Thread, const FSCAssistSensors& Sensors, TArray<FSCAssistOutput>& OutActions)
{
	const int32 End = Structure.HandlerEnd[Thread.Handler];

	for (int32 Steps = 0; Steps < StepBudget; ++Steps)
	{
		if (Thread.PC >= End)
		{
			return false;
		}

		const int32 Index = Thread.PC;
		const FSCAssistBlock& B = Program.Blocks[Index];
		Trace.Add(Index);

		switch (B.Kind)
		{
		case ESCBlockKind::Action:
			++Thread.PC;
			if (B.Action == ESCAssistAction::Wait)
			{
				Thread.WaitRemaining = B.Value;
				return true;
			}
			OutActions.Add({ B.Action, Index, Clock });
			break;

		case ESCBlockKind::If:
			// True: step into the branch. False: jump past the Else (into the else branch) or past the End.
			Thread.PC = SCAssistNames::Compare(Sensors.Get(B.Sensor), B.Op, B.Value) ? Index + 1 : Structure.Match[Index] + 1;
			break;

		case ESCBlockKind::Else:
			// Reached by finishing the true branch: skip the else branch.
			Thread.PC = Structure.Match[Index] + 1;
			break;

		case ESCBlockKind::Repeat:
			Thread.Loops.Add({ Index, B.Count });
			++Thread.PC;
			break;

		case ESCBlockKind::End:
		{
			const int32 Opener = Structure.Match[Index];
			if (Program.Blocks[Opener].Kind == ESCBlockKind::Repeat && Thread.Loops.Num() > 0 && Thread.Loops.Last().RepeatIndex == Opener)
			{
				FLoop& Loop = Thread.Loops.Last();
				if (--Loop.Remaining > 0)
				{
					Thread.PC = Opener + 1;
					break;
				}
				Thread.Loops.Pop();
			}
			++Thread.PC;
			break;
		}

		default:
			++Thread.PC;
			break;
		}
	}

	RuntimeError = FText::Format(LOCTEXT("Runaway", "The \"on {0}\" handler ran {1} steps without a wait, so it was stopped. Add a wait() inside long repeats."),
		FText::FromString(SCAssistNames::EventKeyword(Program.Blocks[Thread.Handler].Event)), StepBudget);
	return false;
}

TArray<FSCAssistOutput> FSCAssistRuntime::Simulate(const FSCAssistProgram& Program, ESCAssistEvent Event, const FSCAssistSensors& Sensors,
	float Seconds, TArray<int32>* OutTrace, float Step)
{
	TArray<FSCAssistOutput> Actions;
	FSCAssistRuntime Runtime;
	if (Runtime.Load(Program))
	{
		Runtime.Fire(Event, Sensors, Actions);
		const int32 Slices = FMath::CeilToInt(Seconds / FMath::Max(Step, 0.001f));
		for (int32 i = 0; i < Slices && Runtime.IsRunning(); ++i)
		{
			Runtime.Tick(Step, Sensors, Actions);
		}
	}
	if (OutTrace)
	{
		*OutTrace = Runtime.GetTrace();
	}
	return Actions;
}

#undef LOCTEXT_NAMESPACE
