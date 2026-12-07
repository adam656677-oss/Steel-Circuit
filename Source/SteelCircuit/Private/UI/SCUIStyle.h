#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Input/Reply.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SWidget.h"

/**
 * The Forged Voltage look for the bench screens: near-black steel panels, cyan for day and
 * information, magenta for night and danger, amber for heat and events.
 */
namespace SCUI
{
	// Palette
	FLinearColor Scrim();
	FLinearColor Panel();
	FLinearColor Card();
	FLinearColor CardHover();
	FLinearColor Text();
	FLinearColor Muted();
	FLinearColor Cyan();
	FLinearColor Magenta();
	FLinearColor Amber();
	FLinearColor Green();
	FLinearColor Violet();

	/** Cyan by day, magenta by night. */
	FLinearColor Accent(bool bNight);

	FSlateFontInfo Font(int32 Size, bool bBold = false);
	FSlateFontInfo Mono(int32 Size);

	const FSlateBrush* PanelBrush();
	const FSlateBrush* CardBrush();
	const FSlateBrush* SolidBrush();
	const FSlateBrush* RoundBrush();
	const FSlateBrush* CircleBrush();
	const FSlateBrush* OutlineBrush();

	const FButtonStyle& ButtonStyle();
	/** The highlighted look for the selected slot, block or tab. */
	const FButtonStyle& SelectedButtonStyle();
	/** Primary action: Apply, Run. */
	const FButtonStyle& PrimaryButtonStyle();

	TSharedRef<SWidget> Label(const TAttribute<FText>& InText, int32 Size = 14, const FLinearColor& Color = FLinearColor(0.90f, 0.92f, 0.95f, 1.f), bool bBold = false);

	/** A themed button with a text label. */
	TSharedRef<SWidget> Button(const TAttribute<FText>& InText, FOnClicked OnClicked, const TAttribute<bool>& Enabled = true,
		const FButtonStyle* Style = nullptr, int32 FontSize = 14);

	/** Section heading with a thin accent rule under it. */
	TSharedRef<SWidget> Heading(const FText& Text, const FLinearColor& Color);

	/** A horizontal meter, 0..1. */
	TSharedRef<SWidget> Meter(const TAttribute<float>& Fraction, const TAttribute<FSlateColor>& Color, float Height = 8.f);

	/** "−  value  +" for gamepad-friendly number editing. */
	TSharedRef<SWidget> Stepper(const TAttribute<FText>& Value, FOnClicked OnMinus, FOnClicked OnPlus);

	/** "◀  value  ▶" for choosing among options. */
	TSharedRef<SWidget> Chooser(const TAttribute<FText>& Value, FOnClicked OnPrevious, FOnClicked OnNext);

	/** Formats with one decimal place. */
	FText OneDp(float Value);
}
