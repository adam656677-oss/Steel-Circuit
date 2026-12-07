#pragma once

#include "Circuit/SCCircuitTypes.h"
#include "CoreMinimal.h"
#include "SCWiringEditor.generated.h"

/** Where a component sits on the wiring canvas, in 0..1 board coordinates. */
USTRUCT(BlueprintType)
struct STEELCIRCUIT_API FSCBoardPlacement
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Circuit")
	FName ComponentId;

	/** Centre of the component card. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Circuit")
	FVector2D Position = FVector2D(0.5, 0.5);
};

/** What the Hint button suggests next. */
struct STEELCIRCUIT_API FSCWiringHint
{
	/** True: remove Wire (it connects things that should not touch). False: add Wire. */
	bool bRemove = false;
	FSCWire Wire;
	FText Message;
};

/**
 * Everything the wiring bench does to a board: wires added and removed, undo, the live simulation,
 * hints toward a reference wiring, and the terminal layout that gamepad radial-select works on.
 * Pure logic, no widgets, so it is tested directly.
 */
USTRUCT(BlueprintType)
struct STEELCIRCUIT_API FSCWiringEditor
{
	GENERATED_BODY()

	/** The board being wired. */
	UPROPERTY()
	FSCCircuitBoard Board;

	/** A correct wiring of the same parts, used only for hints. Empty disables hints. */
	UPROPERTY()
	FSCCircuitBoard Reference;

	UPROPERTY()
	TArray<FSCBoardPlacement> Layout;

	/** Updated after every change. */
	UPROPERTY()
	FSCCircuitResult Result;

	/** First terminal picked when making a wire. */
	TOptional<FSCTerminal> Pending;

	/** Starts editing Board. A missing layout is generated. */
	void Begin(const FSCCircuitBoard& InBoard, const FSCCircuitBoard& InReference, const TArray<FSCBoardPlacement>& InLayout);

	/**
	 * Mouse click or gamepad A on a terminal. The first pick starts a wire, the second finishes it,
	 * picking the same terminal again cancels. Returns true if a wire was added.
	 */
	bool PickTerminal(const FSCTerminal& Terminal);

	/** Adds a wire unless it joins a terminal to itself or duplicates an existing wire. */
	bool AddWire(const FSCTerminal& A, const FSCTerminal& B);

	/** Removes every wire touching Terminal. Returns how many. */
	int32 RemoveWiresAt(const FSCTerminal& Terminal);

	bool RemoveWire(const FSCWire& Wire);

	void ClearWires();

	bool CanUndo() const { return UndoStack.Num() > 0; }
	bool Undo();

	/** True if A and B are joined by wires, directly or through other wires. */
	bool AreConnected(const FSCTerminal& A, const FSCTerminal& B) const;

	/** Number of wires on the terminal. */
	int32 WireCountAt(const FSCTerminal& Terminal) const;

	/** The next step toward the reference wiring, if hints are enabled and the board differs. */
	TOptional<FSCWiringHint> GetHint() const;

	/** Every terminal on the board, in layout order. */
	TArray<FSCTerminal> GetTerminals() const;

	/** Terminal position in 0..1 board coordinates: positive on the card's left, negative on its right. */
	FVector2D GetTerminalPosition(const FSCTerminal& Terminal) const;

	FVector2D GetComponentPosition(FName ComponentId) const;

	/**
	 * Gamepad radial select: the terminal that best lies in Direction (board space, +Y down) from From.
	 * Nearer and straighter wins; anything more than 75 degrees off is ignored.
	 */
	TOptional<FSCTerminal> FindTerminalInDirection(const FSCTerminal& From, const FVector2D& Direction) const;

	/** The terminal nearest Point (board space) within MaxDistance. */
	TOptional<FSCTerminal> FindTerminalNear(const FVector2D& Point, double MaxDistance) const;

	/** Half the width of a component card, in board units. Terminals sit at its edges. */
	static constexpr double CardHalfWidth = 0.07;

	/** Layout for the starter board's five parts. */
	static TArray<FSCBoardPlacement> MakeStarterLayout();

	/**
	 * The School League board: the ground returns are already wired, leaving the four supply wires
	 * (battery to fuse, fuse to each motor) for the player: "only 3 to 4 required wires" (GDD section 9).
	 */
	static FSCCircuitBoard MakeSchoolBoard();

	static bool SameTerminal(const FSCTerminal& A, const FSCTerminal& B) { return A.ComponentId == B.ComponentId && A.Pin == B.Pin; }
	static bool SameWire(const FSCWire& A, const FSCWire& B);

private:
	void Commit();
	void Resimulate();

	/** Union-find over a board's wires: terminal key to its root. */
	static TMap<FString, FString> ConnectivityOf(const FSCCircuitBoard& InBoard);
	static FString Key(const FSCTerminal& T);

	TArray<TArray<FSCWire>> UndoStack;
};
