#include "Bots/SCBotPartDefinition.h"
#include "Circuit/SCCircuitSimulator.h"
#include "Circuit/SCWiringEditor.h"
#include "Coding/SCAssistCode.h"
#include "Misc/AutomationTest.h"
#include "Workshop/SCTutorial.h"
#include "Workshop/SCWorkshopTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

#define SC_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace SCWorkshopTests
{
	FSCTerminal T(FName Id, ESCPin Pin)
	{
		FSCTerminal Out;
		Out.ComponentId = Id;
		Out.Pin = Pin;
		return Out;
	}

	USCBotPartDefinition* MakePart(ESCPartSlot Slot, float MassKg, ESCLeagueAvailability League = ESCLeagueAvailability::Both)
	{
		USCBotPartDefinition* Part = NewObject<USCBotPartDefinition>();
		Part->Slot = Slot;
		Part->MassKg = MassKg;
		Part->League = League;
		return Part;
	}

	FSCWiringEditor SchoolEditor()
	{
		FSCWiringEditor Editor;
		Editor.Begin(FSCWiringEditor::MakeSchoolBoard(), USCCircuitSimulator::MakeStarterBoard(), FSCWiringEditor::MakeStarterLayout());
		return Editor;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCWiringEditorEditTest, "SteelCircuit.Workshop.WiringEditor.Edit", SC_TEST_FLAGS)
bool FSCWiringEditorEditTest::RunTest(const FString& Parameters)
{
	using namespace SCWorkshopTests;
	FSCWiringEditor Editor = SchoolEditor();
	const int32 Start = Editor.Board.Wires.Num();
	TestEqual(TEXT("School board starts with the three ground returns"), Start, 3);
	TestFalse(TEXT("Not battle ready yet"), Editor.Result.bBattleReady);

	const FSCTerminal BatPos = T(TEXT("Battery"), ESCPin::Positive);
	const FSCTerminal FusePos = T(TEXT("MainFuse"), ESCPin::Positive);

	// Click, click.
	TestFalse(TEXT("First pick only starts a wire"), Editor.PickTerminal(BatPos));
	TestTrue(TEXT("Second pick lays it"), Editor.PickTerminal(FusePos));
	TestEqual(TEXT("One more wire"), Editor.Board.Wires.Num(), Start + 1);
	TestTrue(TEXT("Battery+ and fuse+ connected"), Editor.AreConnected(BatPos, FusePos));

	// The same wire either way round is not added twice.
	TestFalse(TEXT("Duplicate refused"), Editor.AddWire(FusePos, BatPos));
	TestEqual(TEXT("Still one more wire"), Editor.Board.Wires.Num(), Start + 1);
	TestFalse(TEXT("A wire needs two different terminals"), Editor.AddWire(BatPos, BatPos));

	// Strip and undo.
	TestEqual(TEXT("Stripping battery+ removes its wire"), Editor.RemoveWiresAt(BatPos), 1);
	TestFalse(TEXT("Now disconnected"), Editor.AreConnected(BatPos, FusePos));
	TestTrue(TEXT("Undo available"), Editor.CanUndo());
	TestTrue(TEXT("Undo"), Editor.Undo());
	TestTrue(TEXT("Wire back after undo"), Editor.AreConnected(BatPos, FusePos));
	TestEqual(TEXT("Wire count after undo"), Editor.WireCountAt(BatPos), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCWiringEditorHintTest, "SteelCircuit.Workshop.WiringEditor.Hints", SC_TEST_FLAGS)
bool FSCWiringEditorHintTest::RunTest(const FString& Parameters)
{
	using namespace SCWorkshopTests;
	FSCWiringEditor Editor = SchoolEditor();

	// A dead short is the first thing a hint points at.
	Editor.AddWire(T(TEXT("Battery"), ESCPin::Positive), T(TEXT("Battery"), ESCPin::Negative));
	TOptional<FSCWiringHint> Hint = Editor.GetHint();
	TestTrue(TEXT("Hint exists"), Hint.IsSet());
	TestTrue(TEXT("Hint says remove the short"), Hint.IsSet() && Hint->bRemove);

	// Following every hint ends battle ready, in a handful of steps.
	int32 Steps = 0;
	for (; Steps < 20; ++Steps)
	{
		Hint = Editor.GetHint();
		if (!Hint.IsSet())
		{
			break;
		}
		if (Hint->bRemove)
		{
			Editor.RemoveWire(Hint->Wire);
		}
		else
		{
			Editor.AddWire(Hint->Wire.A, Hint->Wire.B);
		}
	}
	TestTrue(TEXT("Hints run out"), Steps < 20);
	TestTrue(TEXT("Hints lead to a battle-ready board"), Editor.Result.bBattleReady);
	TestEqual(TEXT("Remove the short, then the four school wires"), Steps, 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCWiringEditorNavigationTest, "SteelCircuit.Workshop.WiringEditor.Navigation", SC_TEST_FLAGS)
bool FSCWiringEditorNavigationTest::RunTest(const FString& Parameters)
{
	using namespace SCWorkshopTests;
	const FSCWiringEditor Editor = SchoolEditor();

	TestEqual(TEXT("Two terminals per component"), Editor.GetTerminals().Num(), Editor.Board.Components.Num() * 2);

	// Battery+ sits left of Battery-; pushing right from + lands on -.
	const TOptional<FSCTerminal> Right = Editor.FindTerminalInDirection(T(TEXT("Battery"), ESCPin::Positive), FVector2D(1.0, 0.0));
	TestTrue(TEXT("Something to the right"), Right.IsSet());
	TestTrue(TEXT("Right of battery+ is battery-"), Right.IsSet() && FSCWiringEditor::SameTerminal(*Right, T(TEXT("Battery"), ESCPin::Negative)));

	// Nothing further left than the battery.
	TestFalse(TEXT("Nothing left of battery+"), Editor.FindTerminalInDirection(T(TEXT("Battery"), ESCPin::Positive), FVector2D(-1.0, 0.0)).IsSet());

	// Clicking right on a terminal finds it.
	const FVector2D WeaponPos = Editor.GetTerminalPosition(T(TEXT("Weapon"), ESCPin::Negative));
	const TOptional<FSCTerminal> Near = Editor.FindTerminalNear(WeaponPos + FVector2D(0.005, 0.0), 0.03);
	TestTrue(TEXT("Click finds weapon-"), Near.IsSet() && FSCWiringEditor::SameTerminal(*Near, T(TEXT("Weapon"), ESCPin::Negative)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCBuildBenchTest, "SteelCircuit.Workshop.BuildBench", SC_TEST_FLAGS)
bool FSCBuildBenchTest::RunTest(const FString& Parameters)
{
	using namespace SCWorkshopTests;

	TArray<TObjectPtr<USCBotPartDefinition>> Catalog;
	USCBotPartDefinition* Heavy = MakePart(ESCPartSlot::Chassis, 9.f);
	USCBotPartDefinition* Light = MakePart(ESCPartSlot::Chassis, 4.f, ESCLeagueAvailability::SchoolOnly);
	USCBotPartDefinition* Neon = MakePart(ESCPartSlot::Chassis, 6.f, ESCLeagueAvailability::NeonOnly);
	USCBotPartDefinition* Wheels = MakePart(ESCPartSlot::Locomotion, 3.f);
	Catalog = { Heavy, Light, Neon, Wheels };

	// League filter and mass order.
	const TArray<USCBotPartDefinition*> School = FSCBuildBench::PartsForSlot(Catalog, ESCPartSlot::Chassis, false);
	TestEqual(TEXT("School sees two chassis"), School.Num(), 2);
	TestTrue(TEXT("Lightest first"), School.Num() == 2 && School[0] == Light && School[1] == Heavy);
	const TArray<USCBotPartDefinition*> Night = FSCBuildBench::PartsForSlot(Catalog, ESCPartSlot::Chassis, true);
	TestTrue(TEXT("Neon sees its own chassis, not the school one"), Night.Contains(Neon) && !Night.Contains(Light));

	// Preview shows the change before committing to it.
	FSCWorkshopBot Bot;
	Bot.Board = USCCircuitSimulator::MakeStarterBoard();
	Bot.Loadout.Parts.Add(ESCPartSlot::Chassis, Light);
	Bot.Loadout.Parts.Add(ESCPartSlot::Locomotion, Wheels);
	const FSCBotStats Now = FSCBuildBench::ComputeStats(Bot);
	const FSCBotStats Preview = FSCBuildBench::PreviewWith(Bot, Heavy);
	TestEqual(TEXT("Preview adds the mass difference"), Preview.TotalMassKg - Now.TotalMassKg, 5.f, 0.001f);
	TestTrue(TEXT("Preview leaves the bot alone"), Bot.Loadout.Parts.FindRef(ESCPartSlot::Chassis) == Light);

	// Paint and shape are looks only.
	FSCWorkshopBot Styled = Bot;
	Styled.Cosmetics.Paint = FLinearColor::Red;
	Styled.Cosmetics.SetShape(ESCPartSlot::Chassis, FVector(1.4, 0.8, 1.2));
	const FSCBotStats StyledStats = FSCBuildBench::ComputeStats(Styled);
	TestEqual(TEXT("Cosmetics don't change mass"), StyledStats.TotalMassKg, Now.TotalMassKg, 0.0001f);
	TestEqual(TEXT("Cosmetics don't change top speed"), StyledStats.TopSpeedMps, Now.TopSpeedMps, 0.0001f);
	TestEqual(TEXT("Shape is clamped"), Styled.Cosmetics.GetShape(ESCPartSlot::Chassis).X, double(FSCBotCosmetics::MaxShape), 0.0001);

	// An unwired board still shows numbers, with a warning.
	FSCWorkshopBot Unwired = Bot;
	Unwired.Board = USCCircuitSimulator::MakeUnwiredStarterBoard();
	TestTrue(TEXT("Unwired bot gets a warning"), FSCBuildBench::ComputeStats(Unwired).Warnings.Num() > Now.Warnings.Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCTutorialTest, "SteelCircuit.Workshop.Tutorials", SC_TEST_FLAGS)
bool FSCTutorialTest::RunTest(const FString& Parameters)
{
	using B = FSCAssistBlock;

	TestEqual(TEXT("Three bench tutorials"), FSCTutorials::All().Num(), 3);
	const FSCTutorial* Coding = FSCTutorials::FindByFlag(TEXT("CodingTutorialDone"));
	TestNotNull(TEXT("Jay's tutorial exists"), Coding);
	if (!Coding)
	{
		return false;
	}
	TestTrue(TEXT("It belongs to the coding bench"), Coding->Bench == ESCBench::Coding);

	FSCWorkshopBot Bot;
	TSet<FName> Milestones;
	TestEqual(TEXT("Nothing done yet"), FSCTutorials::Advance(*Coding, 0, Bot, Milestones), 0);

	Bot.Program.Blocks = { B::MakeEvent(ESCAssistEvent::HeatCritical) };
	TestEqual(TEXT("Handler added"), FSCTutorials::Advance(*Coding, 0, Bot, Milestones), 1);

	Bot.Program.Blocks.Add(B::MakeAction(ESCAssistAction::EmergencyVent));
	TestEqual(TEXT("Vent inside it"), FSCTutorials::Advance(*Coding, 1, Bot, Milestones), 2);

	// Brace without an If doesn't count: the lesson is the condition.
	Bot.Program.Blocks.Add(B::MakeEvent(ESCAssistEvent::ImpactDetected));
	Bot.Program.Blocks.Add(B::MakeAction(ESCAssistAction::Brace));
	TestEqual(TEXT("Brace alone isn't enough"), FSCTutorials::Advance(*Coding, 2, Bot, Milestones), 2);
	Bot.Program.Blocks.Insert(B::MakeIf(ESCAssistSensor::ImpactForce, ESCCompareOp::Greater, 30.f), 3);
	Bot.Program.Blocks.Add(B::MakeEnd());
	TestTrue(TEXT("Tutorial program is valid"), FSCAssistCode::Analyze(Bot.Program).IsValid());
	TestEqual(TEXT("If + brace"), FSCTutorials::Advance(*Coding, 2, Bot, Milestones), 3);

	Milestones.Add(SCMilestones::SimulatedAction(ESCAssistAction::EmergencyVent));
	TestEqual(TEXT("Ran the test"), FSCTutorials::Advance(*Coding, 3, Bot, Milestones), 4);

	Milestones.Add(SCMilestones::AppliedCode);
	TestEqual(TEXT("Applied code: finished"), FSCTutorials::Advance(*Coding, 4, Bot, Milestones), Coding->Steps.Num());

	// Progress never goes backwards from where it was.
	TestEqual(TEXT("Advance keeps earlier progress"), FSCTutorials::Advance(*Coding, 4, FSCWorkshopBot(), TSet<FName>()), 4);
	return true;
}

#endif
