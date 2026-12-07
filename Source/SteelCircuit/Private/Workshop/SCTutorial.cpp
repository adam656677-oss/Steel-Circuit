#include "Workshop/SCTutorial.h"

#include "Bots/SCBotStatsLibrary.h"
#include "Circuit/SCCircuitSimulator.h"
#include "Coding/SCAssistCode.h"
#include "Workshop/SCWorkshopTypes.h"

#define LOCTEXT_NAMESPACE "SCTutorial"

FName SCMilestones::SimulatedAction(ESCAssistAction Action)
{
	return FName(*FString::Printf(TEXT("Simulated_%s"), *SCAssistNames::ActionKeyword(Action)));
}

namespace
{
	FSCTerminal Terminal(const TCHAR* Id, ESCPin Pin)
	{
		FSCTerminal T;
		T.ComponentId = Id;
		T.Pin = Pin;
		return T;
	}

	FSCTutorialStep EquipStep(ESCPartSlot Slot, const FText& Text)
	{
		FSCTutorialStep Step;
		Step.Goal = ESCTutorialGoal::EquipSlot;
		Step.Slot = Slot;
		Step.Text = Text;
		return Step;
	}

	FSCTutorialStep WireStep(const FSCTerminal& A, const FSCTerminal& B, const FText& Text)
	{
		FSCTutorialStep Step;
		Step.Goal = ESCTutorialGoal::Connected;
		Step.A = A;
		Step.B = B;
		Step.Text = Text;
		return Step;
	}

	FSCTutorialStep GoalStep(ESCTutorialGoal Goal, const FText& Text)
	{
		FSCTutorialStep Step;
		Step.Goal = Goal;
		Step.Text = Text;
		return Step;
	}

	FSCTutorialStep MilestoneStep(FName Milestone, const FText& Text)
	{
		FSCTutorialStep Step;
		Step.Goal = ESCTutorialGoal::Milestone;
		Step.Milestone = Milestone;
		Step.Text = Text;
		return Step;
	}

	FSCTutorialStep CodeStep(ESCTutorialGoal Goal, ESCAssistEvent Event, ESCAssistAction Action, const FText& Text)
	{
		FSCTutorialStep Step;
		Step.Goal = Goal;
		Step.Event = Event;
		Step.Action = Action;
		Step.Text = Text;
		return Step;
	}

	TArray<FSCTutorial> MakeTutorials()
	{
		TArray<FSCTutorial> Tutorials;

		// D1.1: a Saturday in the garage with Dad.
		{
			FSCTutorial T;
			T.Flag = TEXT("GarageTutorialDone");
			T.Bench = ESCBench::Build;
			T.Coach = LOCTEXT("Dad", "Dad");
			T.Title = LOCTEXT("BuildTitle", "Building a bot");
			T.Steps.Add(EquipStep(ESCPartSlot::Chassis, LOCTEXT("B1", "Every bot starts with a frame. Pick a chassis. The Hornet Frame is light; the Salvage Yard Tank is tough.")));
			T.Steps.Add(EquipStep(ESCPartSlot::Locomotion, LOCTEXT("B2", "Now it needs to move. Wheels are quick, treads grip. Pick a drive.")));
			T.Steps.Add(EquipStep(ESCPartSlot::PowerCore, LOCTEXT("B3", "No power, no fight. Put a battery pack in the power core slot.")));
			T.Steps.Add(EquipStep(ESCPartSlot::Controller, LOCTEXT("B4", "The controller is its brain. Fit the club board.")));
			T.Steps.Add(EquipStep(ESCPartSlot::Weapon, LOCTEXT("B5", "Now the fun part. Choose a weapon.")));
			T.Steps.Add(GoalStep(ESCTutorialGoal::ValidLightBot, LOCTEXT("B6", "Read the numbers on the right. Your league fights in the Light class: 13.6 kg or less. Get it under the limit with nothing missing.")));
			T.Steps.Add(MilestoneStep(SCMilestones::SwappedPart, LOCTEXT("B7", "Now swap one part for another and watch the numbers move. Every choice costs something. That's engineering.")));
			T.Outro = LOCTEXT("BuildOutro", "That's a real bot, Andrew. Tomorrow we wire it.");
			Tutorials.Add(MoveTemp(T));
		}

		// D1.3: Lucia's wiring tutorial with the Scrapyard Hornets.
		{
			const FSCTerminal BatteryPlus = Terminal(TEXT("Battery"), ESCPin::Positive);
			const FSCTerminal FusePlus = Terminal(TEXT("MainFuse"), ESCPin::Positive);
			const FSCTerminal FuseMinus = Terminal(TEXT("MainFuse"), ESCPin::Negative);

			FSCTutorial T;
			T.Flag = TEXT("WiringTutorialDone");
			T.Bench = ESCBench::Wiring;
			T.Coach = LOCTEXT("Lucia", "Lucia");
			T.Title = LOCTEXT("WiringTitle", "Wiring the board");
			T.Steps.Add(WireStep(BatteryPlus, FusePlus, LOCTEXT("W1", "The return wires are done: every motor's minus already goes back to the battery's minus. Power leaves from the plus side. Run a wire from Battery + to MainFuse +.")));
			T.Steps.Add(WireStep(FuseMinus, Terminal(TEXT("LeftDrive"), ESCPin::Positive), LOCTEXT("W2", "The fuse protects everything after it. Now MainFuse - to LeftDrive +.")));
			T.Steps.Add(WireStep(FuseMinus, Terminal(TEXT("RightDrive"), ESCPin::Positive), LOCTEXT("W3", "Same for the right motor. Each motor gets its own path from the fuse. That's parallel wiring, so each one sees the full 12 volts.")));
			T.Steps.Add(WireStep(FuseMinus, Terminal(TEXT("Weapon"), ESCPin::Positive), LOCTEXT("W4", "And the weapon motor.")));
			T.Steps.Add(GoalStep(ESCTutorialGoal::BattleReady, LOCTEXT("W5", "Check the panel. When nothing is flagged in red, the board is battle ready.")));
			T.Outro = LOCTEXT("WiringOutro", "Clean work. Wire one backwards sometime and read what the panel says. Better to learn it here than in the arena.");
			Tutorials.Add(MoveTemp(T));
		}

		// D1.4: Jay's coding tutorial before the first matches.
		{
			FSCTutorial T;
			T.Flag = TEXT("CodingTutorialDone");
			T.Bench = ESCBench::Coding;
			T.Coach = LOCTEXT("Jay", "Jay");
			T.Title = LOCTEXT("CodingTitle", "Assist code");
			T.Steps.Add(CodeStep(ESCTutorialGoal::HasHandler, ESCAssistEvent::HeatCritical, ESCAssistAction::Brace,
				LOCTEXT("C1", "You drive, the code watches your back. Add an event block: Heat critical.")));
			T.Steps.Add(CodeStep(ESCTutorialGoal::HandlerHasAction, ESCAssistEvent::HeatCritical, ESCAssistAction::EmergencyVent,
				LOCTEXT("C2", "Put Emergency vent inside it. When the weapon overheats, it dumps the heat.")));
			T.Steps.Add(CodeStep(ESCTutorialGoal::HandlerHasIfAction, ESCAssistEvent::ImpactDetected, ESCAssistAction::Brace,
				LOCTEXT("C3", "Now an Impact detected event with an If inside: if impact_force > 30, then Brace. Small bumps shouldn't make it flinch.")));
			T.Steps.Add(MilestoneStep(SCMilestones::SimulatedAction(ESCAssistAction::EmergencyVent),
				LOCTEXT("C4", "Test it. In the test panel, pick Heat critical and press Run. The lines that run light up.")));
			T.Steps.Add(MilestoneStep(SCMilestones::AppliedCode,
				LOCTEXT("C5", "See the code view? Same program, written out. Change a number there and press Apply. The blocks follow.")));
			T.Outro = LOCTEXT("CodingOutro", "That's it. Blocks or code, it's one program. Let's go win something.");
			Tutorials.Add(MoveTemp(T));
		}

		return Tutorials;
	}

	/** Blocks of the handler for Event, or an empty view if there is none. */
	TArrayView<const FSCAssistBlock> HandlerBody(const FSCAssistProgram& Program, ESCAssistEvent Event)
	{
		const int32 Start = FSCAssistCode::FindHandler(Program, Event);
		if (Start == INDEX_NONE)
		{
			return {};
		}
		int32 End = Start + 1;
		while (End < Program.Blocks.Num() && Program.Blocks[End].Kind != ESCBlockKind::Event)
		{
			++End;
		}
		return TArrayView<const FSCAssistBlock>(Program.Blocks.GetData() + Start + 1, End - Start - 1);
	}

	bool AreTerminalsConnected(const FSCCircuitBoard& Board, const FSCTerminal& A, const FSCTerminal& B)
	{
		// Breadth-first walk over the wires from A.
		TArray<FSCTerminal> Frontier = { A };
		TArray<FSCTerminal> Seen = { A };
		auto Same = [](const FSCTerminal& X, const FSCTerminal& Y) { return X.ComponentId == Y.ComponentId && X.Pin == Y.Pin; };
		while (Frontier.Num() > 0)
		{
			const FSCTerminal Current = Frontier.Pop();
			if (Same(Current, B))
			{
				return true;
			}
			for (const FSCWire& Wire : Board.Wires)
			{
				const FSCTerminal* Other = Same(Wire.A, Current) ? &Wire.B : Same(Wire.B, Current) ? &Wire.A : nullptr;
				if (Other && !Seen.ContainsByPredicate([&](const FSCTerminal& S) { return Same(S, *Other); }))
				{
					Seen.Add(*Other);
					Frontier.Add(*Other);
				}
			}
		}
		return false;
	}
}

const TArray<FSCTutorial>& FSCTutorials::All()
{
	static const TArray<FSCTutorial> Tutorials = MakeTutorials();
	return Tutorials;
}

const FSCTutorial* FSCTutorials::FindByFlag(FName Flag)
{
	return All().FindByPredicate([Flag](const FSCTutorial& T) { return T.Flag == Flag; });
}

bool FSCTutorials::IsStepDone(const FSCTutorialStep& Step, const FSCWorkshopBot& Bot, const TSet<FName>& Milestones)
{
	switch (Step.Goal)
	{
	case ESCTutorialGoal::EquipSlot:
		return Bot.Loadout.GetPart(Step.Slot) != nullptr;

	case ESCTutorialGoal::ValidLightBot:
	{
		const FSCBotStats Stats = USCBotStatsLibrary::ComputeStats(Bot.Loadout);
		return Stats.bHasRequiredParts && !Stats.bOverPayload && Stats.WeightClass == ESCWeightClass::Light;
	}

	case ESCTutorialGoal::Connected:
		return AreTerminalsConnected(Bot.Board, Step.A, Step.B);

	case ESCTutorialGoal::BattleReady:
		return USCCircuitSimulator::Simulate(Bot.Board).bBattleReady;

	case ESCTutorialGoal::HasHandler:
		return FSCAssistCode::FindHandler(Bot.Program, Step.Event) != INDEX_NONE;

	case ESCTutorialGoal::HandlerHasAction:
	case ESCTutorialGoal::HandlerHasIfAction:
	{
		const TArrayView<const FSCAssistBlock> Body = HandlerBody(Bot.Program, Step.Event);
		const bool bHasAction = Body.ContainsByPredicate([&Step](const FSCAssistBlock& B) { return B.Kind == ESCBlockKind::Action && B.Action == Step.Action; });
		const bool bHasIf = Body.ContainsByPredicate([](const FSCAssistBlock& B) { return B.Kind == ESCBlockKind::If; });
		return bHasAction && (Step.Goal == ESCTutorialGoal::HandlerHasAction || bHasIf);
	}

	case ESCTutorialGoal::Milestone:
		return Milestones.Contains(Step.Milestone);
	}
	return false;
}

int32 FSCTutorials::Advance(const FSCTutorial& Tutorial, int32 Current, const FSCWorkshopBot& Bot, const TSet<FName>& Milestones)
{
	int32 Index = FMath::Max(Current, 0);
	while (Tutorial.Steps.IsValidIndex(Index) && IsStepDone(Tutorial.Steps[Index], Bot, Milestones))
	{
		++Index;
	}
	return Index;
}

#undef LOCTEXT_NAMESPACE
