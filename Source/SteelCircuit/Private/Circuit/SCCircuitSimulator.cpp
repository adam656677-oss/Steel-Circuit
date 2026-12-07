#include "Circuit/SCCircuitSimulator.h"

#define LOCTEXT_NAMESPACE "SCCircuit"

FSCCircuitComponent FSCCircuitComponent::MakeBattery(FName InId, float InVoltage, float InternalOhms)
{
	FSCCircuitComponent C;
	C.Id = InId;
	C.Type = ESCCircuitComponentType::Battery;
	C.Voltage = InVoltage;
	C.ResistanceOhms = InternalOhms;
	C.RatedVoltage = InVoltage;
	return C;
}

FSCCircuitComponent FSCCircuitComponent::MakeFuse(FName InId, float RatingAmps)
{
	FSCCircuitComponent C;
	C.Id = InId;
	C.Type = ESCCircuitComponentType::Fuse;
	C.ResistanceOhms = 0.01f;
	C.RatedCurrentAmps = RatingAmps;
	return C;
}

FSCCircuitComponent FSCCircuitComponent::MakeLoad(FName InId, ESCCircuitComponentType InType, float Ohms, float InRatedVoltage)
{
	FSCCircuitComponent C;
	C.Id = InId;
	C.Type = InType;
	C.ResistanceOhms = Ohms;
	C.RatedVoltage = InRatedVoltage;
	return C;
}

FSCWire FSCWire::Connect(FName ComponentA, ESCPin PinA, FName ComponentB, ESCPin PinB)
{
	FSCWire Wire;
	Wire.A.ComponentId = ComponentA;
	Wire.A.Pin = PinA;
	Wire.B.ComponentId = ComponentB;
	Wire.B.Pin = PinB;
	return Wire;
}

namespace SCCircuit
{
	constexpr double MinResistance = 1e-4;
	/** Tiny conductance from every node to ground so unconnected pieces do not make the matrix singular. */
	constexpr double LeakConductance = 1e-9;
	constexpr double ZeroCurrent = 1e-3;
	constexpr double ReverseVolts = -0.05;

	bool IsLoad(ESCCircuitComponentType Type)
	{
		return Type == ESCCircuitComponentType::DriveMotor || Type == ESCCircuitComponentType::WeaponMotor
			|| Type == ESCCircuitComponentType::Sensor || Type == ESCCircuitComponentType::Resistor;
	}

	bool IsMotor(ESCCircuitComponentType Type)
	{
		return Type == ESCCircuitComponentType::DriveMotor || Type == ESCCircuitComponentType::WeaponMotor;
	}

	int32 TerminalIndex(int32 ComponentIndex, ESCPin Pin)
	{
		return ComponentIndex * 2 + (Pin == ESCPin::Positive ? 0 : 1);
	}

	struct FUnionFind
	{
		TArray<int32> Parent;

		explicit FUnionFind(int32 Count)
		{
			Parent.SetNumUninitialized(Count);
			for (int32 I = 0; I < Count; ++I)
			{
				Parent[I] = I;
			}
		}

		int32 Find(int32 X)
		{
			while (Parent[X] != X)
			{
				Parent[X] = Parent[Parent[X]];
				X = Parent[X];
			}
			return X;
		}

		void Union(int32 A, int32 B)
		{
			Parent[Find(A)] = Find(B);
		}
	};

	/** Gaussian elimination with partial pivoting. A is N x N row-major; the answer replaces B. */
	bool SolveLinearSystem(TArray<double>& A, TArray<double>& B, int32 N)
	{
		for (int32 Col = 0; Col < N; ++Col)
		{
			int32 Pivot = Col;
			for (int32 Row = Col + 1; Row < N; ++Row)
			{
				if (FMath::Abs(A[Row * N + Col]) > FMath::Abs(A[Pivot * N + Col]))
				{
					Pivot = Row;
				}
			}
			if (FMath::Abs(A[Pivot * N + Col]) < 1e-15)
			{
				return false;
			}
			if (Pivot != Col)
			{
				for (int32 K = 0; K < N; ++K)
				{
					Swap(A[Col * N + K], A[Pivot * N + K]);
				}
				Swap(B[Col], B[Pivot]);
			}
			for (int32 Row = Col + 1; Row < N; ++Row)
			{
				const double Factor = A[Row * N + Col] / A[Col * N + Col];
				if (Factor == 0.0)
				{
					continue;
				}
				for (int32 K = Col; K < N; ++K)
				{
					A[Row * N + K] -= Factor * A[Col * N + K];
				}
				B[Row] -= Factor * B[Col];
			}
		}
		for (int32 Row = N - 1; Row >= 0; --Row)
		{
			double Sum = B[Row];
			for (int32 K = Row + 1; K < N; ++K)
			{
				Sum -= A[Row * N + K] * B[K];
			}
			B[Row] = Sum / A[Row * N + Row];
		}
		return true;
	}

	/** Board topology resolved once; solved again each time a fuse blows. */
	struct FNetwork
	{
		const TArray<FSCCircuitComponent>& Components;
		TArray<int32> TerminalNode;   // node index per terminal, INDEX_NONE for ground
		TArray<bool> TerminalWired;
		int32 NodeCount = 0;

		explicit FNetwork(const TArray<FSCCircuitComponent>& InComponents)
			: Components(InComponents)
		{
		}

		double Conductance(int32 ComponentIndex) const
		{
			return 1.0 / FMath::Max<double>(Components[ComponentIndex].ResistanceOhms, MinResistance);
		}

		/** Returns the voltage at every terminal. */
		TArray<double> Solve(const TSet<int32>& BlownFuses) const
		{
			TArray<double> Matrix;
			Matrix.SetNumZeroed(NodeCount * NodeCount);
			TArray<double> Rhs;
			Rhs.SetNumZeroed(NodeCount);

			auto Stamp = [&](int32 NodeA, int32 NodeB, double G)
			{
				if (NodeA != INDEX_NONE) { Matrix[NodeA * NodeCount + NodeA] += G; }
				if (NodeB != INDEX_NONE) { Matrix[NodeB * NodeCount + NodeB] += G; }
				if (NodeA != INDEX_NONE && NodeB != INDEX_NONE)
				{
					Matrix[NodeA * NodeCount + NodeB] -= G;
					Matrix[NodeB * NodeCount + NodeA] -= G;
				}
			};

			for (int32 C = 0; C < Components.Num(); ++C)
			{
				const FSCCircuitComponent& Comp = Components[C];
				if (Comp.Type == ESCCircuitComponentType::Fuse && BlownFuses.Contains(C))
				{
					continue;
				}
				const int32 Pos = TerminalNode[TerminalIndex(C, ESCPin::Positive)];
				const int32 Neg = TerminalNode[TerminalIndex(C, ESCPin::Negative)];
				const double G = Conductance(C);
				Stamp(Pos, Neg, G);

				if (Comp.Type == ESCCircuitComponentType::Battery)
				{
					// Norton equivalent: a source pushing V/R amps out of the positive terminal.
					const double SourceAmps = Comp.Voltage * G;
					if (Pos != INDEX_NONE) { Rhs[Pos] += SourceAmps; }
					if (Neg != INDEX_NONE) { Rhs[Neg] -= SourceAmps; }
				}
			}
			for (int32 Node = 0; Node < NodeCount; ++Node)
			{
				Matrix[Node * NodeCount + Node] += LeakConductance;
			}

			TArray<double> TerminalVolts;
			TerminalVolts.SetNumZeroed(TerminalNode.Num());
			if (NodeCount > 0 && SolveLinearSystem(Matrix, Rhs, NodeCount))
			{
				for (int32 T = 0; T < TerminalNode.Num(); ++T)
				{
					TerminalVolts[T] = TerminalNode[T] == INDEX_NONE ? 0.0 : Rhs[TerminalNode[T]];
				}
			}
			return TerminalVolts;
		}

		double VoltageAcross(const TArray<double>& Volts, int32 C) const
		{
			return Volts[TerminalIndex(C, ESCPin::Positive)] - Volts[TerminalIndex(C, ESCPin::Negative)];
		}

		/** Current from positive to negative terminal (for a battery: current it delivers to the circuit). */
		double Current(const TArray<double>& Volts, int32 C, const TSet<int32>& BlownFuses) const
		{
			const FSCCircuitComponent& Comp = Components[C];
			if (Comp.Type == ESCCircuitComponentType::Fuse && BlownFuses.Contains(C))
			{
				return 0.0;
			}
			const double V = VoltageAcross(Volts, C);
			if (Comp.Type == ESCCircuitComponentType::Battery)
			{
				return (Comp.Voltage - V) * Conductance(C);
			}
			return V * Conductance(C);
		}
	};

	FSCCircuitDiagnostic MakeDiagnostic(ESCCircuitIssue Issue, ESCDiagnosticSeverity Severity, FName ComponentId, FText Message)
	{
		FSCCircuitDiagnostic D;
		D.Issue = Issue;
		D.Severity = Severity;
		D.ComponentId = ComponentId;
		D.Message = MoveTemp(Message);
		return D;
	}

	FText OneDecimal(double Value)
	{
		FNumberFormattingOptions Options;
		Options.MinimumFractionalDigits = 1;
		Options.MaximumFractionalDigits = 1;
		return FText::AsNumber(Value, &Options);
	}
}

FSCCircuitResult USCCircuitSimulator::Simulate(const FSCCircuitBoard& Board)
{
	using namespace SCCircuit;

	FSCCircuitResult Result;
	const TArray<FSCCircuitComponent>& Components = Board.Components;

	TMap<FName, int32> IndexById;
	for (int32 C = 0; C < Components.Num(); ++C)
	{
		IndexById.FindOrAdd(Components[C].Id, C);
	}

	const int32 BatteryIndex = Components.IndexOfByPredicate([](const FSCCircuitComponent& C) { return C.Type == ESCCircuitComponentType::Battery; });
	if (BatteryIndex == INDEX_NONE)
	{
		Result.Diagnostics.Add(MakeDiagnostic(ESCCircuitIssue::NoBattery, ESCDiagnosticSeverity::Blocking, NAME_None,
			LOCTEXT("NoBattery", "There is no battery on the board. Nothing can run without a power source.")));
		return Result;
	}

	// Wires merge terminals into nodes.
	FNetwork Network(Components);
	const int32 TerminalCount = Components.Num() * 2;
	FUnionFind Nodes(TerminalCount);
	Network.TerminalWired.SetNumZeroed(TerminalCount);
	for (const FSCWire& Wire : Board.Wires)
	{
		const int32* A = IndexById.Find(Wire.A.ComponentId);
		const int32* B = IndexById.Find(Wire.B.ComponentId);
		if (!A || !B)
		{
			continue;
		}
		const int32 TA = TerminalIndex(*A, Wire.A.Pin);
		const int32 TB = TerminalIndex(*B, Wire.B.Pin);
		Network.TerminalWired[TA] = true;
		Network.TerminalWired[TB] = true;
		Nodes.Union(TA, TB);
	}

	// The first battery's negative terminal is ground (0 V).
	const int32 GroundRoot = Nodes.Find(TerminalIndex(BatteryIndex, ESCPin::Negative));
	TMap<int32, int32> NodeByRoot;
	Network.TerminalNode.Init(INDEX_NONE, TerminalCount);
	for (int32 T = 0; T < TerminalCount; ++T)
	{
		const int32 Root = Nodes.Find(T);
		if (Root == GroundRoot)
		{
			continue;
		}
		int32* Existing = NodeByRoot.Find(Root);
		Network.TerminalNode[T] = Existing ? *Existing : NodeByRoot.Add(Root, Network.NodeCount++);
	}

	// First solve, with every fuse intact: this is the moment a short would do its damage.
	TSet<int32> BlownFuses;
	TMap<int32, double> BlowCurrent;
	TArray<double> Volts = Network.Solve(BlownFuses);

	{
		const double BatteryVolts = Network.VoltageAcross(Volts, BatteryIndex);
		const double BatteryAmps = Network.Current(Volts, BatteryIndex, BlownFuses);
		if (BatteryAmps > ZeroCurrent && BatteryVolts / BatteryAmps < ShortThresholdOhms)
		{
			Result.Diagnostics.Add(MakeDiagnostic(ESCCircuitIssue::ShortCircuit, ESCDiagnosticSeverity::Blocking, Components[BatteryIndex].Id,
				FText::Format(LOCTEXT("Short", "Short circuit: current runs from the battery's + side back to its - side without passing through a motor. {0} A is flowing."),
					OneDecimal(BatteryAmps))));
		}
	}

	// Blow every overloaded fuse, re-solve, repeat until stable.
	for (int32 Pass = 0; Pass < Components.Num(); ++Pass)
	{
		bool bChanged = false;
		for (int32 C = 0; C < Components.Num(); ++C)
		{
			const FSCCircuitComponent& Comp = Components[C];
			if (Comp.Type != ESCCircuitComponentType::Fuse || Comp.RatedCurrentAmps <= 0.f || BlownFuses.Contains(C))
			{
				continue;
			}
			const double Amps = FMath::Abs(Network.Current(Volts, C, BlownFuses));
			if (Amps > Comp.RatedCurrentAmps)
			{
				BlownFuses.Add(C);
				BlowCurrent.Add(C, Amps);
				bChanged = true;
			}
		}
		if (!bChanged)
		{
			break;
		}
		Volts = Network.Solve(BlownFuses);
	}

	// Readings and per-component diagnostics.
	const bool bAnyFuse = Components.ContainsByPredicate([](const FSCCircuitComponent& C) { return C.Type == ESCCircuitComponentType::Fuse; });
	double DriveSum = 0.0, WeaponSum = 0.0;
	int32 DriveCount = 0, WeaponCount = 0;
	double Headroom = TNumericLimits<double>::Max();
	bool bHeadroomSet = false;

	for (int32 C = 0; C < Components.Num(); ++C)
	{
		const FSCCircuitComponent& Comp = Components[C];
		FSCComponentReading& Reading = Result.Readings.AddDefaulted_GetRef();
		Reading.Id = Comp.Id;
		Reading.bConnected = Network.TerminalWired[TerminalIndex(C, ESCPin::Positive)] && Network.TerminalWired[TerminalIndex(C, ESCPin::Negative)];
		const double V = Network.VoltageAcross(Volts, C);
		const double I = Network.Current(Volts, C, BlownFuses);
		Reading.VoltageAcross = static_cast<float>(V);
		Reading.CurrentAmps = static_cast<float>(I);
		Reading.PowerWatts = static_cast<float>(FMath::Abs(V * I));
		Reading.bBlown = BlownFuses.Contains(C);

		if (Comp.Type == ESCCircuitComponentType::Battery)
		{
			continue;
		}

		if (Comp.Type == ESCCircuitComponentType::Fuse)
		{
			if (Reading.bBlown)
			{
				Result.Diagnostics.Add(MakeDiagnostic(ESCCircuitIssue::FuseBlown, ESCDiagnosticSeverity::Blocking, Comp.Id,
					FText::Format(LOCTEXT("FuseBlown", "Fuse {0} blew: {1} A tried to flow through a {2} A fuse. Find what is drawing too much current, then replace the fuse."),
						FText::FromName(Comp.Id), OneDecimal(BlowCurrent.FindRef(C)), OneDecimal(Comp.RatedCurrentAmps))));
			}
			else if (Comp.RatedCurrentAmps > 0.f && FMath::Abs(I) > ZeroCurrent)
			{
				Headroom = FMath::Min(Headroom, Comp.RatedCurrentAmps / FMath::Abs(I));
				bHeadroomSet = true;
			}
			continue;
		}

		if (!IsLoad(Comp.Type))
		{
			continue;
		}

		Reading.bReversed = V < ReverseVolts;
		const double Rated = FMath::Max<double>(Comp.RatedVoltage, 0.1);
		Reading.PowerFraction = Reading.bReversed ? 0.f : static_cast<float>(FMath::Square(V / Rated));

		if (Comp.Type == ESCCircuitComponentType::DriveMotor) { DriveSum += Reading.PowerFraction; ++DriveCount; }
		if (Comp.Type == ESCCircuitComponentType::WeaponMotor) { WeaponSum += Reading.PowerFraction; ++WeaponCount; }

		// A blown fuse already explains why every load is dark; do not bury it under a pile of "no power" messages.
		if (BlownFuses.Num() > 0)
		{
			continue;
		}

		const ESCDiagnosticSeverity OpenSeverity = IsMotor(Comp.Type) ? ESCDiagnosticSeverity::Blocking : ESCDiagnosticSeverity::Warning;
		if (!Reading.bConnected)
		{
			Result.Diagnostics.Add(MakeDiagnostic(ESCCircuitIssue::OpenCircuit, OpenSeverity, Comp.Id,
				FText::Format(LOCTEXT("Unwired", "{0} has a terminal with no wire. Current needs a complete loop: out of the battery's +, through the part, and back to -."),
					FText::FromName(Comp.Id))));
		}
		else if (Reading.bReversed)
		{
			Result.Diagnostics.Add(MakeDiagnostic(ESCCircuitIssue::ReversedPolarity, ESCDiagnosticSeverity::Blocking, Comp.Id,
				FText::Format(LOCTEXT("Reversed", "{0} is wired backwards: its + terminal is at a lower voltage than its - terminal, so the motor would spin the wrong way. Swap its two wires."),
					FText::FromName(Comp.Id))));
		}
		else if (FMath::Abs(I) < ZeroCurrent)
		{
			Result.Diagnostics.Add(MakeDiagnostic(ESCCircuitIssue::OpenCircuit, OpenSeverity, Comp.Id,
				FText::Format(LOCTEXT("NoPath", "{0} is wired, but there is no complete path from the battery's + through it and back to -."),
					FText::FromName(Comp.Id))));
		}
		else if (Reading.PowerFraction < UndervoltFraction)
		{
			Result.Diagnostics.Add(MakeDiagnostic(ESCCircuitIssue::Undervoltage, ESCDiagnosticSeverity::Warning, Comp.Id,
				FText::Format(LOCTEXT("Undervolt", "{0} only gets {1} V of its {2} V, so it runs at {3}% power. Parts in series share the voltage; wire it in parallel to give it the full battery."),
					FText::FromName(Comp.Id), OneDecimal(V), OneDecimal(Rated), FText::AsNumber(FMath::RoundToInt(Reading.PowerFraction * 100.f)))));
		}
		else if (Reading.PowerFraction > OvervoltFraction)
		{
			Result.Diagnostics.Add(MakeDiagnostic(ESCCircuitIssue::Overvoltage, ESCDiagnosticSeverity::Warning, Comp.Id,
				FText::Format(LOCTEXT("Overvolt", "{0} gets {1} V but is rated for {2} V. It will hit hard and overheat fast."),
					FText::FromName(Comp.Id), OneDecimal(V), OneDecimal(Rated))));
		}
	}

	if (!bAnyFuse)
	{
		Result.Diagnostics.Add(MakeDiagnostic(ESCCircuitIssue::NoFuse, ESCDiagnosticSeverity::Warning, NAME_None,
			LOCTEXT("NoFuse", "No fuse. The bot will run, but one bad hit could short the battery and wreck the board. Add a fuse between the battery's + and the motors.")));
	}

	Result.BatteryCurrentAmps = static_cast<float>(Network.Current(Volts, BatteryIndex, BlownFuses));
	Result.DrivePowerFraction = DriveCount > 0 ? static_cast<float>(DriveSum / DriveCount) : 0.f;
	Result.WeaponPowerFraction = WeaponCount > 0 ? static_cast<float>(WeaponSum / WeaponCount) : 0.f;
	Result.FuseHeadroom = bHeadroomSet ? static_cast<float>(FMath::Min(Headroom, 10.0)) : 0.f;
	Result.bBattleReady = !Result.Diagnostics.ContainsByPredicate([](const FSCCircuitDiagnostic& D) { return D.Severity == ESCDiagnosticSeverity::Blocking; });
	return Result;
}

FSCCircuitBoard USCCircuitSimulator::MakeUnwiredStarterBoard()
{
	FSCCircuitBoard Board;
	Board.Components.Add(FSCCircuitComponent::MakeBattery(TEXT("Battery"), 12.f, 0.05f));
	Board.Components.Add(FSCCircuitComponent::MakeFuse(TEXT("MainFuse"), 30.f));
	Board.Components.Add(FSCCircuitComponent::MakeLoad(TEXT("LeftDrive"), ESCCircuitComponentType::DriveMotor, 2.f, 12.f));
	Board.Components.Add(FSCCircuitComponent::MakeLoad(TEXT("RightDrive"), ESCCircuitComponentType::DriveMotor, 2.f, 12.f));
	Board.Components.Add(FSCCircuitComponent::MakeLoad(TEXT("Weapon"), ESCCircuitComponentType::WeaponMotor, 1.5f, 12.f));
	return Board;
}

FSCCircuitBoard USCCircuitSimulator::MakeStarterBoard()
{
	FSCCircuitBoard Board = MakeUnwiredStarterBoard();
	Board.Wires.Add(FSCWire::Connect(TEXT("Battery"), ESCPin::Positive, TEXT("MainFuse"), ESCPin::Positive));
	for (const TCHAR* Load : { TEXT("LeftDrive"), TEXT("RightDrive"), TEXT("Weapon") })
	{
		Board.Wires.Add(FSCWire::Connect(TEXT("MainFuse"), ESCPin::Negative, Load, ESCPin::Positive));
		Board.Wires.Add(FSCWire::Connect(Load, ESCPin::Negative, TEXT("Battery"), ESCPin::Negative));
	}
	return Board;
}

#undef LOCTEXT_NAMESPACE
