#include "Arena/SCPitStop.h"

#include "Math/RandomStream.h"

#define LOCTEXT_NAMESPACE "SCPitStop"

namespace
{
	constexpr float HeavyWorkSeconds = 20.f;
	constexpr float HeavyRestore = 0.85f;

	struct FFaultDef
	{
		FText Symptom;
		FText Right;
		FText WrongA;
		FText WrongB;
		FText Lesson;
	};

	/** Two faults per slot, written to teach what actually broke (GDD section 7: a real, shortened wiring diagnostic). */
	void FaultsFor(ESCPartSlot Slot, TArray<FFaultDef>& Out)
	{
		switch (Slot)
		{
		case ESCPartSlot::Locomotion:
			Out.Add({ LOCTEXT("LocoA", "Push forward and the left side drives backwards."),
				LOCTEXT("LocoAFix", "Swap the left motor's two leads"), LOCTEXT("LocoAW1", "Replace the main fuse"), LOCTEXT("LocoAW2", "Charge the battery"),
				LOCTEXT("LocoALesson", "A DC motor runs the other way when + and - are swapped. A hit knocked the plug off and it went back on reversed.") });
			Out.Add({ LOCTEXT("LocoB", "Neither side drives, but the weapon still runs."),
				LOCTEXT("LocoBFix", "Replace the drive circuit's blown fuse"), LOCTEXT("LocoBW1", "Swap the motor leads"), LOCTEXT("LocoBW2", "Rewrite the assist code"),
				LOCTEXT("LocoBLesson", "The drive has its own fuse. A stall under a hit pulled too much current, and the fuse blew to save the motors.") });
			break;
		case ESCPartSlot::Weapon:
			Out.Add({ LOCTEXT("WeapA", "The weapon is dead and its fuse window is black."),
				LOCTEXT("WeapAFix", "Fit a new fuse of the same rating"), LOCTEXT("WeapAW1", "Fit a bigger fuse so it can't blow again"), LOCTEXT("WeapAW2", "Swap the weapon motor's leads"),
				LOCTEXT("WeapALesson", "Never go bigger: the fuse is sized to blow before the wires overheat.") });
			Out.Add({ LOCTEXT("WeapB", "The weapon twitches but won't turn, and the motor is hot."),
				LOCTEXT("WeapBFix", "Clear the jam and free the bearing"), LOCTEXT("WeapBW1", "Add a second battery in series"), LOCTEXT("WeapBW2", "Replace the controller"),
				LOCTEXT("WeapBLesson", "A jammed motor draws stall current and cooks itself. Fix the mechanical jam before adding power.") });
			break;
		case ESCPartSlot::PowerCore:
			Out.Add({ LOCTEXT("PowA", "12 V at the battery, 0 V at the board."),
				LOCTEXT("PowAFix", "Re-seat and tighten the main power lead"), LOCTEXT("PowAW1", "Replace the battery"), LOCTEXT("PowAW2", "Reverse the battery"),
				LOCTEXT("PowALesson", "The source is fine and the load sees nothing, so the break is in between. Follow the wire.") });
			Out.Add({ LOCTEXT("PowB", "Voltage sags to 7 V whenever the drive pulls."),
				LOCTEXT("PowBFix", "Swap out the damaged cell pack"), LOCTEXT("PowBW1", "Add another fuse"), LOCTEXT("PowBW2", "Tighten the armour bolts"),
				LOCTEXT("PowBLesson", "A damaged cell can't deliver current, so the voltage collapses under load.") });
			break;
		case ESCPartSlot::Controller:
			Out.Add({ LOCTEXT("CtlA", "The board restarts every time the bot gets hit."),
				LOCTEXT("CtlAFix", "Reconnect the loose ground wire"), LOCTEXT("CtlAW1", "Turn the assist code off"), LOCTEXT("CtlAW2", "Replace the drive fuse"),
				LOCTEXT("CtlALesson", "Every circuit needs a way back. A loose ground drops the board out for a moment on every bump.") });
			Out.Add({ LOCTEXT("CtlB", "The assist code won't run and the status light blinks red."),
				LOCTEXT("CtlBFix", "Re-seat the sensor cable in its header"), LOCTEXT("CtlBW1", "Rewrite the code from scratch"), LOCTEXT("CtlBW2", "Swap the battery"),
				LOCTEXT("CtlBLesson", "The code was fine. It was waiting for sensor readings that never arrived.") });
			break;
		case ESCPartSlot::Armor:
			Out.Add({ LOCTEXT("ArmA", "The plate is hanging by one bolt."),
				LOCTEXT("ArmAFix", "Re-bolt it with all four bolts and lock washers"), LOCTEXT("ArmAW1", "Glue it back on"), LOCTEXT("ArmAW2", "Leave it, armour is optional"),
				LOCTEXT("ArmALesson", "Vibration shakes plain nuts loose. Lock washers keep them tight through a fight.") });
			Out.Add({ LOCTEXT("ArmB", "The plate is cracked right through."),
				LOCTEXT("ArmBFix", "Swap in the spare plate"), LOCTEXT("ArmBW1", "Paint over the crack"), LOCTEXT("ArmBW2", "Fit a bigger fuse"),
				LOCTEXT("ArmBLesson", "A crack only grows. A cracked plate fails at the next big hit.") });
			break;
		default:
			Out.Add({ LOCTEXT("ChaA", "The frame is bent and the wheels rub."),
				LOCTEXT("ChaAFix", "Straighten the rail and re-bolt it square"), LOCTEXT("ChaAW1", "Add more armour"), LOCTEXT("ChaAW2", "Replace the fuse"),
				LOCTEXT("ChaALesson", "A bent frame throws everything out of line: the drive fights itself and wastes power.") });
			Out.Add({ LOCTEXT("ChaB", "A crack runs across the weapon mount."),
				LOCTEXT("ChaBFix", "Bolt a doubler plate across the crack"), LOCTEXT("ChaBW1", "Wrap it in tape"), LOCTEXT("ChaBW2", "Tighten the bolts harder"),
				LOCTEXT("ChaBLesson", "A doubler spreads the load across solid metal on both sides of the crack.") });
			break;
		}
	}
}

FSCRepairFault FSCPitStop::MakeFault(ESCPartSlot Slot, int32 Seed)
{
	FRandomStream Random(Seed);
	TArray<FFaultDef> Faults;
	FaultsFor(Slot, Faults);
	const FFaultDef& Def = Faults[Random.RandRange(0, Faults.Num() - 1)];

	FSCRepairFault Fault;
	Fault.Symptom = Def.Symptom;
	Fault.Lesson = Def.Lesson;
	Fault.Correct = Random.RandRange(0, 2);
	const FText Wrong[2] = { Def.WrongA, Def.WrongB };
	int32 NextWrong = 0;
	for (int32 i = 0; i < 3; ++i)
	{
		Fault.Fixes.Add(i == Fault.Correct ? Def.Right : Wrong[NextWrong++]);
	}
	return Fault;
}

TArray<FSCRepairTask> FSCPitStop::PlanRepairs(const FSCDamageModel& Damage, int32 Seed)
{
	TArray<FSCRepairTask> Out;
	// Heavy jobs first: they matter most.
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (int32 i = 0; i < FSCDamageModel::NumSlots; ++i)
		{
			const ESCPartSlot Slot = static_cast<ESCPartSlot>(i);
			const FSCPartHealth& H = Damage.GetPart(Slot);
			if (!H.bPresent)
			{
				continue;
			}
			const bool bHeavy = H.IsDisabled();
			if (Pass == 0 && bHeavy)
			{
				FSCRepairTask& T = Out.AddDefaulted_GetRef();
				T.Slot = Slot;
				T.Depth = ESCRepairDepth::Heavy;
				T.WorkSeconds = HeavyWorkSeconds;
				T.RestoreTo = HeavyRestore;
				T.Fault = MakeFault(Slot, Seed * 31 + i);
			}
			else if (Pass == 1 && !bHeavy && H.Fraction() < LightJobBelow)
			{
				FSCRepairTask& T = Out.AddDefaulted_GetRef();
				T.Slot = Slot;
				T.Depth = ESCRepairDepth::Light;
				T.WorkSeconds = FMath::RoundToFloat(6.f + 14.f * (1.f - H.Fraction()));
				T.RestoreTo = 1.f;
				T.bDiagnosed = true;
			}
		}
	}
	return Out;
}

void FSCPitStop::Start(const FSCDamageModel& Damage, float Seconds, int32 Seed)
{
	Tasks = PlanRepairs(Damage, Seed);
	TimeLeft = Seconds;
	Working = INDEX_NONE;
	WorkDone = 0.f;
}

bool FSCPitStop::Tick(float Dt)
{
	if (IsOver())
	{
		return false;
	}
	TimeLeft = FMath::Max(0.f, TimeLeft - Dt);
	if (Tasks.IsValidIndex(Working))
	{
		WorkDone += Dt;
		if (WorkDone >= Tasks[Working].WorkSeconds)
		{
			Tasks[Working].bDone = true;
			Working = INDEX_NONE;
			WorkDone = 0.f;
		}
	}
	if (IsOver())
	{
		// Out of time: the job on the bench stays unfinished.
		Working = INDEX_NONE;
		return false;
	}
	return true;
}

bool FSCPitStop::StartWork(int32 TaskIndex)
{
	if (IsOver() || Working != INDEX_NONE || !Tasks.IsValidIndex(TaskIndex))
	{
		return false;
	}
	FSCRepairTask& T = Tasks[TaskIndex];
	if (T.bDone || !T.bDiagnosed)
	{
		return false;
	}
	Working = TaskIndex;
	WorkDone = 0.f;
	return true;
}

bool FSCPitStop::ChooseFix(int32 TaskIndex, int32 FixIndex)
{
	if (IsOver() || !Tasks.IsValidIndex(TaskIndex))
	{
		return false;
	}
	FSCRepairTask& T = Tasks[TaskIndex];
	if (T.Depth != ESCRepairDepth::Heavy || T.bDiagnosed || !T.Fault.Fixes.IsValidIndex(FixIndex) || T.WrongTries.Contains(FixIndex))
	{
		return false;
	}
	if (FixIndex != T.Fault.Correct)
	{
		T.WrongTries.Add(FixIndex);
		TimeLeft = FMath::Max(0.f, TimeLeft - WrongFixPenalty);
		return false;
	}
	T.bDiagnosed = true;
	StartWork(TaskIndex);
	return true;
}

void FSCPitStop::ApplyTo(FSCDamageModel& Damage) const
{
	for (const FSCRepairTask& T : Tasks)
	{
		if (T.bDone)
		{
			Damage.Repair(T.Slot, T.RestoreTo);
		}
	}
}

float FSCPitStop::GetWorkProgress() const
{
	return Tasks.IsValidIndex(Working) ? FMath::Clamp(WorkDone / FMath::Max(0.01f, Tasks[Working].WorkSeconds), 0.f, 1.f) : 0.f;
}

bool FSCPitStop::AllDone() const
{
	for (const FSCRepairTask& T : Tasks)
	{
		if (!T.bDone)
		{
			return false;
		}
	}
	return true;
}

#undef LOCTEXT_NAMESPACE
