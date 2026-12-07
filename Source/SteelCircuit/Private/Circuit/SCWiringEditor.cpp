#include "Circuit/SCWiringEditor.h"

#include "Circuit/SCCircuitSimulator.h"

#define LOCTEXT_NAMESPACE "SCWiringEditor"

namespace
{
	constexpr int32 MaxUndo = 64;

	FText TerminalLabel(const FSCTerminal& T)
	{
		return FText::Format(LOCTEXT("TerminalLabel", "{0} {1}"), FText::FromName(T.ComponentId),
			T.Pin == ESCPin::Positive ? LOCTEXT("PinPlus", "+") : LOCTEXT("PinMinus", "-"));
	}

	FString FindRoot(TMap<FString, FString>& Parent, const FString& Key)
	{
		FString Root = Key;
		while (const FString* Up = Parent.Find(Root))
		{
			if (*Up == Root)
			{
				break;
			}
			Root = *Up;
		}
		// Path compression keeps repeated lookups cheap on big boards.
		FString Walk = Key;
		while (Walk != Root)
		{
			FString& Up = Parent.FindOrAdd(Walk);
			const FString Next = Up;
			Up = Root;
			Walk = Next;
		}
		return Root;
	}
}

FString FSCWiringEditor::Key(const FSCTerminal& T)
{
	return FString::Printf(TEXT("%s:%d"), *T.ComponentId.ToString(), static_cast<int32>(T.Pin));
}

bool FSCWiringEditor::SameWire(const FSCWire& A, const FSCWire& B)
{
	return (SameTerminal(A.A, B.A) && SameTerminal(A.B, B.B)) || (SameTerminal(A.A, B.B) && SameTerminal(A.B, B.A));
}

TMap<FString, FString> FSCWiringEditor::ConnectivityOf(const FSCCircuitBoard& InBoard)
{
	TMap<FString, FString> Parent;
	for (const FSCWire& Wire : InBoard.Wires)
	{
		const FString A = Key(Wire.A);
		const FString B = Key(Wire.B);
		Parent.FindOrAdd(A, A);
		Parent.FindOrAdd(B, B);
		const FString RootA = FindRoot(Parent, A);
		const FString RootB = FindRoot(Parent, B);
		if (RootA != RootB)
		{
			Parent[RootA] = RootB;
		}
	}
	// Flatten so every entry points straight at its root.
	TArray<FString> Keys;
	Parent.GetKeys(Keys);
	for (const FString& K : Keys)
	{
		Parent[K] = FindRoot(Parent, K);
	}
	return Parent;
}

void FSCWiringEditor::Begin(const FSCCircuitBoard& InBoard, const FSCCircuitBoard& InReference, const TArray<FSCBoardPlacement>& InLayout)
{
	Board = InBoard;
	Reference = InReference;
	Layout = InLayout;
	Pending.Reset();
	UndoStack.Reset();

	// Any component without a placement goes into a tidy grid on the right.
	int32 Extra = 0;
	for (const FSCCircuitComponent& Component : Board.Components)
	{
		if (!Layout.ContainsByPredicate([&Component](const FSCBoardPlacement& P) { return P.ComponentId == Component.Id; }))
		{
			FSCBoardPlacement Placement;
			Placement.ComponentId = Component.Id;
			Placement.Position = FVector2D(0.2 + 0.3 * (Extra % 3), 0.2 + 0.3 * (Extra / 3));
			Layout.Add(Placement);
			++Extra;
		}
	}
	Resimulate();
}

void FSCWiringEditor::Resimulate()
{
	Result = USCCircuitSimulator::Simulate(Board);
}

void FSCWiringEditor::Commit()
{
	Resimulate();
}

bool FSCWiringEditor::PickTerminal(const FSCTerminal& Terminal)
{
	if (!Pending.IsSet())
	{
		Pending = Terminal;
		return false;
	}
	const FSCTerminal First = Pending.GetValue();
	Pending.Reset();
	if (SameTerminal(First, Terminal))
	{
		return false;
	}
	return AddWire(First, Terminal);
}

bool FSCWiringEditor::AddWire(const FSCTerminal& A, const FSCTerminal& B)
{
	if (SameTerminal(A, B))
	{
		return false;
	}
	FSCWire Wire;
	Wire.A = A;
	Wire.B = B;
	if (Board.Wires.ContainsByPredicate([&Wire](const FSCWire& W) { return SameWire(W, Wire); }))
	{
		return false;
	}
	UndoStack.Push(Board.Wires);
	if (UndoStack.Num() > MaxUndo)
	{
		UndoStack.RemoveAt(0);
	}
	Board.Wires.Add(Wire);
	Commit();
	return true;
}

int32 FSCWiringEditor::RemoveWiresAt(const FSCTerminal& Terminal)
{
	const TArray<FSCWire> Before = Board.Wires;
	const int32 Removed = Board.Wires.RemoveAll([&Terminal](const FSCWire& W) { return SameTerminal(W.A, Terminal) || SameTerminal(W.B, Terminal); });
	if (Removed > 0)
	{
		UndoStack.Push(Before);
		Commit();
	}
	return Removed;
}

bool FSCWiringEditor::RemoveWire(const FSCWire& Wire)
{
	const TArray<FSCWire> Before = Board.Wires;
	if (Board.Wires.RemoveAll([&Wire](const FSCWire& W) { return SameWire(W, Wire); }) == 0)
	{
		return false;
	}
	UndoStack.Push(Before);
	Commit();
	return true;
}

void FSCWiringEditor::ClearWires()
{
	if (Board.Wires.Num() == 0)
	{
		return;
	}
	UndoStack.Push(Board.Wires);
	Board.Wires.Reset();
	Pending.Reset();
	Commit();
}

bool FSCWiringEditor::Undo()
{
	if (UndoStack.Num() == 0)
	{
		return false;
	}
	Board.Wires = UndoStack.Pop();
	Pending.Reset();
	Commit();
	return true;
}

bool FSCWiringEditor::AreConnected(const FSCTerminal& A, const FSCTerminal& B) const
{
	if (SameTerminal(A, B))
	{
		return true;
	}
	const TMap<FString, FString> Roots = ConnectivityOf(Board);
	const FString* RootA = Roots.Find(Key(A));
	const FString* RootB = Roots.Find(Key(B));
	return RootA && RootB && *RootA == *RootB;
}

int32 FSCWiringEditor::WireCountAt(const FSCTerminal& Terminal) const
{
	int32 Count = 0;
	for (const FSCWire& W : Board.Wires)
	{
		Count += (SameTerminal(W.A, Terminal) ? 1 : 0) + (SameTerminal(W.B, Terminal) ? 1 : 0);
	}
	return Count;
}

TOptional<FSCWiringHint> FSCWiringEditor::GetHint() const
{
	if (Reference.Components.Num() == 0)
	{
		return {};
	}

	const TMap<FString, FString> RefRoots = ConnectivityOf(Reference);
	auto ConnectedInReference = [&RefRoots](const FSCTerminal& A, const FSCTerminal& B)
	{
		if (SameTerminal(A, B))
		{
			return true;
		}
		const FString* RootA = RefRoots.Find(Key(A));
		const FString* RootB = RefRoots.Find(Key(B));
		return RootA && RootB && *RootA == *RootB;
	};
	auto OnBoard = [this](const FSCTerminal& T)
	{
		return Board.Components.ContainsByPredicate([&T](const FSCCircuitComponent& C) { return C.Id == T.ComponentId; });
	};

	// Wrong wires first: nothing else reads right while two points that must stay apart are joined.
	for (const FSCWire& Wire : Board.Wires)
	{
		if (!ConnectedInReference(Wire.A, Wire.B))
		{
			FSCWiringHint Hint;
			Hint.bRemove = true;
			Hint.Wire = Wire;
			Hint.Message = FText::Format(LOCTEXT("HintRemove", "The wire from {0} to {1} joins two points that shouldn't touch. Take it off."),
				TerminalLabel(Wire.A), TerminalLabel(Wire.B));
			return Hint;
		}
	}

	for (const FSCWire& Wire : Reference.Wires)
	{
		if (OnBoard(Wire.A) && OnBoard(Wire.B) && !AreConnected(Wire.A, Wire.B))
		{
			FSCWiringHint Hint;
			Hint.Wire = Wire;
			Hint.Message = FText::Format(LOCTEXT("HintAdd", "Run a wire from {0} to {1}."), TerminalLabel(Wire.A), TerminalLabel(Wire.B));
			return Hint;
		}
	}
	return {};
}

TArray<FSCTerminal> FSCWiringEditor::GetTerminals() const
{
	TArray<FSCTerminal> Terminals;
	for (const FSCBoardPlacement& Placement : Layout)
	{
		if (!Board.Components.ContainsByPredicate([&Placement](const FSCCircuitComponent& C) { return C.Id == Placement.ComponentId; }))
		{
			continue;
		}
		for (const ESCPin Pin : { ESCPin::Positive, ESCPin::Negative })
		{
			FSCTerminal T;
			T.ComponentId = Placement.ComponentId;
			T.Pin = Pin;
			Terminals.Add(T);
		}
	}
	return Terminals;
}

FVector2D FSCWiringEditor::GetComponentPosition(FName ComponentId) const
{
	const FSCBoardPlacement* Placement = Layout.FindByPredicate([ComponentId](const FSCBoardPlacement& P) { return P.ComponentId == ComponentId; });
	return Placement ? Placement->Position : FVector2D(0.5, 0.5);
}

FVector2D FSCWiringEditor::GetTerminalPosition(const FSCTerminal& Terminal) const
{
	const FVector2D Centre = GetComponentPosition(Terminal.ComponentId);
	return Centre + FVector2D(Terminal.Pin == ESCPin::Positive ? -CardHalfWidth : CardHalfWidth, 0.0);
}

TOptional<FSCTerminal> FSCWiringEditor::FindTerminalInDirection(const FSCTerminal& From, const FVector2D& Direction) const
{
	if (Direction.IsNearlyZero())
	{
		return {};
	}
	const FVector2D Dir = Direction.GetSafeNormal();
	const FVector2D Origin = GetTerminalPosition(From);
	const double MinCos = FMath::Cos(FMath::DegreesToRadians(75.0));

	TOptional<FSCTerminal> Best;
	double BestScore = TNumericLimits<double>::Max();
	for (const FSCTerminal& T : GetTerminals())
	{
		if (SameTerminal(T, From))
		{
			continue;
		}
		const FVector2D Offset = GetTerminalPosition(T) - Origin;
		const double Distance = Offset.Size();
		if (Distance < UE_KINDA_SMALL_NUMBER)
		{
			continue;
		}
		const double Cos = FVector2D::DotProduct(Offset / Distance, Dir);
		if (Cos < MinCos)
		{
			continue;
		}
		const double Score = Distance * (1.0 + 2.0 * (1.0 - Cos));
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = T;
		}
	}
	return Best;
}

TOptional<FSCTerminal> FSCWiringEditor::FindTerminalNear(const FVector2D& Point, double MaxDistance) const
{
	TOptional<FSCTerminal> Best;
	double BestDistance = MaxDistance;
	for (const FSCTerminal& T : GetTerminals())
	{
		const double Distance = FVector2D::Distance(GetTerminalPosition(T), Point);
		if (Distance <= BestDistance)
		{
			BestDistance = Distance;
			Best = T;
		}
	}
	return Best;
}

TArray<FSCBoardPlacement> FSCWiringEditor::MakeStarterLayout()
{
	auto Place = [](const TCHAR* Id, double X, double Y)
	{
		FSCBoardPlacement P;
		P.ComponentId = Id;
		P.Position = FVector2D(X, Y);
		return P;
	};
	return {
		Place(TEXT("Battery"), 0.14, 0.55),
		Place(TEXT("MainFuse"), 0.42, 0.18),
		Place(TEXT("LeftDrive"), 0.78, 0.22),
		Place(TEXT("RightDrive"), 0.78, 0.52),
		Place(TEXT("Weapon"), 0.78, 0.82),
	};
}

FSCCircuitBoard FSCWiringEditor::MakeSchoolBoard()
{
	FSCCircuitBoard Board = USCCircuitSimulator::MakeUnwiredStarterBoard();
	for (const TCHAR* Load : { TEXT("LeftDrive"), TEXT("RightDrive"), TEXT("Weapon") })
	{
		Board.Wires.Add(FSCWire::Connect(Load, ESCPin::Negative, TEXT("Battery"), ESCPin::Negative));
	}
	return Board;
}

#undef LOCTEXT_NAMESPACE
