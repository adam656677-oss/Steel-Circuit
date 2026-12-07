#include "UI/SSCWiringScreen.h"

#include "Circuit/SCWiringEditor.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "UI/SCUIStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Workshop/SCWorkshopSubsystem.h"

#define LOCTEXT_NAMESPACE "SCWiringScreen"

namespace
{
	constexpr float CardHeight = 78.f;
	constexpr float TerminalSize = 24.f;
	/** How close (board units) a click must be to a terminal. */
	constexpr double PickRadius = 0.035;

	FLinearColor WithAlpha(const FLinearColor& Color, float Alpha)
	{
		return FLinearColor(Color.R, Color.G, Color.B, Alpha);
	}

	FText ComponentTypeLabel(const FSCCircuitComponent& C)
	{
		switch (C.Type)
		{
		case ESCCircuitComponentType::Battery: return FText::Format(LOCTEXT("TypeBattery", "{0} V battery"), FText::AsNumber(FMath::RoundToInt(C.Voltage)));
		case ESCCircuitComponentType::Fuse: return FText::Format(LOCTEXT("TypeFuse", "{0} A fuse"), FText::AsNumber(FMath::RoundToInt(C.RatedCurrentAmps)));
		case ESCCircuitComponentType::DriveMotor: return LOCTEXT("TypeDrive", "Drive motor");
		case ESCCircuitComponentType::WeaponMotor: return LOCTEXT("TypeWeapon", "Weapon motor");
		case ESCCircuitComponentType::Sensor: return LOCTEXT("TypeSensor", "Sensor");
		default: return LOCTEXT("TypeResistor", "Resistor");
		}
	}

	/** A cubic curve sampled into points: wires leave each terminal sideways, away from its card. */
	TArray<FVector2f> WireCurve(const FVector2f& Start, float StartDir, const FVector2f& End, float EndDir)
	{
		const float Reach = FMath::Clamp(FVector2f::Distance(Start, End) * 0.45f, 40.f, 160.f);
		const FVector2f P1 = Start + FVector2f(StartDir * Reach, 0.f);
		const FVector2f P2 = End + FVector2f(EndDir * Reach, 0.f);
		TArray<FVector2f> Points;
		constexpr int32 Segments = 28;
		for (int32 i = 0; i <= Segments; ++i)
		{
			const float T = float(i) / Segments;
			const float U = 1.f - T;
			Points.Add(Start * (U * U * U) + P1 * (3.f * U * U * T) + P2 * (3.f * U * T * T) + End * (T * T * T));
		}
		return Points;
	}

	float PinDirection(ESCPin Pin)
	{
		return Pin == ESCPin::Positive ? -1.f : 1.f;
	}
}

// ---------------------------------------------------------------------------
// Canvas

void SSCWiringCanvas::Construct(const FArguments& InArgs, USCWorkshopSubsystem* InWorkshop)
{
	Workshop = InWorkshop;
	if (const FSCWiringEditor* Editor = GetEditor())
	{
		const TArray<FSCTerminal> Terminals = Editor->GetTerminals();
		if (Terminals.Num() > 0)
		{
			Cursor = Terminals[0];
		}
	}
}

FSCWiringEditor* SSCWiringCanvas::GetEditor() const
{
	USCWorkshopSubsystem* W = Workshop.Get();
	return W ? &W->GetWiringEditor() : nullptr;
}

void SSCWiringCanvas::Changed()
{
	if (USCWorkshopSubsystem* W = Workshop.Get())
	{
		W->CommitWiring();
	}
}

void SSCWiringCanvas::Undo()
{
	if (FSCWiringEditor* Editor = GetEditor())
	{
		if (Editor->Undo())
		{
			Changed();
		}
	}
}

void SSCWiringCanvas::Clear()
{
	if (FSCWiringEditor* Editor = GetEditor())
	{
		Editor->ClearWires();
		Changed();
	}
}

void SSCWiringCanvas::MoveCursor(const FVector2D& Direction)
{
	const FSCWiringEditor* Editor = GetEditor();
	if (!Editor)
	{
		return;
	}
	if (!Cursor.IsSet())
	{
		const TArray<FSCTerminal> Terminals = Editor->GetTerminals();
		if (Terminals.Num() > 0)
		{
			Cursor = Terminals[0];
		}
		return;
	}
	if (const TOptional<FSCTerminal> Next = Editor->FindTerminalInDirection(Cursor.GetValue(), Direction))
	{
		Cursor = Next;
	}
}

void SSCWiringCanvas::PickAtCursor()
{
	FSCWiringEditor* Editor = GetEditor();
	if (Editor && Cursor.IsSet() && Editor->PickTerminal(Cursor.GetValue()))
	{
		Changed();
	}
}

void SSCWiringCanvas::StripAtCursor()
{
	FSCWiringEditor* Editor = GetEditor();
	if (Editor && Cursor.IsSet() && Editor->RemoveWiresAt(Cursor.GetValue()) > 0)
	{
		Changed();
	}
}

FReply SSCWiringCanvas::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	FSCWiringEditor* Editor = GetEditor();
	if (!Editor)
	{
		return FReply::Unhandled();
	}
	const FVector2D Size = MyGeometry.GetLocalSize();
	const FVector2D Local = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
	const FVector2D Board(Local.X / FMath::Max(Size.X, 1.0), Local.Y / FMath::Max(Size.Y, 1.0));
	const TOptional<FSCTerminal> Hit = Editor->FindTerminalNear(Board, PickRadius);

	if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		if (Hit.IsSet())
		{
			Cursor = Hit;
			if (Editor->PickTerminal(Hit.GetValue()))
			{
				Changed();
			}
		}
		else
		{
			Editor->Pending.Reset();
		}
		return FReply::Handled().SetUserFocus(SharedThis(this), EFocusCause::Mouse);
	}
	if (MouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		Editor->Pending.Reset();
		if (Hit.IsSet() && Editor->RemoveWiresAt(Hit.GetValue()) > 0)
		{
			Changed();
		}
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SSCWiringCanvas::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	bMouseInside = true;
	MouseLocal = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
	const FVector2D Size = MyGeometry.GetLocalSize();
	if (const FSCWiringEditor* Editor = GetEditor())
	{
		Hovered = Editor->FindTerminalNear(FVector2D(MouseLocal.X / FMath::Max(Size.X, 1.0), MouseLocal.Y / FMath::Max(Size.Y, 1.0)), PickRadius);
	}
	return FReply::Unhandled();
}

void SSCWiringCanvas::OnMouseLeave(const FPointerEvent& MouseEvent)
{
	SLeafWidget::OnMouseLeave(MouseEvent);
	bMouseInside = false;
	Hovered.Reset();
}

FReply SSCWiringCanvas::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	bMouseInside = false;

	if (Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::W) { MoveCursor(FVector2D(0.0, -1.0)); return FReply::Handled(); }
	if (Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::S) { MoveCursor(FVector2D(0.0, 1.0)); return FReply::Handled(); }
	if (Key == EKeys::Left || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::A) { MoveCursor(FVector2D(-1.0, 0.0)); return FReply::Handled(); }
	if (Key == EKeys::Right || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::D) { MoveCursor(FVector2D(1.0, 0.0)); return FReply::Handled(); }

	if (SSCBenchScreen::IsAcceptKey(Key)) { PickAtCursor(); return FReply::Handled(); }
	if (Key == EKeys::Delete || Key == EKeys::BackSpace || Key == EKeys::Gamepad_FaceButton_Left) { StripAtCursor(); return FReply::Handled(); }
	if (Key == EKeys::H || Key == EKeys::Gamepad_FaceButton_Top) { ToggleHint(); return FReply::Handled(); }
	if (Key == EKeys::Z || Key == EKeys::Gamepad_LeftShoulder) { Undo(); return FReply::Handled(); }

	// Back cancels a half-made wire before it closes the screen.
	FSCWiringEditor* Editor = GetEditor();
	if (SSCBenchScreen::IsBackKey(Key) && Editor && Editor->Pending.IsSet())
	{
		Editor->Pending.Reset();
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SSCWiringCanvas::OnAnalogValueChanged(const FGeometry& MyGeometry, const FAnalogInputEvent& InAnalogInputEvent)
{
	const FKey Key = InAnalogInputEvent.GetKey();
	if (Key == EKeys::Gamepad_LeftX)
	{
		Stick.X = InAnalogInputEvent.GetAnalogValue();
	}
	else if (Key == EKeys::Gamepad_LeftY)
	{
		// Stick up is positive; the board's Y runs down.
		Stick.Y = -InAnalogInputEvent.GetAnalogValue();
	}
	else
	{
		return FReply::Unhandled();
	}

	// One flick, one jump: move when the stick passes 65%, re-arm when it settles under 30%.
	const double Magnitude = Stick.Size();
	if (!bStickLatched && Magnitude > 0.65)
	{
		bStickLatched = true;
		bMouseInside = false;
		MoveCursor(Stick);
	}
	else if (bStickLatched && Magnitude < 0.3)
	{
		bStickLatched = false;
	}
	return FReply::Handled();
}

int32 SSCWiringCanvas::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FSCWiringEditor* Editor = GetEditor();
	const USCWorkshopSubsystem* W = Workshop.Get();
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const FLinearColor Accent = SCUI::Accent(W && W->IsNightTrack());

	auto Box = [&](int32 Layer, const FVector2f& Pos, const FVector2f& BoxSize, const FSlateBrush* Brush, const FLinearColor& Tint)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(BoxSize, FSlateLayoutTransform(1.f, Pos)), Brush, ESlateDrawEffect::None, Tint);
	};
	const TSharedRef<FSlateFontMeasure> FontMeasure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	auto Text = [&](int32 Layer, const FVector2f& Centre, const FString& String, const FSlateFontInfo& Font, const FLinearColor& Color)
	{
		const FVector2D Measured = FontMeasure->Measure(String, Font);
		const FVector2f TextSize(float(Measured.X), float(Measured.Y));
		FSlateDrawElement::MakeText(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(1.f, Centre - TextSize * 0.5f)),
			String, Font, ESlateDrawEffect::None, Color);
	};

	// Board background and a faint grid.
	Box(LayerId, FVector2f::ZeroVector, FVector2f(float(Size.X), float(Size.Y)), SCUI::CardBrush(), FLinearColor::White);
	for (float X = 32.f; X < Size.X; X += 32.f)
	{
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(), { FVector2f(X, 0.f), FVector2f(X, float(Size.Y)) },
			ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, 0.025f), false, 1.f);
	}
	for (float Y = 32.f; Y < Size.Y; Y += 32.f)
	{
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(), { FVector2f(0.f, Y), FVector2f(float(Size.X), Y) },
			ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, 0.025f), false, 1.f);
	}

	if (!Editor)
	{
		return LayerId + 2;
	}

	const int32 WireLayer = LayerId + 2;
	const int32 CardLayer = LayerId + 4;
	const int32 TopLayer = LayerId + 7;

	// Wires, coloured by what they carry: supply red, return dark blue, anything else amber.
	const FSCCircuitComponent* Battery = Editor->Board.Components.FindByPredicate([](const FSCCircuitComponent& C) { return C.Type == ESCCircuitComponentType::Battery; });
	FSCTerminal BatteryPlus;
	FSCTerminal BatteryMinus;
	if (Battery)
	{
		BatteryPlus.ComponentId = Battery->Id;
		BatteryPlus.Pin = ESCPin::Positive;
		BatteryMinus.ComponentId = Battery->Id;
		BatteryMinus.Pin = ESCPin::Negative;
	}
	for (const FSCWire& Wire : Editor->Board.Wires)
	{
		FLinearColor Color = SCUI::Amber();
		if (Battery && Editor->AreConnected(Wire.A, BatteryPlus))
		{
			Color = FLinearColor(1.f, 0.22f, 0.16f);
		}
		else if (Battery && Editor->AreConnected(Wire.A, BatteryMinus))
		{
			Color = FLinearColor(0.32f, 0.42f, 0.62f);
		}
		const FVector2f A = ToLocal(Editor->GetTerminalPosition(Wire.A), Size);
		const FVector2f B = ToLocal(Editor->GetTerminalPosition(Wire.B), Size);
		TArray<FVector2f> Points = WireCurve(A, PinDirection(Wire.A.Pin), B, PinDirection(Wire.B.Pin));
		// A dark core under the colour reads as an insulated wire.
		FSlateDrawElement::MakeLines(OutDrawElements, WireLayer, AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.6f), true, 7.f);
		FSlateDrawElement::MakeLines(OutDrawElements, WireLayer + 1, AllottedGeometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Color, true, 4.f);
	}

	// Hint: the wire to add (cyan) or remove (magenta), drawn as a wide glow.
	if (bShowHint)
	{
		if (const TOptional<FSCWiringHint> Hint = Editor->GetHint())
		{
			const FSCWire& Wire = Hint->Wire;
			const FVector2f A = ToLocal(Editor->GetTerminalPosition(Wire.A), Size);
			const FVector2f B = ToLocal(Editor->GetTerminalPosition(Wire.B), Size);
			FSlateDrawElement::MakeLines(OutDrawElements, WireLayer + 1, AllottedGeometry.ToPaintGeometry(),
				WireCurve(A, PinDirection(Wire.A.Pin), B, PinDirection(Wire.B.Pin)), ESlateDrawEffect::None,
				WithAlpha(Hint->bRemove ? SCUI::Magenta() : SCUI::Cyan(), 0.45f), true, 12.f);
		}
	}

	// The wire being made follows the mouse, or the gamepad cursor.
	if (Editor->Pending.IsSet())
	{
		const FSCTerminal& From = Editor->Pending.GetValue();
		const FVector2f A = ToLocal(Editor->GetTerminalPosition(From), Size);
		FVector2f B = A;
		float EndDir = -PinDirection(From.Pin);
		if (bMouseInside)
		{
			B = FVector2f(float(MouseLocal.X), float(MouseLocal.Y));
		}
		else if (Cursor.IsSet())
		{
			B = ToLocal(Editor->GetTerminalPosition(Cursor.GetValue()), Size);
			EndDir = PinDirection(Cursor->Pin);
		}
		FSlateDrawElement::MakeLines(OutDrawElements, WireLayer + 1, AllottedGeometry.ToPaintGeometry(),
			WireCurve(A, PinDirection(From.Pin), B, EndDir), ESlateDrawEffect::None, WithAlpha(SCUI::Text(), 0.8f), true, 3.f);
	}

	// Component cards with live readings.
	const float CardWidth = float(FSCWiringEditor::CardHalfWidth * 2.0 * Size.X);
	for (const FSCCircuitComponent& Component : Editor->Board.Components)
	{
		const FVector2f Centre = ToLocal(Editor->GetComponentPosition(Component.Id), Size);
		const FVector2f TopLeft = Centre - FVector2f(CardWidth * 0.5f, CardHeight * 0.5f);
		const bool bProblem = Editor->Result.Diagnostics.ContainsByPredicate([&Component](const FSCCircuitDiagnostic& D)
		{
			return D.ComponentId == Component.Id && D.Severity == ESCDiagnosticSeverity::Blocking;
		});
		const FSCComponentReading* Reading = Editor->Result.FindReading(Component.Id);

		Box(CardLayer, TopLeft, FVector2f(CardWidth, CardHeight), SCUI::RoundBrush(), FLinearColor(0.045f, 0.05f, 0.065f, 1.f));
		Box(CardLayer + 1, TopLeft, FVector2f(CardWidth, CardHeight), SCUI::OutlineBrush(), WithAlpha(bProblem ? SCUI::Magenta() : Accent, bProblem ? 0.9f : 0.35f));

		Text(CardLayer + 2, Centre + FVector2f(0.f, -20.f), Component.Id.ToString(), SCUI::Font(13, true), SCUI::Text());
		Text(CardLayer + 2, Centre + FVector2f(0.f, 0.f), ComponentTypeLabel(Component).ToString(), SCUI::Font(10), SCUI::Muted());

		FString ReadingText;
		FLinearColor ReadingColor = Accent;
		if (Reading && Reading->bBlown)
		{
			ReadingText = TEXT("BLOWN");
			ReadingColor = SCUI::Magenta();
		}
		else if (Reading && Reading->bConnected)
		{
			ReadingText = FString::Printf(TEXT("%.1f V   %.1f A"), Reading->VoltageAcross, Reading->CurrentAmps);
			ReadingColor = Reading->bReversed ? SCUI::Magenta() : Accent;
		}
		else
		{
			ReadingText = TEXT("not connected");
			ReadingColor = SCUI::Muted();
		}
		Text(CardLayer + 2, Centre + FVector2f(0.f, 21.f), ReadingText, SCUI::Font(11, true), ReadingColor);
	}

	// Terminals: red plus, black minus, with a ring on the cursor and on the pending end.
	for (const FSCTerminal& Terminal : Editor->GetTerminals())
	{
		const FVector2f Pos = ToLocal(Editor->GetTerminalPosition(Terminal), Size);
		const bool bPlus = Terminal.Pin == ESCPin::Positive;
		const FVector2f Half(TerminalSize * 0.5f, TerminalSize * 0.5f);

		Box(TopLayer, Pos - Half, FVector2f(TerminalSize, TerminalSize), SCUI::CircleBrush(),
			bPlus ? FLinearColor(0.85f, 0.12f, 0.1f) : FLinearColor(0.06f, 0.06f, 0.07f));
		Box(TopLayer + 1, Pos - Half, FVector2f(TerminalSize, TerminalSize), SCUI::OutlineBrush(), FLinearColor(1.f, 1.f, 1.f, 0.6f));
		Text(TopLayer + 2, Pos, bPlus ? TEXT("+") : TEXT("-"), SCUI::Font(13, true), FLinearColor::White);

		const bool bIsCursor = Cursor.IsSet() && FSCWiringEditor::SameTerminal(Cursor.GetValue(), Terminal) && !bMouseInside;
		const bool bIsHovered = Hovered.IsSet() && FSCWiringEditor::SameTerminal(Hovered.GetValue(), Terminal);
		const bool bIsPending = Editor->Pending.IsSet() && FSCWiringEditor::SameTerminal(Editor->Pending.GetValue(), Terminal);
		if (bIsCursor || bIsHovered || bIsPending)
		{
			const float Ring = TerminalSize + 14.f;
			Box(TopLayer + 3, Pos - FVector2f(Ring * 0.5f, Ring * 0.5f), FVector2f(Ring, Ring), SCUI::OutlineBrush(), bIsPending ? SCUI::Amber() : Accent);
		}
	}

	return TopLayer + 4;
}

// ---------------------------------------------------------------------------
// Screen

void SSCWiringScreen::Construct(const FArguments& InArgs, USCWorkshopSubsystem* InWorkshop)
{
	InitBench(InWorkshop, ESCBench::Wiring);
	if (InWorkshop)
	{
		InWorkshop->BeginWiring();
	}

	TSharedRef<SWidget> Body = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(0.68f).Padding(0.f, 0.f, 18.f, 0.f)
		[
			SAssignNew(Canvas, SSCWiringCanvas, InWorkshop)
		]
		+ SHorizontalBox::Slot().FillWidth(0.32f)
		[
			MakeSidePanel()
		];

	ChildSlot
	[
		MakeFrame(LOCTEXT("Title", "WIRING BENCH"), Body,
			LOCTEXT("Controls", "Mouse: click a terminal, then another, to run a wire. Right-click strips a terminal.   Gamepad: stick or D-pad picks a terminal, A connects, X strips, Y hint, LB undo, B leave."))
	];
}

const FSCCircuitResult* SSCWiringScreen::GetResult() const
{
	USCWorkshopSubsystem* W = Workshop.Get();
	return W ? &W->GetWiringEditor().Result : nullptr;
}

TSharedRef<SWidget> SSCWiringScreen::MakeSidePanel()
{
	auto Percent = [](float Fraction) { return FText::Format(LOCTEXT("Percent", "{0}%"), FText::AsNumber(FMath::RoundToInt(Fraction * 100.f))); };
	const bool bHints = Workshop.IsValid() && Workshop->AreWiringHintsEnabled();

	return SNew(SBorder)
		.BorderImage(SCUI::CardBrush())
		.Padding(18.f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				SNew(SVerticalBox)

				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Font(SCUI::Font(26, true))
					.Text_Lambda([this]()
					{
						const FSCCircuitResult* R = GetResult();
						return R && R->bBattleReady ? LOCTEXT("Ready", "BATTLE READY") : LOCTEXT("NotReady", "NOT READY");
					})
					.ColorAndOpacity_Lambda([this]()
					{
						const FSCCircuitResult* R = GetResult();
						return FSlateColor(R && R->bBattleReady ? SCUI::Green() : SCUI::Magenta());
					})
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 14.f)
				[
					SCUI::Label(LOCTEXT("ReadyNote", "Battle unlocks when nothing below is red."), 12, SCUI::Muted())
				]

				// Power to each system
				+ SVerticalBox::Slot().AutoHeight()
				[
					SCUI::Heading(LOCTEXT("PowerHeading", "WHERE THE POWER GOES"), GetAccent())
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)[SCUI::Label(LOCTEXT("Drive", "Drive"), 13, SCUI::Muted(), true)]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(STextBlock).Font(SCUI::Font(14, true)).ColorAndOpacity(SCUI::Text())
						.Text_Lambda([this, Percent]() { const FSCCircuitResult* R = GetResult(); return Percent(R ? R->DrivePowerFraction : 0.f); })
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 10.f)
				[
					SCUI::Meter(TAttribute<float>::CreateLambda([this]() { const FSCCircuitResult* R = GetResult(); return R ? R->DrivePowerFraction : 0.f; }), FSlateColor(SCUI::Cyan()))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)[SCUI::Label(LOCTEXT("Weapon", "Weapon"), 13, SCUI::Muted(), true)]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(STextBlock).Font(SCUI::Font(14, true)).ColorAndOpacity(SCUI::Text())
						.Text_Lambda([this, Percent]() { const FSCCircuitResult* R = GetResult(); return Percent(R ? R->WeaponPowerFraction : 0.f); })
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 10.f)
				[
					SCUI::Meter(TAttribute<float>::CreateLambda([this]() { const FSCCircuitResult* R = GetResult(); return R ? R->WeaponPowerFraction : 0.f; }), FSlateColor(SCUI::Magenta()))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 16.f)
				[
					SNew(STextBlock).Font(SCUI::Font(13)).ColorAndOpacity(SCUI::Text()).AutoWrapText(true)
					.Text_Lambda([this]()
					{
						const FSCCircuitResult* R = GetResult();
						if (!R)
						{
							return FText::GetEmpty();
						}
						return FText::Format(LOCTEXT("Numbers", "Battery current {0} A\nFuse headroom {1}x (more is cooler running and a safer Overcharge)"),
							SCUI::OneDp(R->BatteryCurrentAmps), SCUI::OneDp(R->FuseHeadroom));
					})
				]

				// Diagnostics, blocking first
				+ SVerticalBox::Slot().AutoHeight()
				[
					SCUI::Heading(LOCTEXT("DiagHeading", "DIAGNOSTICS"), GetAccent())
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(SCUI::Font(14, true)).ColorAndOpacity(SCUI::Magenta()).AutoWrapText(true)
					.Text_Lambda([this]()
					{
						TArray<FString> Lines;
						if (const FSCCircuitResult* R = GetResult())
						{
							for (const FSCCircuitDiagnostic& D : R->Diagnostics)
							{
								if (D.Severity == ESCDiagnosticSeverity::Blocking)
								{
									Lines.Add(TEXT("! ") + D.Message.ToString());
								}
							}
						}
						return FText::FromString(FString::Join(Lines, TEXT("\n\n")));
					})
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
				[
					SNew(STextBlock).Font(SCUI::Font(13)).ColorAndOpacity(SCUI::Amber()).AutoWrapText(true)
					.Text_Lambda([this]()
					{
						TArray<FString> Lines;
						if (const FSCCircuitResult* R = GetResult())
						{
							for (const FSCCircuitDiagnostic& D : R->Diagnostics)
							{
								if (D.Severity == ESCDiagnosticSeverity::Warning)
								{
									Lines.Add(TEXT("- ") + D.Message.ToString());
								}
							}
							if (R->Diagnostics.Num() == 0)
							{
								Lines.Add(LOCTEXT("AllClear", "All clear.").ToString());
							}
						}
						return FText::FromString(FString::Join(Lines, TEXT("\n\n")));
					})
				]

				// Hint text
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 16.f, 0.f, 0.f)
				[
					SNew(STextBlock).Font(SCUI::Font(14, true)).ColorAndOpacity(SCUI::Cyan()).AutoWrapText(true)
					.Visibility_Lambda([this]() { return Canvas.IsValid() && Canvas->IsHintShown() ? EVisibility::Visible : EVisibility::Collapsed; })
					.Text_Lambda([this]()
					{
						USCWorkshopSubsystem* W = Workshop.Get();
						const TOptional<FSCWiringHint> Hint = W ? W->GetWiringEditor().GetHint() : TOptional<FSCWiringHint>();
						return Hint.IsSet() ? Hint->Message : LOCTEXT("NoHint", "Nothing to fix: this matches a good wiring.");
					})
				]

				// Buttons
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 18.f, 0.f, 0.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
					[
						SNew(SBox)
						.Visibility(bHints ? EVisibility::Visible : EVisibility::Collapsed)
						[
							SCUI::Button(LOCTEXT("Hint", "Hint (Y)"), FOnClicked::CreateLambda([this]()
							{
								if (Canvas.IsValid())
								{
									Canvas->ToggleHint();
								}
								return FReply::Handled();
							}))
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
					[
						SCUI::Button(LOCTEXT("Undo", "Undo (LB)"), FOnClicked::CreateLambda([this]()
						{
							if (Canvas.IsValid())
							{
								Canvas->Undo();
							}
							return FReply::Handled();
						}),
						TAttribute<bool>::CreateLambda([this]() { USCWorkshopSubsystem* W = Workshop.Get(); return W && W->GetWiringEditor().CanUndo(); }))
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SCUI::Button(LOCTEXT("Clear", "Clear wires"), FOnClicked::CreateLambda([this]()
						{
							if (Canvas.IsValid())
							{
								Canvas->Clear();
							}
							return FReply::Handled();
						}))
					]
				]
			]
		];
}

#undef LOCTEXT_NAMESPACE
