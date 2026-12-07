#include "UI/SSCCodingScreen.h"

#include "Coding/SCAssistCode.h"
#include "Coding/SCAssistRuntime.h"
#include "UI/SCUIStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Workshop/SCTutorial.h"
#include "Workshop/SCWorkshopSubsystem.h"

#define LOCTEXT_NAMESPACE "SCCodingScreen"

namespace
{
	constexpr int32 NumEvents = int32(ESCAssistEvent::EnemyClose) + 1;
	constexpr int32 NumActions = int32(ESCAssistAction::Wait) + 1;
	constexpr int32 NumSensors = int32(ESCAssistSensor::Speed) + 1;
	constexpr int32 NumOps = int32(ESCCompareOp::NotEqual) + 1;

	/** Seconds the Run button simulates. */
	constexpr float TestSeconds = 5.f;
	constexpr float IndentPerLevel = 22.f;

	template <typename TEnum>
	TEnum CycleEnum(TEnum Value, int32 Direction, int32 Count)
	{
		return static_cast<TEnum>((int32(Value) + Direction + Count) % Count);
	}

	FLinearColor KindColor(const FSCAssistBlock& Block)
	{
		switch (Block.Kind)
		{
		case ESCBlockKind::Event: return SCUI::Amber();
		case ESCBlockKind::Action: return Block.Action == ESCAssistAction::Wait ? SCUI::Muted() : SCUI::Cyan();
		default: return SCUI::Violet();
		}
	}

	FText Num(float Value)
	{
		return FText::FromString(FSCAssistCode::FormatNumber(Value));
	}

	/** The last block of the If / Else / Repeat chain that starts at Index (its End), or Index itself. */
	int32 ChainEnd(const FSCAssistStructure& S, int32 Index)
	{
		int32 Current = Index;
		for (int32 Guard = 0; Guard < 4 && S.Match.IsValidIndex(Current); ++Guard)
		{
			const int32 Next = S.Match[Current];
			if (Next == INDEX_NONE || Next <= Current)
			{
				break;
			}
			Current = Next;
		}
		return Current;
	}
}

void SSCCodingScreen::Construct(const FArguments& InArgs, USCWorkshopSubsystem* InWorkshop)
{
	InitBench(InWorkshop, ESCBench::Coding);
	if (InWorkshop)
	{
		Program = InWorkshop->GetActiveBot().Program;
	}

	// A hot weapon is the first thing Jay teaches, so start the test panel there.
	TestEvent = ESCAssistEvent::HeatCritical;
	TestSensors.Heat = 95.f;
	TestSensors.ImpactForce = 40.f;

	TSharedRef<SWidget> Body = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(0.2f).Padding(0.f, 0.f, 14.f, 0.f)
		[
			MakePalette()
		]
		+ SHorizontalBox::Slot().FillWidth(0.42f).Padding(0.f, 0.f, 14.f, 0.f)
		[
			MakeProgramColumn()
		]
		+ SHorizontalBox::Slot().FillWidth(0.38f)
		[
			MakeCodeColumn()
		];

	ChildSlot
	[
		MakeFrame(LOCTEXT("Title", "CODING BENCH"), Body,
			LOCTEXT("Controls", "Pick a block on the left to add it under the selected block. Select a block to change it.   Delete / gamepad X removes, gamepad Y runs the test, B leaves (or cancels code editing)."))
	];

	RebuildBlocks();
	RebuildCode();
	RebuildParams();
}

// ---------------------------------------------------------------------------
// Panels

TSharedRef<SWidget> SSCCodingScreen::MakePalette()
{
	TSharedRef<SVerticalBox> List = SNew(SVerticalBox);

	List->AddSlot().AutoHeight()[SCUI::Heading(LOCTEXT("EventsHeading", "WHEN..."), SCUI::Amber())];
	for (int32 i = 0; i < NumEvents; ++i)
	{
		const ESCAssistEvent Event = static_cast<ESCAssistEvent>(i);
		List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
		[
			SCUI::Button(SCAssistNames::EventLabel(Event),
				FOnClicked::CreateSP(this, &SSCCodingScreen::Insert, TArray<FSCAssistBlock>{ FSCAssistBlock::MakeEvent(Event) }),
				TAttribute<bool>::CreateLambda([this, Event]() { return FSCAssistCode::FindHandler(Program, Event) == INDEX_NONE; }),
				nullptr, 13)
		];
	}

	List->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)[SCUI::Heading(LOCTEXT("LogicHeading", "DECIDE"), SCUI::Violet())];
	List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
	[
		SCUI::Button(LOCTEXT("PaletteIf", "If ..."),
			FOnClicked::CreateSP(this, &SSCCodingScreen::Insert, TArray<FSCAssistBlock>{
				FSCAssistBlock::MakeIf(ESCAssistSensor::Heat, ESCCompareOp::Greater, 80.f), FSCAssistBlock::MakeEnd() }),
			true, nullptr, 13)
	];
	List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
	[
		SCUI::Button(LOCTEXT("PaletteIfElse", "If ... otherwise ..."),
			FOnClicked::CreateSP(this, &SSCCodingScreen::Insert, TArray<FSCAssistBlock>{
				FSCAssistBlock::MakeIf(ESCAssistSensor::Heat, ESCCompareOp::Greater, 80.f), FSCAssistBlock::MakeElse(), FSCAssistBlock::MakeEnd() }),
			true, nullptr, 13)
	];
	List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
	[
		SCUI::Button(LOCTEXT("PaletteRepeat", "Repeat ..."),
			FOnClicked::CreateSP(this, &SSCCodingScreen::Insert, TArray<FSCAssistBlock>{ FSCAssistBlock::MakeRepeat(3), FSCAssistBlock::MakeEnd() }),
			true, nullptr, 13)
	];

	List->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)[SCUI::Heading(LOCTEXT("ActionsHeading", "DO"), SCUI::Cyan())];
	for (int32 i = 0; i < NumActions; ++i)
	{
		const ESCAssistAction Action = static_cast<ESCAssistAction>(i);
		const float Value = Action == ESCAssistAction::Wait ? 0.5f : 0.f;
		TSharedRef<SWidget> ActionButton = SCUI::Button(SCAssistNames::ActionLabel(Action),
			FOnClicked::CreateSP(this, &SSCCodingScreen::Insert, TArray<FSCAssistBlock>{ FSCAssistBlock::MakeAction(Action, Value) }),
			true, nullptr, 13);
		if (!FirstPaletteButton.IsValid())
		{
			// Actions are always available, so focus can always land here.
			FirstPaletteButton = ActionButton;
		}
		List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)[ActionButton];
	}

	return SNew(SBorder)
		.BorderImage(SCUI::CardBrush())
		.Padding(12.f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()[List]
		];
}

TSharedRef<SWidget> SSCCodingScreen::MakeProgramColumn()
{
	return SNew(SVerticalBox)

		// The blocks
		+ SVerticalBox::Slot().FillHeight(0.62f)
		[
			SNew(SBorder)
			.BorderImage(SCUI::CardBrush())
			.Padding(12.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SCUI::Heading(LOCTEXT("ProgramHeading", "ASSIST PROGRAM"), GetAccent())
				]
				+ SVerticalBox::Slot().FillHeight(1.f)
				[
					SNew(SScrollBox)
					+ SScrollBox::Slot()
					[
						SAssignNew(BlockList, SVerticalBox)
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Font(SCUI::Font(13, true))
					.AutoWrapText(true)
					.Text(this, &SSCCodingScreen::GetStatusText)
					.ColorAndOpacity(this, &SSCCodingScreen::GetStatusColor)
				]
			]
		]

		// The selected block's settings
		+ SVerticalBox::Slot().FillHeight(0.38f).Padding(0.f, 12.f, 0.f, 0.f)
		[
			SNew(SBorder)
			.BorderImage(SCUI::CardBrush())
			.Padding(12.f)
			[
				SNew(SScrollBox)
				+ SScrollBox::Slot()
				[
					SAssignNew(ParamPanel, SVerticalBox)
				]
			]
		];
}

TSharedRef<SWidget> SSCCodingScreen::MakeCodeColumn()
{
	return SNew(SVerticalBox)

		+ SVerticalBox::Slot().FillHeight(0.55f)
		[
			SNew(SBorder)
			.BorderImage(SCUI::CardBrush())
			.Padding(12.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						SCUI::Heading(LOCTEXT("CodeHeading", "CODE VIEW"), GetAccent())
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(8.f, 0.f, 0.f, 0.f)
					[
						SNew(SBox)
						.Visibility_Lambda([this]() { return bEditingCode ? EVisibility::Collapsed : EVisibility::Visible; })
						[
							SCUI::Button(LOCTEXT("EditCode", "Edit code"), FOnClicked::CreateSP(this, &SSCCodingScreen::BeginEditCode), true, nullptr, 12)
						]
					]
				]

				// Read-only listing with line numbers and Debug Mode highlights
				+ SVerticalBox::Slot().FillHeight(1.f)
				[
					SNew(SBox)
					.Visibility_Lambda([this]() { return bEditingCode ? EVisibility::Collapsed : EVisibility::Visible; })
					[
						SNew(SScrollBox)
						+ SScrollBox::Slot()
						[
							SAssignNew(CodeListing, SVerticalBox)
						]
					]
				]

				// Editing: type Python-style code, then Apply
				+ SVerticalBox::Slot().FillHeight(1.f)
				[
					SNew(SBox)
					.Visibility_Lambda([this]() { return bEditingCode ? EVisibility::Visible : EVisibility::Collapsed; })
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().FillHeight(1.f)
						[
							SAssignNew(CodeBox, SMultiLineEditableTextBox)
							.Font(SCUI::Mono(14))
							.ForegroundColor(FSlateColor(SCUI::Text()))
							.BackgroundColor(FSlateColor(SCUI::Panel()))
							.AutoWrapText(false)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
						[
							SNew(STextBlock)
							.Font(SCUI::Font(13, true))
							.ColorAndOpacity(FSlateColor(SCUI::Magenta()))
							.AutoWrapText(true)
							.Text_Lambda([this]() { return CodeError; })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
							[
								SCUI::Button(LOCTEXT("Apply", "Apply"), FOnClicked::CreateSP(this, &SSCCodingScreen::ApplyCode), true, &SCUI::PrimaryButtonStyle())
							]
							+ SHorizontalBox::Slot().AutoWidth()
							[
								SCUI::Button(LOCTEXT("Cancel", "Cancel"), FOnClicked::CreateSP(this, &SSCCodingScreen::CancelEditCode))
							]
						]
					]
				]
			]
		]

		+ SVerticalBox::Slot().FillHeight(0.45f).Padding(0.f, 12.f, 0.f, 0.f)
		[
			MakeTestPanel()
		];
}

TSharedRef<SWidget> SSCCodingScreen::MakeTestPanel()
{
	TSharedRef<SVerticalBox> Sensors = SNew(SVerticalBox);
	for (int32 i = 0; i < NumSensors; ++i)
	{
		const ESCAssistSensor Sensor = static_cast<ESCAssistSensor>(i);
		Sensors->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 3.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SCUI::Label(SCAssistNames::SensorLabel(Sensor), 12, SCUI::Muted(), true)
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SCUI::Stepper(
					TAttribute<FText>::CreateLambda([this, Sensor]() { return Num(TestSensors.Get(Sensor)); }),
					FOnClicked::CreateSP(this, &SSCCodingScreen::NudgeSensor, Sensor, -1),
					FOnClicked::CreateSP(this, &SSCCodingScreen::NudgeSensor, Sensor, 1))
			]
		];
	}

	return SNew(SBorder)
		.BorderImage(SCUI::CardBrush())
		.Padding(12.f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SCUI::Heading(LOCTEXT("TestHeading", "TEST IT  (DEBUG MODE)"), SCUI::Green())
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						SCUI::Label(LOCTEXT("TestEvent", "Event"), 12, SCUI::Muted(), true)
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SCUI::Chooser(
							TAttribute<FText>::CreateLambda([this]() { return SCAssistNames::EventLabel(TestEvent); }),
							FOnClicked::CreateSP(this, &SSCCodingScreen::CycleTestEvent, -1),
							FOnClicked::CreateSP(this, &SSCCodingScreen::CycleTestEvent, 1))
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					Sensors
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 6.f)
				[
					SCUI::Button(FText::Format(LOCTEXT("Run", "Run {0} seconds"), FText::AsNumber(FMath::RoundToInt(TestSeconds))),
						FOnClicked::CreateSP(this, &SSCCodingScreen::RunTest),
						TAttribute<bool>::CreateLambda([this]() { return FSCAssistCode::Analyze(Program).IsValid(); }),
						&SCUI::PrimaryButtonStyle())
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Font(SCUI::Mono(13))
					.ColorAndOpacity(FSlateColor(SCUI::Text()))
					.AutoWrapText(true)
					.Text_Lambda([this]() { return RunLog; })
				]
			]
		];
}

// ---------------------------------------------------------------------------
// Rebuilding

void SSCCodingScreen::RebuildBlocks()
{
	if (!BlockList.IsValid())
	{
		return;
	}
	BlockList->ClearChildren();
	BlockButtons.Reset();

	const FSCAssistStructure Structure = FSCAssistCode::Analyze(Program);
	const int32 ErrorBlock = Structure.Error.IsSet() ? Structure.Error->BlockIndex : INDEX_NONE;
	TSet<int32> Ran;
	Ran.Append(Trace);

	if (Program.Blocks.Num() == 0)
	{
		BlockList->AddSlot().AutoHeight().Padding(0.f, 6.f)
		[
			SCUI::Label(LOCTEXT("Empty", "No code yet. Start with a WHEN block: it says what the code reacts to."), 13, SCUI::Muted())
		];
	}

	for (int32 i = 0; i < Program.Blocks.Num(); ++i)
	{
		const FSCAssistBlock& Block = Program.Blocks[i];
		const int32 Depth = Structure.Depth.IsValidIndex(i) ? FMath::Max(0, Structure.Depth[i]) : 0;
		// Handlers sit flush left with their blocks one step in. Analyze gives End rows the depth of the block they close.
		const int32 ShownDepth = Depth;
		const bool bSelected = i == Selected;
		const bool bError = i == ErrorBlock;
		const bool bRan = Ran.Contains(i);
		const FLinearColor Bar = bError ? SCUI::Magenta() : KindColor(Block);

		TSharedPtr<SButton> Button;
		BlockList->AddSlot().AutoHeight().Padding(ShownDepth * IndentPerLevel, 0.f, 0.f, Block.Kind == ESCBlockKind::End ? 6.f : 3.f)
		[
			SAssignNew(Button, SButton)
			.ButtonStyle(bSelected ? &SCUI::SelectedButtonStyle() : &SCUI::ButtonStyle())
			.OnClicked(FOnClicked::CreateSP(this, &SSCCodingScreen::SelectBlock, i))
			.ContentPadding(FMargin(0.f, Block.Kind == ESCBlockKind::End ? 1.f : 5.f, 8.f, Block.Kind == ESCBlockKind::End ? 1.f : 5.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SBox).WidthOverride(5.f)
					[
						SNew(SBorder).BorderImage(SCUI::SolidBrush()).BorderBackgroundColor(Bar)
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(10.f, 0.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Text(BlockLabel(Block))
					.Font(Block.Kind == ESCBlockKind::End ? SCUI::Font(11) : SCUI::Font(14, Block.Kind == ESCBlockKind::Event))
					.ColorAndOpacity(FSlateColor(Block.Kind == ESCBlockKind::End ? SCUI::Muted() : SCUI::Text()))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Visibility(bRan ? EVisibility::Visible : EVisibility::Collapsed)
					.Text(LOCTEXT("Ran", "RAN"))
					.Font(SCUI::Font(11, true))
					.ColorAndOpacity(FSlateColor(SCUI::Green()))
				]
			]
		];
		BlockButtons.Add(Button);
	}

	if (bRestoreBlockFocus)
	{
		bRestoreBlockFocus = false;
		if (BlockButtons.IsValidIndex(Selected))
		{
			Focus(BlockButtons[Selected]);
		}
	}
}

void SSCCodingScreen::RebuildCode()
{
	if (!CodeListing.IsValid())
	{
		return;
	}
	CodeListing->ClearChildren();

	const FSCGeneratedCode Code = FSCAssistCode::Generate(Program);
	const FSCAssistStructure Structure = FSCAssistCode::Analyze(Program);

	TSet<int32> RanLines;
	for (int32 Block : Trace)
	{
		if (Code.BlockToLine.IsValidIndex(Block) && Code.BlockToLine[Block] > 0)
		{
			RanLines.Add(Code.BlockToLine[Block]);
		}
	}
	int32 ErrorLine = 0;
	if (Structure.Error.IsSet() && Code.BlockToLine.IsValidIndex(Structure.Error->BlockIndex))
	{
		ErrorLine = Code.BlockToLine[Structure.Error->BlockIndex];
	}
	int32 SelectedLine = 0;
	if (Code.BlockToLine.IsValidIndex(Selected))
	{
		SelectedLine = Code.BlockToLine[Selected];
	}

	TArray<FString> Lines;
	Code.Text.ParseIntoArray(Lines, TEXT("\n"), false);
	// A trailing newline would otherwise show as one more empty line.
	while (Lines.Num() > 0 && Lines.Last().IsEmpty())
	{
		Lines.Pop();
	}

	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		const int32 LineNumber = i + 1;
		FLinearColor Background = FLinearColor::Transparent;
		if (LineNumber == ErrorLine)
		{
			Background = FLinearColor(SCUI::Magenta().R, SCUI::Magenta().G, SCUI::Magenta().B, 0.25f);
		}
		else if (RanLines.Contains(LineNumber))
		{
			Background = FLinearColor(SCUI::Green().R, SCUI::Green().G, SCUI::Green().B, 0.18f);
		}
		else if (LineNumber == SelectedLine)
		{
			Background = FLinearColor(1.f, 1.f, 1.f, 0.07f);
		}

		CodeListing->AddSlot().AutoHeight()
		[
			SNew(SBorder)
			.BorderImage(SCUI::SolidBrush())
			.BorderBackgroundColor(Background)
			.Padding(FMargin(4.f, 1.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SBox).WidthOverride(34.f)
					[
						SNew(STextBlock)
						.Text(FText::AsNumber(LineNumber))
						.Font(SCUI::Mono(13))
						.ColorAndOpacity(FSlateColor(SCUI::Muted()))
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(Lines[i]))
					.Font(SCUI::Mono(14))
					.ColorAndOpacity(FSlateColor(Lines[i].TrimStart().StartsWith(TEXT("on ")) ? SCUI::Amber() : SCUI::Text()))
				]
			]
		];
	}

	if (Lines.Num() == 0)
	{
		CodeListing->AddSlot().AutoHeight()
		[
			SCUI::Label(LOCTEXT("NoCode", "# your code shows up here"), 13, SCUI::Muted())
		];
	}
}

void SSCCodingScreen::RebuildParams()
{
	if (!ParamPanel.IsValid())
	{
		return;
	}

	const FSCAssistBlock* Block = GetSelected();
	const ESCBlockKind Kind = Block ? Block->Kind : ESCBlockKind::End;
	const bool bWait = Block && Block->Kind == ESCBlockKind::Action && Block->Action == ESCAssistAction::Wait;

	// Rebuilding while a stepper has focus would drop the focus, so only rebuild when the layout changes.
	const int32 ShownIndex = Block ? Selected : INDEX_NONE;
	if (ParamPanel->NumSlots() > 0 && ShownIndex == ParamsShownIndex && Kind == ParamsShownFor && bWait == bParamsShownWait)
	{
		return;
	}
	ParamsShownIndex = ShownIndex;
	ParamsShownFor = Kind;
	bParamsShownWait = bWait;
	ParamPanel->ClearChildren();

	ParamPanel->AddSlot().AutoHeight()
	[
		SCUI::Heading(LOCTEXT("ParamsHeading", "SELECTED BLOCK"), GetAccent())
	];

	if (!Block)
	{
		ParamPanel->AddSlot().AutoHeight()
		[
			SCUI::Label(LOCTEXT("NoSelection", "Select a block to change it. New blocks go under the selected one."), 13, SCUI::Muted())
		];
		return;
	}

	auto Row = [this](const FText& Name, TSharedRef<SWidget> Control)
	{
		ParamPanel->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SCUI::Label(Name, 13, SCUI::Muted(), true)
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				Control
			]
		];
	};

	switch (Kind)
	{
	case ESCBlockKind::Event:
		Row(LOCTEXT("ParamEvent", "When"), SCUI::Chooser(
			TAttribute<FText>::CreateLambda([this]() { const FSCAssistBlock* B = GetSelected(); return B ? SCAssistNames::EventLabel(B->Event) : FText::GetEmpty(); }),
			FOnClicked::CreateSP(this, &SSCCodingScreen::CycleEvent, -1),
			FOnClicked::CreateSP(this, &SSCCodingScreen::CycleEvent, 1)));
		break;

	case ESCBlockKind::Action:
		Row(LOCTEXT("ParamAction", "Do"), SCUI::Chooser(
			TAttribute<FText>::CreateLambda([this]() { const FSCAssistBlock* B = GetSelected(); return B ? SCAssistNames::ActionLabel(B->Action) : FText::GetEmpty(); }),
			FOnClicked::CreateSP(this, &SSCCodingScreen::CycleAction, -1),
			FOnClicked::CreateSP(this, &SSCCodingScreen::CycleAction, 1)));
		if (bWait)
		{
			Row(LOCTEXT("ParamSeconds", "Seconds"), SCUI::Stepper(
				TAttribute<FText>::CreateLambda([this]() { const FSCAssistBlock* B = GetSelected(); return B ? Num(B->Value) : FText::GetEmpty(); }),
				FOnClicked::CreateSP(this, &SSCCodingScreen::NudgeValue, -1),
				FOnClicked::CreateSP(this, &SSCCodingScreen::NudgeValue, 1)));
		}
		break;

	case ESCBlockKind::If:
		Row(LOCTEXT("ParamSensor", "Reading"), SCUI::Chooser(
			TAttribute<FText>::CreateLambda([this]() { const FSCAssistBlock* B = GetSelected(); return B ? SCAssistNames::SensorLabel(B->Sensor) : FText::GetEmpty(); }),
			FOnClicked::CreateSP(this, &SSCCodingScreen::CycleSensor, -1),
			FOnClicked::CreateSP(this, &SSCCodingScreen::CycleSensor, 1)));
		Row(LOCTEXT("ParamOp", "Is"), SCUI::Chooser(
			TAttribute<FText>::CreateLambda([this]() { const FSCAssistBlock* B = GetSelected(); return B ? FText::FromString(SCAssistNames::OpSymbol(B->Op)) : FText::GetEmpty(); }),
			FOnClicked::CreateSP(this, &SSCCodingScreen::CycleOp, -1),
			FOnClicked::CreateSP(this, &SSCCodingScreen::CycleOp, 1)));
		Row(LOCTEXT("ParamValue", "Than"), SCUI::Stepper(
			TAttribute<FText>::CreateLambda([this]() { const FSCAssistBlock* B = GetSelected(); return B ? Num(B->Value) : FText::GetEmpty(); }),
			FOnClicked::CreateSP(this, &SSCCodingScreen::NudgeValue, -1),
			FOnClicked::CreateSP(this, &SSCCodingScreen::NudgeValue, 1)));
		break;

	case ESCBlockKind::Repeat:
		Row(LOCTEXT("ParamCount", "Times"), SCUI::Stepper(
			TAttribute<FText>::CreateLambda([this]() { const FSCAssistBlock* B = GetSelected(); return B ? FText::AsNumber(B->Count) : FText::GetEmpty(); }),
			FOnClicked::CreateSP(this, &SSCCodingScreen::NudgeCount, -1),
			FOnClicked::CreateSP(this, &SSCCodingScreen::NudgeCount, 1)));
		break;

	case ESCBlockKind::Else:
		ParamPanel->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			SCUI::Label(LOCTEXT("ElseNote", "Blocks under \"Otherwise\" run when the If above is false."), 13, SCUI::Muted())
		];
		break;

	case ESCBlockKind::End:
		ParamPanel->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			SCUI::Label(LOCTEXT("EndNote", "\"end\" closes the If or Repeat above it. Delete that block to remove both. New blocks go after the end."), 13, SCUI::Muted())
		];
		break;
	}

	ParamPanel->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
		[
			SCUI::Button(LOCTEXT("MoveUp", "Move up"), FOnClicked::CreateSP(this, &SSCCodingScreen::MoveSelected, -1),
				TAttribute<bool>::CreateLambda([this]() { return CanMoveSelected(-1); }), nullptr, 12)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
		[
			SCUI::Button(LOCTEXT("MoveDown", "Move down"), FOnClicked::CreateSP(this, &SSCCodingScreen::MoveSelected, 1),
				TAttribute<bool>::CreateLambda([this]() { return CanMoveSelected(1); }), nullptr, 12)
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SCUI::Button(LOCTEXT("Delete", "Delete"), FOnClicked::CreateSP(this, &SSCCodingScreen::DeleteSelected),
				TAttribute<bool>::CreateLambda([this]() { return CanDeleteSelected(); }), nullptr, 12)
		]
	];
}

// ---------------------------------------------------------------------------
// Editing

void SSCCodingScreen::Commit()
{
	// Any edit makes the last test run out of date.
	Trace.Reset();
	RunLog = FText::GetEmpty();

	if (USCWorkshopSubsystem* W = Workshop.Get())
	{
		TGuardValue<bool> Guard(bApplyingOwnChange, true);
		W->SetProgram(Program);
	}
	RebuildBlocks();
	RebuildCode();
	RebuildParams();
}

void SSCCodingScreen::OnWorkshopChanged()
{
	if (bApplyingOwnChange)
	{
		return;
	}
	const USCWorkshopSubsystem* W = Workshop.Get();
	if (W && !(W->GetActiveBot().Program == Program))
	{
		// Changed from outside this screen (a load, or the track switched).
		Program = W->GetActiveBot().Program;
		Selected = Program.Blocks.IsValidIndex(Selected) ? Selected : INDEX_NONE;
		Trace.Reset();
		RebuildBlocks();
		RebuildCode();
		RebuildParams();
	}
}

FReply SSCCodingScreen::Insert(TArray<FSCAssistBlock> Blocks)
{
	if (Blocks.Num() == 0)
	{
		return FReply::Handled();
	}

	int32 At = Program.Blocks.Num();
	if (Blocks[0].Kind == ESCBlockKind::Event)
	{
		// A new handler goes after the handler that holds the selection, or at the end.
		const FSCAssistStructure S = FSCAssistCode::Analyze(Program);
		if (S.Handler.IsValidIndex(Selected) && S.Handler[Selected] != INDEX_NONE && S.HandlerEnd.IsValidIndex(S.Handler[Selected]))
		{
			At = FMath::Clamp(S.HandlerEnd[S.Handler[Selected]], 0, Program.Blocks.Num());
		}
	}
	else if (Program.Blocks.IsValidIndex(Selected))
	{
		// Under the selected block: inside an If, Else or Repeat, or after any other block.
		At = Selected + 1;
	}

	Program.Blocks.Insert(Blocks, At);
	Selected = At;
	bRestoreBlockFocus = false;
	Commit();
	return FReply::Handled();
}

FReply SSCCodingScreen::SelectBlock(int32 Index)
{
	Selected = Program.Blocks.IsValidIndex(Index) ? Index : INDEX_NONE;
	bRestoreBlockFocus = true;
	RebuildBlocks();
	RebuildCode();
	RebuildParams();
	return FReply::Handled();
}

bool SSCCodingScreen::CanDeleteSelected() const
{
	const FSCAssistBlock* Block = GetSelected();
	return Block && Block->Kind != ESCBlockKind::End;
}

FReply SSCCodingScreen::DeleteSelected()
{
	if (!CanDeleteSelected())
	{
		return FReply::Handled();
	}

	const FSCAssistStructure S = FSCAssistCode::Analyze(Program);
	const FSCAssistBlock& Block = Program.Blocks[Selected];
	int32 Last = Selected;
	switch (Block.Kind)
	{
	case ESCBlockKind::Event:
		// The whole handler goes with its event.
		if (S.HandlerEnd.IsValidIndex(Selected) && S.HandlerEnd[Selected] > Selected)
		{
			Last = S.HandlerEnd[Selected] - 1;
		}
		break;
	case ESCBlockKind::If:
	case ESCBlockKind::Repeat:
		// The block, everything inside it, and its end.
		Last = ChainEnd(S, Selected);
		break;
	default:
		// An Action, or an Else (its blocks join the If's true branch).
		break;
	}

	Program.Blocks.RemoveAt(Selected, Last - Selected + 1);
	Selected = Program.Blocks.Num() == 0 ? INDEX_NONE : FMath::Clamp(Selected - 1, 0, Program.Blocks.Num() - 1);
	bRestoreBlockFocus = true;
	Commit();
	return FReply::Handled();
}

bool SSCCodingScreen::CanMoveSelected(int32 Direction) const
{
	const FSCAssistBlock* Block = GetSelected();
	if (!Block || Block->Kind != ESCBlockKind::Action)
	{
		return false;
	}
	// Actions move freely inside their handler: stepping past an If or end moves them in or out of it.
	const int32 Target = Selected + Direction;
	return Program.Blocks.IsValidIndex(Target) && Program.Blocks[Target].Kind != ESCBlockKind::Event;
}

FReply SSCCodingScreen::MoveSelected(int32 Direction)
{
	if (CanMoveSelected(Direction))
	{
		Program.Blocks.Swap(Selected, Selected + Direction);
		Selected += Direction;
		Commit();
	}
	return FReply::Handled();
}

FReply SSCCodingScreen::CycleEvent(int32 Direction)
{
	FSCAssistBlock* Block = GetSelected();
	if (!Block || Block->Kind != ESCBlockKind::Event)
	{
		return FReply::Handled();
	}
	// Skip events another handler already uses: each event has one handler.
	ESCAssistEvent Next = Block->Event;
	for (int32 Try = 0; Try < NumEvents; ++Try)
	{
		Next = CycleEnum(Next, Direction, NumEvents);
		const int32 Owner = FSCAssistCode::FindHandler(Program, Next);
		if (Owner == INDEX_NONE || Owner == Selected)
		{
			Block->Event = Next;
			Commit();
			break;
		}
	}
	return FReply::Handled();
}

FReply SSCCodingScreen::CycleAction(int32 Direction)
{
	if (FSCAssistBlock* Block = GetSelected(); Block && Block->Kind == ESCBlockKind::Action)
	{
		Block->Action = CycleEnum(Block->Action, Direction, NumActions);
		if (Block->Action == ESCAssistAction::Wait && Block->Value <= 0.f)
		{
			Block->Value = 0.5f;
		}
		Commit();
	}
	return FReply::Handled();
}

FReply SSCCodingScreen::CycleSensor(int32 Direction)
{
	if (FSCAssistBlock* Block = GetSelected(); Block && Block->Kind == ESCBlockKind::If)
	{
		Block->Sensor = CycleEnum(Block->Sensor, Direction, NumSensors);
		// Keep the number sensible for the new reading.
		const FVector2f Range = SCAssistNames::SensorRange(Block->Sensor);
		Block->Value = FMath::Clamp(Block->Value, Range.X, Range.Y);
		Commit();
	}
	return FReply::Handled();
}

FReply SSCCodingScreen::CycleOp(int32 Direction)
{
	if (FSCAssistBlock* Block = GetSelected(); Block && Block->Kind == ESCBlockKind::If)
	{
		Block->Op = CycleEnum(Block->Op, Direction, NumOps);
		Commit();
	}
	return FReply::Handled();
}

FReply SSCCodingScreen::NudgeValue(int32 Direction)
{
	FSCAssistBlock* Block = GetSelected();
	if (!Block)
	{
		return FReply::Handled();
	}
	if (Block->Kind == ESCBlockKind::If)
	{
		const FVector2f Range = SCAssistNames::SensorRange(Block->Sensor);
		const float Step = SCAssistNames::SensorStep(Block->Sensor);
		Block->Value = FMath::Clamp(FMath::GridSnap(Block->Value + Direction * Step, Step), Range.X, Range.Y);
		Commit();
	}
	else if (Block->Kind == ESCBlockKind::Action && Block->Action == ESCAssistAction::Wait)
	{
		constexpr float Step = 0.25f;
		Block->Value = FMath::Clamp(FMath::GridSnap(Block->Value + Direction * Step, Step), Step, FSCAssistCode::MaxWaitSeconds);
		Commit();
	}
	return FReply::Handled();
}

FReply SSCCodingScreen::NudgeCount(int32 Direction)
{
	if (FSCAssistBlock* Block = GetSelected(); Block && Block->Kind == ESCBlockKind::Repeat)
	{
		Block->Count = FMath::Clamp(Block->Count + Direction, 1, FSCAssistCode::MaxRepeat);
		Commit();
	}
	return FReply::Handled();
}

// ---------------------------------------------------------------------------
// Code view

FReply SSCCodingScreen::BeginEditCode()
{
	if (CodeBox.IsValid())
	{
		CodeBox->SetText(FText::FromString(FSCAssistCode::Generate(Program).Text));
	}
	bEditingCode = true;
	CodeError = FText::GetEmpty();
	Focus(CodeBox);
	return FReply::Handled();
}

FReply SSCCodingScreen::ApplyCode()
{
	if (!CodeBox.IsValid())
	{
		return FReply::Handled();
	}

	FSCAssistProgram Parsed;
	FSCAssistError Error;
	if (!FSCAssistCode::Parse(CodeBox->GetText().ToString(), Parsed, Error))
	{
		CodeError = Error.Message;
		Focus(CodeBox);
		return FReply::Handled();
	}

	Program = MoveTemp(Parsed);
	Selected = INDEX_NONE;
	bEditingCode = false;
	CodeError = FText::GetEmpty();
	Commit();
	if (USCWorkshopSubsystem* W = Workshop.Get())
	{
		W->RecordMilestone(SCMilestones::AppliedCode);
	}
	Focus(FirstPaletteButton);
	return FReply::Handled();
}

FReply SSCCodingScreen::CancelEditCode()
{
	bEditingCode = false;
	CodeError = FText::GetEmpty();
	Focus(FirstPaletteButton);
	return FReply::Handled();
}

// ---------------------------------------------------------------------------
// Test panel

FReply SSCCodingScreen::CycleTestEvent(int32 Direction)
{
	TestEvent = CycleEnum(TestEvent, Direction, NumEvents);
	return FReply::Handled();
}

FReply SSCCodingScreen::NudgeSensor(ESCAssistSensor Sensor, int32 Direction)
{
	const FVector2f Range = SCAssistNames::SensorRange(Sensor);
	const float Step = SCAssistNames::SensorStep(Sensor);
	TestSensors.Set(Sensor, FMath::Clamp(FMath::GridSnap(TestSensors.Get(Sensor) + Direction * Step, Step), Range.X, Range.Y));
	return FReply::Handled();
}

FReply SSCCodingScreen::RunTest()
{
	const FSCAssistStructure Structure = FSCAssistCode::Analyze(Program);
	if (!Structure.IsValid())
	{
		RunLog = FText::Format(LOCTEXT("RunBroken", "Fix this first: {0}"), Structure.Error->Message);
		return FReply::Handled();
	}
	if (FSCAssistCode::FindHandler(Program, TestEvent) == INDEX_NONE)
	{
		Trace.Reset();
		RunLog = FText::Format(LOCTEXT("RunNoHandler", "Nothing happens: there is no \"on {0}:\" handler yet."),
			FText::FromString(SCAssistNames::EventKeyword(TestEvent)));
		RebuildBlocks();
		RebuildCode();
		return FReply::Handled();
	}

	Trace.Reset();
	const TArray<FSCAssistOutput> Outputs = FSCAssistRuntime::Simulate(Program, TestEvent, TestSensors, TestSeconds, &Trace);

	const FSCGeneratedCode Code = FSCAssistCode::Generate(Program);
	FString Log;
	for (const FSCAssistOutput& Out : Outputs)
	{
		const int32 Line = Code.BlockToLine.IsValidIndex(Out.BlockIndex) ? Code.BlockToLine[Out.BlockIndex] : 0;
		Log += FString::Printf(TEXT("%5.2f s   %s()   line %d\n"), Out.Time, *SCAssistNames::ActionKeyword(Out.Action), Line);
	}
	if (Outputs.Num() == 0)
	{
		Log = LOCTEXT("RunNothing", "The handler ran but did nothing with these readings. Green lines show the path it took.").ToString();
	}
	RunLog = FText::FromString(Log.TrimEnd());

	if (USCWorkshopSubsystem* W = Workshop.Get())
	{
		for (const FSCAssistOutput& Out : Outputs)
		{
			W->RecordMilestone(SCMilestones::SimulatedAction(Out.Action));
		}
	}

	RebuildBlocks();
	RebuildCode();
	return FReply::Handled();
}

// ---------------------------------------------------------------------------
// Input and helpers

FReply SSCCodingScreen::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (bEditingCode)
	{
		// While typing, Back cancels the edit rather than leaving the bench.
		if (IsBackKey(Key))
		{
			return CancelEditCode();
		}
		return FReply::Unhandled();
	}
	if (Key == EKeys::Delete || Key == EKeys::Gamepad_FaceButton_Left)
	{
		return DeleteSelected();
	}
	if (Key == EKeys::Gamepad_FaceButton_Top)
	{
		return RunTest();
	}
	return SSCBenchScreen::OnKeyDown(MyGeometry, InKeyEvent);
}

FSCAssistBlock* SSCCodingScreen::GetSelected()
{
	return Program.Blocks.IsValidIndex(Selected) ? &Program.Blocks[Selected] : nullptr;
}

const FSCAssistBlock* SSCCodingScreen::GetSelected() const
{
	return Program.Blocks.IsValidIndex(Selected) ? &Program.Blocks[Selected] : nullptr;
}

FText SSCCodingScreen::BlockLabel(const FSCAssistBlock& Block) const
{
	switch (Block.Kind)
	{
	case ESCBlockKind::Event:
		return FText::Format(LOCTEXT("LabelEvent", "WHEN {0}"), SCAssistNames::EventLabel(Block.Event));
	case ESCBlockKind::Action:
		if (Block.Action == ESCAssistAction::Wait)
		{
			return FText::Format(LOCTEXT("LabelWait", "Wait {0} s"), Num(Block.Value));
		}
		return SCAssistNames::ActionLabel(Block.Action);
	case ESCBlockKind::If:
		return FText::Format(LOCTEXT("LabelIf", "If {0} {1} {2}"), SCAssistNames::SensorLabel(Block.Sensor),
			FText::FromString(SCAssistNames::OpSymbol(Block.Op)), Num(Block.Value));
	case ESCBlockKind::Else:
		return LOCTEXT("LabelElse", "Otherwise");
	case ESCBlockKind::Repeat:
		return FText::Format(LOCTEXT("LabelRepeat", "Repeat {0} times"), FText::AsNumber(Block.Count));
	default:
		return LOCTEXT("LabelEnd", "end");
	}
}

FText SSCCodingScreen::GetStatusText() const
{
	const FSCAssistStructure S = FSCAssistCode::Analyze(Program);
	if (S.Error.IsSet())
	{
		return S.Error->Message;
	}
	int32 Handlers = 0;
	for (const FSCAssistBlock& Block : Program.Blocks)
	{
		Handlers += Block.Kind == ESCBlockKind::Event ? 1 : 0;
	}
	if (Handlers == 0)
	{
		return LOCTEXT("StatusEmpty", "No handlers yet: the bot will do nothing on its own.");
	}
	return FText::Format(LOCTEXT("StatusOk", "Code OK: {0} {0}|plural(one=handler,other=handlers) ready."), Handlers);
}

FSlateColor SSCCodingScreen::GetStatusColor() const
{
	return FSlateColor(FSCAssistCode::Analyze(Program).IsValid() ? SCUI::Green() : SCUI::Magenta());
}

#undef LOCTEXT_NAMESPACE
