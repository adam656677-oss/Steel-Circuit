#pragma once

#include "Workshop/SCWorkshopTypes.h"
#include "CoreMinimal.h"

/** What finishes a tutorial step. Steps check the bot itself, so undoing work never skips ahead. */
enum class ESCTutorialGoal : uint8
{
	/** A part is in Slot. */
	EquipSlot,
	/** Every required part fitted, under the chassis payload, and light enough for the Light class. */
	ValidLightBot,
	/** Terminals A and B joined by wires. */
	Connected,
	/** No blocking diagnostics on the board. */
	BattleReady,
	/** The program has a handler for Event. */
	HasHandler,
	/** The handler for Event contains Action. */
	HandlerHasAction,
	/** The handler for Event contains an if and Action. */
	HandlerHasIfAction,
	/** Something the player did, recorded by the workshop (see SCMilestones). */
	Milestone
};

/** Things players do that a bot's state can't show. */
namespace SCMilestones
{
	/** Replaced a fitted part with a different one. */
	inline const FName SwappedPart(TEXT("SwappedPart"));
	/** Applied an edit typed into the code view. */
	inline const FName AppliedCode(TEXT("AppliedCode"));
	/** The test panel's simulation issued Action. */
	STEELCIRCUIT_API FName SimulatedAction(ESCAssistAction Action);
}

struct STEELCIRCUIT_API FSCTutorialStep
{
	FText Text;
	ESCTutorialGoal Goal = ESCTutorialGoal::Milestone;
	ESCPartSlot Slot = ESCPartSlot::Chassis;
	FSCTerminal A;
	FSCTerminal B;
	ESCAssistEvent Event = ESCAssistEvent::ImpactDetected;
	ESCAssistAction Action = ESCAssistAction::Brace;
	FName Milestone;
};

/** A coached walkthrough on one bench, tied to the story beat that grants Flag. */
struct STEELCIRCUIT_API FSCTutorial
{
	/** Story flag set when it is done; the beat that grants this flag is the one that runs the tutorial. */
	FName Flag;
	ESCBench Bench = ESCBench::Build;
	/** Who is talking: Dad, Lucia, Jay. */
	FText Coach;
	FText Title;
	TArray<FSCTutorialStep> Steps;
	/** Said when the last step is done. */
	FText Outro;
};

class STEELCIRCUIT_API FSCTutorials
{
public:
	/** D1.1 (Dad, build bench), D1.3 (Lucia, wiring bench), D1.4 (Jay, coding bench). */
	static const TArray<FSCTutorial>& All();

	static const FSCTutorial* FindByFlag(FName Flag);

	static bool IsStepDone(const FSCTutorialStep& Step, const FSCWorkshopBot& Bot, const TSet<FName>& Milestones);

	/** From Current, moves past every finished step in order and returns the new index (Steps.Num() when complete). */
	static int32 Advance(const FSCTutorial& Tutorial, int32 Current, const FSCWorkshopBot& Bot, const TSet<FName>& Milestones);
};
