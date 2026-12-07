#pragma once

#include "Circuit/SCCircuitTypes.h"
#include "CoreMinimal.h"
#include "UI/SSCBenchScreen.h"
#include "Widgets/SLeafWidget.h"

struct FSCWiringEditor;

/**
 * The wiring board, drawn by hand: component cards, red and black terminals, curved wires.
 * Mouse: click a terminal, then another, to run a wire; right-click a terminal to strip it.
 * Gamepad: the left stick or D-pad jumps to the terminal in that direction (radial select),
 * A picks it, X strips it, Y shows a hint, LB undoes.
 */
class SSCWiringCanvas : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SSCWiringCanvas) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, USCWorkshopSubsystem* InWorkshop);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(900.0, 560.0); }

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnMouseLeave(const FPointerEvent& MouseEvent) override;
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply OnAnalogValueChanged(const FGeometry& MyGeometry, const FAnalogInputEvent& InAnalogInputEvent) override;

	void ToggleHint() { bShowHint = !bShowHint; }
	bool IsHintShown() const { return bShowHint; }
	void Undo();
	void Clear();

private:
	FSCWiringEditor* GetEditor() const;
	void Changed();
	void MoveCursor(const FVector2D& Direction);
	void PickAtCursor();
	void StripAtCursor();

	/** Board space (0..1) to the canvas's local pixels. */
	static FVector2f ToLocal(const FVector2D& Board, const FVector2D& Size) { return FVector2f(float(Board.X * Size.X), float(Board.Y * Size.Y)); }

	TWeakObjectPtr<USCWorkshopSubsystem> Workshop;
	TOptional<FSCTerminal> Cursor;
	TOptional<FSCTerminal> Hovered;
	FVector2D MouseLocal = FVector2D::ZeroVector;
	bool bMouseInside = false;
	bool bShowHint = false;

	FVector2D Stick = FVector2D::ZeroVector;
	bool bStickLatched = false;
};

/** Wiring bench (GDD section 9): the canvas, the live diagnostic panel and the board's numbers. */
class SSCWiringScreen : public SSCBenchScreen
{
public:
	SLATE_BEGIN_ARGS(SSCWiringScreen) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, USCWorkshopSubsystem* InWorkshop);

	virtual TSharedPtr<SWidget> GetInitialFocus() const override { return Canvas; }

private:
	TSharedRef<SWidget> MakeSidePanel();
	const FSCCircuitResult* GetResult() const;

	TSharedPtr<SSCWiringCanvas> Canvas;
};
