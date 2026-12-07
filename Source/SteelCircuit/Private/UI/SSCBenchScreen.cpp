#include "UI/SSCBenchScreen.h"

#include "Framework/Application/SlateApplication.h"
#include "UI/SCUIStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Workshop/SCWorkshopSubsystem.h"

#define LOCTEXT_NAMESPACE "SCBenchScreen"

SSCBenchScreen::~SSCBenchScreen()
{
	if (USCWorkshopSubsystem* W = Workshop.Get())
	{
		W->OnChanged.Remove(ChangedHandle);
	}
}

void SSCBenchScreen::InitBench(USCWorkshopSubsystem* InWorkshop, ESCBench InBench)
{
	Workshop = InWorkshop;
	Bench = InBench;
	if (InWorkshop)
	{
		// A weak binding: a change after this widget is gone does nothing.
		ChangedHandle = InWorkshop->OnChanged.AddSP(this, &SSCBenchScreen::OnWorkshopChanged);
	}
}

bool SSCBenchScreen::IsBackKey(const FKey& Key)
{
	return Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right;
}

bool SSCBenchScreen::IsAcceptKey(const FKey& Key)
{
	return Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom;
}

FReply SSCBenchScreen::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (IsBackKey(InKeyEvent.GetKey()))
	{
		OnCloseRequested.ExecuteIfBound();
		return FReply::Handled();
	}
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}

void SSCBenchScreen::Focus(const TSharedPtr<SWidget>& Widget)
{
	if (Widget.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetAllUserFocus(Widget, EFocusCause::SetDirectly);
	}
}

bool SSCBenchScreen::IsNight() const
{
	const USCWorkshopSubsystem* W = Workshop.Get();
	return W && W->IsNightTrack();
}

FLinearColor SSCBenchScreen::SCUI_AccentFor(bool bNight)
{
	return SCUI::Accent(bNight);
}

EVisibility SSCBenchScreen::GetCoachVisibility() const
{
	const USCWorkshopSubsystem* W = Workshop.Get();
	return W && (W->GetActiveTutorial(Bench) || W->GetJustFinishedTutorial(Bench)) ? EVisibility::Visible : EVisibility::Collapsed;
}

FText SSCBenchScreen::GetCoachName() const
{
	const USCWorkshopSubsystem* W = Workshop.Get();
	if (!W)
	{
		return FText::GetEmpty();
	}
	const FSCTutorial* Tutorial = W->GetActiveTutorial(Bench);
	Tutorial = Tutorial ? Tutorial : W->GetJustFinishedTutorial(Bench);
	return Tutorial ? FText::Format(LOCTEXT("CoachName", "{0}  /  {1}"), Tutorial->Coach, Tutorial->Title) : FText::GetEmpty();
}

FText SSCBenchScreen::GetCoachLine() const
{
	const USCWorkshopSubsystem* W = Workshop.Get();
	if (!W)
	{
		return FText::GetEmpty();
	}
	if (const FSCTutorial* Tutorial = W->GetActiveTutorial(Bench))
	{
		const int32 Step = W->GetTutorialStep(*Tutorial);
		return Tutorial->Steps.IsValidIndex(Step) ? Tutorial->Steps[Step].Text : Tutorial->Outro;
	}
	const FSCTutorial* Finished = W->GetJustFinishedTutorial(Bench);
	return Finished ? Finished->Outro : FText::GetEmpty();
}

FText SSCBenchScreen::GetCoachProgress() const
{
	const USCWorkshopSubsystem* W = Workshop.Get();
	const FSCTutorial* Tutorial = W ? W->GetActiveTutorial(Bench) : nullptr;
	if (!Tutorial)
	{
		return LOCTEXT("CoachDone", "DONE");
	}
	return FText::Format(LOCTEXT("CoachProgress", "STEP {0} / {1}"),
		FMath::Min(W->GetTutorialStep(*Tutorial) + 1, Tutorial->Steps.Num()), Tutorial->Steps.Num());
}

FText SSCBenchScreen::GetBotName() const
{
	const USCWorkshopSubsystem* W = Workshop.Get();
	if (!W)
	{
		return FText::GetEmpty();
	}
	return FText::Format(W->IsNightTrack() ? LOCTEXT("BotNight", "ADAM'S BOT: {0}  /  NEON LEAGUE") : LOCTEXT("BotDay", "ANDREW'S BOT: {0}  /  SCHOOL LEAGUE"),
		W->GetActiveBot().Nickname);
}

TSharedRef<SWidget> SSCBenchScreen::MakeFrame(const FText& Title, TSharedRef<SWidget> Body, const FText& Controls)
{
	const FLinearColor Accent = GetAccent();

	return SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(SCUI::SolidBrush())
			.ColorAndOpacity(SCUI::Scrim())
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		.Padding(48.f, 36.f)
		[
			SNew(SBorder)
			.BorderImage(SCUI::PanelBrush())
			.Padding(24.f)
			[
				SNew(SVerticalBox)

				// Title bar
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(Title)
						.Font(SCUI::Font(26, true))
						.ColorAndOpacity(Accent)
					]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(20.f, 6.f, 0.f, 0.f)
					[
						SNew(STextBlock)
						.Text(this, &SSCBenchScreen::GetBotName)
						.Font(SCUI::Font(12, true))
						.ColorAndOpacity(SCUI::Muted())
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SCUI::Button(LOCTEXT("Close", "Done  (Esc / B)"), FOnClicked::CreateLambda([this]()
						{
							OnCloseRequested.ExecuteIfBound();
							return FReply::Handled();
						}))
					]
				]

				// Tutorial coach
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 14.f)
				[
					SNew(SBorder)
					.Visibility(this, &SSCBenchScreen::GetCoachVisibility)
					.BorderImage(SCUI::CardBrush())
					.Padding(FMargin(16.f, 12.f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 14.f, 0.f)
						[
							SNew(SBox)
							.WidthOverride(4.f)
							[
								SNew(SImage).Image(SCUI::RoundBrush()).ColorAndOpacity(SCUI::Amber())
							]
						]
						+ SHorizontalBox::Slot().FillWidth(1.f)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().FillWidth(1.f)
								[
									SNew(STextBlock)
									.Text(this, &SSCBenchScreen::GetCoachName)
									.Font(SCUI::Font(13, true))
									.ColorAndOpacity(SCUI::Amber())
								]
								+ SHorizontalBox::Slot().AutoWidth()
								[
									SNew(STextBlock)
									.Text(this, &SSCBenchScreen::GetCoachProgress)
									.Font(SCUI::Font(11, true))
									.ColorAndOpacity(SCUI::Muted())
								]
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
							[
								SNew(STextBlock)
								.Text(this, &SSCBenchScreen::GetCoachLine)
								.Font(SCUI::Font(16))
								.ColorAndOpacity(SCUI::Text())
								.AutoWrapText(true)
							]
						]
					]
				]

				// Bench
				+ SVerticalBox::Slot().FillHeight(1.f)
				[
					Body
				]

				// Controls
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Text(Controls)
					.Font(SCUI::Font(11))
					.ColorAndOpacity(SCUI::Muted())
				]
			]
		];
}

#undef LOCTEXT_NAMESPACE
