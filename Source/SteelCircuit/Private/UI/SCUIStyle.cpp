#include "UI/SCUIStyle.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

FLinearColor SCUI::Scrim() { return FLinearColor(0.f, 0.f, 0.f, 0.55f); }
FLinearColor SCUI::Panel() { return FLinearColor(0.010f, 0.012f, 0.018f, 0.96f); }
FLinearColor SCUI::Card() { return FLinearColor(0.030f, 0.034f, 0.046f, 1.f); }
FLinearColor SCUI::CardHover() { return FLinearColor(0.055f, 0.065f, 0.085f, 1.f); }
FLinearColor SCUI::Text() { return FLinearColor(0.90f, 0.92f, 0.95f, 1.f); }
FLinearColor SCUI::Muted() { return FLinearColor(0.42f, 0.46f, 0.52f, 1.f); }
FLinearColor SCUI::Cyan() { return FLinearColor(0.15f, 0.85f, 1.f, 1.f); }
FLinearColor SCUI::Magenta() { return FLinearColor(1.f, 0.10f, 0.62f, 1.f); }
FLinearColor SCUI::Amber() { return FLinearColor(1.f, 0.62f, 0.08f, 1.f); }
FLinearColor SCUI::Green() { return FLinearColor(0.25f, 1.f, 0.45f, 1.f); }
FLinearColor SCUI::Violet() { return FLinearColor(0.62f, 0.42f, 1.f, 1.f); }

FLinearColor SCUI::Accent(bool bNight)
{
	return bNight ? Magenta() : Cyan();
}

FSlateFontInfo SCUI::Font(int32 Size, bool bBold)
{
	return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
}

FSlateFontInfo SCUI::Mono(int32 Size)
{
	return FCoreStyle::GetDefaultFontStyle("Mono", Size);
}

const FSlateBrush* SCUI::PanelBrush()
{
	static const FSlateRoundedBoxBrush Brush(Panel(), 12.f, FLinearColor(0.15f, 0.85f, 1.f, 0.22f), 1.f);
	return &Brush;
}

const FSlateBrush* SCUI::CardBrush()
{
	static const FSlateRoundedBoxBrush Brush(Card(), 8.f, FLinearColor(1.f, 1.f, 1.f, 0.05f), 1.f);
	return &Brush;
}

const FSlateBrush* SCUI::SolidBrush()
{
	static const FSlateColorBrush Brush(FLinearColor::White);
	return &Brush;
}

const FSlateBrush* SCUI::RoundBrush()
{
	static const FSlateRoundedBoxBrush Brush(FLinearColor::White, 4.f);
	return &Brush;
}

const FSlateBrush* SCUI::CircleBrush()
{
	static const FSlateRoundedBoxBrush Brush(FLinearColor::White, 64.f);
	return &Brush;
}

const FSlateBrush* SCUI::OutlineBrush()
{
	static const FSlateRoundedBoxBrush Brush(FLinearColor::Transparent, 8.f, FLinearColor::White, 2.f);
	return &Brush;
}

namespace
{
	FButtonStyle MakeButtonStyle(const FLinearColor& Normal, const FLinearColor& Hovered, const FLinearColor& Outline)
	{
		FButtonStyle Style;
		Style.SetNormal(FSlateRoundedBoxBrush(Normal, 6.f, Outline, 1.f));
		Style.SetHovered(FSlateRoundedBoxBrush(Hovered, 6.f, SCUI::Cyan(), 1.f));
		Style.SetPressed(FSlateRoundedBoxBrush(Hovered * 0.8f, 6.f, SCUI::Cyan(), 2.f));
		Style.SetDisabled(FSlateRoundedBoxBrush(FLinearColor(0.02f, 0.02f, 0.025f, 1.f), 6.f, FLinearColor(1.f, 1.f, 1.f, 0.03f), 1.f));
		Style.SetNormalPadding(FMargin(12.f, 7.f));
		Style.SetPressedPadding(FMargin(12.f, 8.f, 12.f, 6.f));
		return Style;
	}
}

const FButtonStyle& SCUI::ButtonStyle()
{
	static const FButtonStyle Style = MakeButtonStyle(Card(), CardHover(), FLinearColor(1.f, 1.f, 1.f, 0.07f));
	return Style;
}

const FButtonStyle& SCUI::SelectedButtonStyle()
{
	static const FButtonStyle Style = MakeButtonStyle(FLinearColor(0.02f, 0.16f, 0.21f, 1.f), FLinearColor(0.03f, 0.22f, 0.28f, 1.f), Cyan());
	return Style;
}

const FButtonStyle& SCUI::PrimaryButtonStyle()
{
	static const FButtonStyle Style = MakeButtonStyle(FLinearColor(0.02f, 0.30f, 0.38f, 1.f), FLinearColor(0.03f, 0.40f, 0.50f, 1.f), Cyan());
	return Style;
}

TSharedRef<SWidget> SCUI::Label(const TAttribute<FText>& InText, int32 Size, const FLinearColor& Color, bool bBold)
{
	return SNew(STextBlock)
		.Text(InText)
		.Font(Font(Size, bBold))
		.ColorAndOpacity(Color)
		.AutoWrapText(true);
}

TSharedRef<SWidget> SCUI::Button(const TAttribute<FText>& InText, FOnClicked OnClicked, const TAttribute<bool>& Enabled, const FButtonStyle* Style, int32 FontSize)
{
	return SNew(SButton)
		.ButtonStyle(Style ? Style : &ButtonStyle())
		.IsEnabled(Enabled)
		.OnClicked(OnClicked)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(InText)
			.Font(Font(FontSize, true))
			.ColorAndOpacity(Text())
		];
}

TSharedRef<SWidget> SCUI::Heading(const FText& InText, const FLinearColor& Color)
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock)
			.Text(InText)
			.Font(Font(13, true))
			.ColorAndOpacity(Color)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 8.f)
		[
			SNew(SBox)
			.HeightOverride(1.f)
			[
				SNew(SImage)
				.Image(SolidBrush())
				.ColorAndOpacity(FLinearColor(Color.R, Color.G, Color.B, 0.35f))
			]
		];
}

TSharedRef<SWidget> SCUI::Meter(const TAttribute<float>& Fraction, const TAttribute<FSlateColor>& Color, float Height)
{
	static const FProgressBarStyle Style = FProgressBarStyle()
		.SetBackgroundImage(FSlateRoundedBoxBrush(FLinearColor(1.f, 1.f, 1.f, 0.06f), 4.f))
		.SetFillImage(FSlateRoundedBoxBrush(FLinearColor::White, 4.f))
		.SetMarqueeImage(FSlateRoundedBoxBrush(FLinearColor::White, 4.f));

	return SNew(SBox)
		.HeightOverride(Height)
		[
			SNew(SProgressBar)
			.Style(&Style)
			.Percent(TAttribute<TOptional<float>>::CreateLambda([Fraction]() { return TOptional<float>(FMath::Clamp(Fraction.Get(), 0.f, 1.f)); }))
			.FillColorAndOpacity(Color)
		];
}

TSharedRef<SWidget> SCUI::Stepper(const TAttribute<FText>& Value, FOnClicked OnMinus, FOnClicked OnPlus)
{
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[
			Button(FText::FromString(TEXT("-")), OnMinus)
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f)
		[
			SNew(SBox)
			.MinDesiredWidth(56.f)
			.HAlign(HAlign_Center)
			[
				SNew(STextBlock).Text(Value).Font(Font(14, true)).ColorAndOpacity(Text())
			]
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			Button(FText::FromString(TEXT("+")), OnPlus)
		];
}

TSharedRef<SWidget> SCUI::Chooser(const TAttribute<FText>& Value, FOnClicked OnPrevious, FOnClicked OnNext)
{
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[
			Button(FText::FromString(TEXT("<")), OnPrevious)
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f)
		[
			SNew(SBox)
			.MinDesiredWidth(150.f)
			.HAlign(HAlign_Center)
			[
				SNew(STextBlock).Text(Value).Font(Font(14, true)).ColorAndOpacity(Text())
			]
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			Button(FText::FromString(TEXT(">")), OnNext)
		];
}

FText SCUI::OneDp(float Value)
{
	FNumberFormattingOptions Options;
	Options.MinimumFractionalDigits = 1;
	Options.MaximumFractionalDigits = 1;
	return FText::AsNumber(Value, &Options);
}
