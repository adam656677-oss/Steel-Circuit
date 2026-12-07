#include "UI/SSCBuildScreen.h"

#include "Bots/SCBotPartDefinition.h"
#include "Bots/SCBotStatsLibrary.h"
#include "CoreGlobals.h"
#include "UI/SCUIStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Workshop/SCWorkshopSubsystem.h"

#define LOCTEXT_NAMESPACE "SCBuildScreen"

namespace
{
	const ESCPartSlot AllSlots[] = {
		ESCPartSlot::Chassis, ESCPartSlot::Locomotion, ESCPartSlot::Weapon,
		ESCPartSlot::Armor, ESCPartSlot::PowerCore, ESCPartSlot::Controller };

	float ClassLimit(ESCWeightClass Class)
	{
		switch (Class)
		{
		case ESCWeightClass::Light: return USCBotStatsLibrary::LightLimitKg;
		case ESCWeightClass::Middle: return USCBotStatsLibrary::MiddleLimitKg;
		default: return USCBotStatsLibrary::HeavyLimitKg;
		}
	}

	FLinearColor ClassColor(ESCWeightClass Class)
	{
		switch (Class)
		{
		case ESCWeightClass::Light: return SCUI::Cyan();
		case ESCWeightClass::Middle: return SCUI::Amber();
		case ESCWeightClass::Heavy: return SCUI::Violet();
		default: return SCUI::Magenta();
		}
	}

	FText WholeNumber(float Value)
	{
		return FText::AsNumber(FMath::RoundToInt(Value));
	}
}

void SSCBuildScreen::Construct(const FArguments& InArgs, USCWorkshopSubsystem* InWorkshop)
{
	InitBench(InWorkshop, ESCBench::Build);

	TSharedRef<SWidget> Body = SNew(SHorizontalBox)

		// Slots, then paint and shape
		+ SHorizontalBox::Slot().FillWidth(0.24f).Padding(0.f, 0.f, 18.f, 0.f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SCUI::Heading(LOCTEXT("SlotsHeading", "SLOTS"), GetAccent())
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SAssignNew(SlotList, SVerticalBox)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 18.f, 0.f, 0.f)
				[
					SAssignNew(StylePanel, SVerticalBox)
				]
			]
		]

		// Parts for the selected slot
		+ SHorizontalBox::Slot().FillWidth(0.42f).Padding(0.f, 0.f, 18.f, 0.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
			[
				SNew(STextBlock)
				.Font(SCUI::Font(13, true))
				.ColorAndOpacity(GetAccent())
				.Text_Lambda([this]()
				{
					return FText::Format(LOCTEXT("PartsHeading", "PARTS: {0}"), FSCBuildBench::SlotLabel(SelectedSlot).ToUpper());
				})
			]
			+ SVerticalBox::Slot().FillHeight(1.f)
			[
				SNew(SScrollBox)
				+ SScrollBox::Slot()
				[
					SAssignNew(PartList, SVerticalBox)
				]
			]
		]

		// Live stats
		+ SHorizontalBox::Slot().FillWidth(0.34f)
		[
			MakeStatsPanel()
		];

	ChildSlot
	[
		MakeFrame(LOCTEXT("Title", "BUILD BENCH"), Body,
			LOCTEXT("Controls", "Mouse: click a slot, then a part.   Gamepad: D-pad or left stick to move, A to choose, B to leave.   Every number updates before you commit."))
	];

	RebuildSlots();
	RebuildParts();
	RebuildStyle();
}

TSharedPtr<SWidget> SSCBuildScreen::GetInitialFocus() const
{
	return SlotButtons.Num() > 0 ? StaticCastSharedPtr<SWidget>(SlotButtons[0]) : TSharedPtr<SWidget>();
}

void SSCBuildScreen::OnWorkshopChanged()
{
	CachedFrame = MAX_uint64;
	RebuildSlots();
	RebuildParts();
}

FSCBotStats SSCBuildScreen::GetStats() const
{
	if (CachedFrame != GFrameCounter)
	{
		const USCWorkshopSubsystem* W = Workshop.Get();
		CachedStats = W ? W->GetStats() : FSCBotStats();
		CachedFrame = GFrameCounter;
	}
	return CachedStats;
}

void SSCBuildScreen::RebuildSlots()
{
	SlotList->ClearChildren();
	SlotButtons.Reset();
	const USCWorkshopSubsystem* W = Workshop.Get();
	if (!W)
	{
		return;
	}

	for (const ESCPartSlot Slot : AllSlots)
	{
		const USCBotPartDefinition* Part = W->GetActiveBot().Loadout.GetPart(Slot);
		const bool bRequired = Slot != ESCPartSlot::Armor;

		TSharedPtr<SButton> Button;
		SlotList->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			SAssignNew(Button, SButton)
			.ButtonStyle(Slot == SelectedSlot ? &SCUI::SelectedButtonStyle() : &SCUI::ButtonStyle())
			.OnClicked(FOnClicked::CreateSP(this, &SSCBuildScreen::SelectSlot, Slot))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SCUI::Label(FSCBuildBench::SlotLabel(Slot).ToUpper(), 10, SCUI::Muted(), true)
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SCUI::Label(Part ? Part->DisplayName : (bRequired ? LOCTEXT("EmptyRequired", "Empty: needed to fight") : LOCTEXT("EmptyOptional", "Empty")),
						15, Part ? SCUI::Text() : (bRequired ? SCUI::Magenta() : SCUI::Muted()), true)
				]
			]
		];
		SlotButtons.Add(Button);
	}

	if (RestoreFocusList == EFocusList::Slots && SlotButtons.IsValidIndex(RestoreFocusIndex))
	{
		Focus(SlotButtons[RestoreFocusIndex]);
	}
}

FText SSCBuildScreen::DeltaText(const FSCBotStats& Before, const FSCBotStats& After) const
{
	TArray<FString> Parts;
	auto Add = [&Parts](const FText& Name, float Delta, const TCHAR* Unit, float Threshold)
	{
		if (FMath::Abs(Delta) >= Threshold)
		{
			Parts.Add(FString::Printf(TEXT("%s %s%.1f%s"), *Name.ToString(), Delta > 0.f ? TEXT("+") : TEXT(""), Delta, Unit));
		}
	};
	Add(LOCTEXT("DMass", "Mass"), After.TotalMassKg - Before.TotalMassKg, TEXT(" kg"), 0.05f);
	Add(LOCTEXT("DSpeed", "Speed"), After.TopSpeedMps - Before.TopSpeedMps, TEXT(" m/s"), 0.05f);
	Add(LOCTEXT("DLaunch", "Launch"), After.AccelerationMps2 - Before.AccelerationMps2, TEXT(" m/s2"), 0.05f);
	Add(LOCTEXT("DArmor", "Armor"), After.ArmorRating - Before.ArmorRating, TEXT(""), 0.5f);
	Add(LOCTEXT("DDamage", "Damage"), After.WeaponDamage - Before.WeaponDamage, TEXT(""), 0.5f);
	Add(LOCTEXT("DRuntime", "Runtime"), After.RuntimeMinutes - Before.RuntimeMinutes, TEXT(" min"), 0.05f);
	if (After.WeightClass != Before.WeightClass)
	{
		Parts.Add(FString::Printf(TEXT("Class -> %s"), *UEnum::GetDisplayValueAsText(After.WeightClass).ToString()));
	}
	return Parts.Num() > 0 ? FText::FromString(FString::Join(Parts, TEXT("   "))) : LOCTEXT("NoChange", "No change to the numbers");
}

void SSCBuildScreen::RebuildParts()
{
	PartList->ClearChildren();
	PartButtons.Reset();
	USCWorkshopSubsystem* W = Workshop.Get();
	if (!W)
	{
		return;
	}

	const FSCWorkshopBot& Bot = W->GetActiveBot();
	const USCBotPartDefinition* Fitted = Bot.Loadout.GetPart(SelectedSlot);
	const FSCBotStats Before = FSCBuildBench::ComputeStats(Bot);
	const TArray<USCBotPartDefinition*> Parts = W->GetPartsForSlot(SelectedSlot);

	if (Parts.Num() == 0)
	{
		PartList->AddSlot().AutoHeight()
		[
			SCUI::Label(LOCTEXT("NoParts", "No parts for this slot yet. Run the editor build script (sc_build_all) to import them."), 14, SCUI::Muted())
		];
	}

	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		USCBotPartDefinition* Part = Parts[i];
		const bool bFitted = Part == Fitted;
		const FSCBotStats After = FSCBuildBench::PreviewWith(Bot, Part);

		FText Specs = FText::Format(LOCTEXT("Specs", "{0} kg   {1} W"), SCUI::OneDp(Part->MassKg), WholeNumber(Part->PowerDrawWatts));
		if (Part->Slot == ESCPartSlot::PowerCore)
		{
			Specs = FText::Format(LOCTEXT("SpecsPower", "{0} kg   {1} Wh at {2} V"), SCUI::OneDp(Part->MassKg), WholeNumber(Part->CapacityWh), WholeNumber(Part->Voltage));
		}

		TSharedPtr<SButton> Button;
		PartList->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
		[
			SAssignNew(Button, SButton)
			.ButtonStyle(bFitted ? &SCUI::SelectedButtonStyle() : &SCUI::ButtonStyle())
			.OnClicked(FOnClicked::CreateSP(this, &SSCBuildScreen::EquipPart, TWeakObjectPtr<USCBotPartDefinition>(Part), i))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						SCUI::Label(Part->DisplayName, 17, SCUI::Text(), true)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SCUI::Label(bFitted ? LOCTEXT("Fitted", "FITTED") : FText::GetEmpty(), 11, GetAccent(), true)
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f)
				[
					SCUI::Label(Specs, 12, SCUI::Muted(), true)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f)
				[
					SCUI::Label(Part->Description, 13, SCUI::Text())
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
				[
					SCUI::Label(bFitted ? LOCTEXT("InUse", "On the bot now") : DeltaText(Before, After), 12, bFitted ? SCUI::Muted() : SCUI::Amber(), true)
				]
			]
		];
		PartButtons.Add(Button);
	}

	if (Fitted)
	{
		PartList->AddSlot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
		[
			SCUI::Button(FText::Format(LOCTEXT("Remove", "Take off the {0}"), Fitted->DisplayName), FOnClicked::CreateSP(this, &SSCBuildScreen::RemovePart))
		];
	}

	if (RestoreFocusList == EFocusList::Parts && PartButtons.IsValidIndex(RestoreFocusIndex))
	{
		Focus(PartButtons[RestoreFocusIndex]);
	}
}

void SSCBuildScreen::RebuildStyle()
{
	StylePanel->ClearChildren();
	const USCWorkshopSubsystem* W = Workshop.Get();
	if (!W)
	{
		return;
	}

	// Paint for both leagues.
	StylePanel->AddSlot().AutoHeight()
	[
		SCUI::Heading(LOCTEXT("PaintHeading", "PAINT"), GetAccent())
	];

	const TArray<FLinearColor> Swatches = {
		FLinearColor(1.f, 0.78f, 0.05f), FLinearColor(0.08f, 0.08f, 0.1f), FLinearColor(0.85f, 0.86f, 0.88f),
		FLinearColor(0.75f, 0.06f, 0.06f), FLinearColor(0.05f, 0.45f, 0.85f), FLinearColor(0.1f, 0.55f, 0.2f) };

	for (const bool bTrim : { false, true })
	{
		TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)
			[
				SNew(SBox).WidthOverride(50.f)
				[
					SCUI::Label(bTrim ? LOCTEXT("Trim", "Trim") : LOCTEXT("Body", "Body"), 12, SCUI::Muted(), true)
				]
			];
		for (const FLinearColor& Color : Swatches)
		{
			Row->AddSlot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(SButton)
				.ButtonStyle(&SCUI::ButtonStyle())
				.ContentPadding(FMargin(4.f))
				.OnClicked(FOnClicked::CreateSP(this, &SSCBuildScreen::SetPaint, Color, bTrim))
				[
					SNew(SBox).WidthOverride(22.f).HeightOverride(22.f)
					[
						SNew(SImage).Image(SCUI::RoundBrush()).ColorAndOpacity(Color)
					]
				]
			];
		}
		StylePanel->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			Row
		];
	}

	// Free shaping: Neon League only, and only the look.
	if (W->GetBuildMode() != ESCBuildMode::Freeform)
	{
		return;
	}

	StylePanel->AddSlot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)
	[
		SCUI::Heading(FText::Format(LOCTEXT("ShapeHeading", "SHAPE: {0}"), FSCBuildBench::SlotLabel(SelectedSlot).ToUpper()), GetAccent())
	];
	StylePanel->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
	[
		SCUI::Label(LOCTEXT("ShapeNote", "Shaping changes the look only. Every bot fights on the same hidden frame, so nobody wins on shape."), 11, SCUI::Muted())
	];

	const FText AxisNames[] = { LOCTEXT("Length", "Length"), LOCTEXT("Width", "Width"), LOCTEXT("Height", "Height") };
	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		StylePanel->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(64.f)
				[
					SCUI::Label(AxisNames[Axis], 12, SCUI::Muted(), true)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SCUI::Stepper(
					TAttribute<FText>::CreateLambda([this, Axis]()
					{
						const USCWorkshopSubsystem* Ws = Workshop.Get();
						const float Value = Ws ? static_cast<float>(Ws->GetActiveBot().Cosmetics.GetShape(SelectedSlot)[Axis]) : 1.f;
						return FText::FromString(FString::Printf(TEXT("%.2f"), Value));
					}),
					FOnClicked::CreateSP(this, &SSCBuildScreen::NudgeShape, Axis, -0.05f),
					FOnClicked::CreateSP(this, &SSCBuildScreen::NudgeShape, Axis, 0.05f))
			]
		];
	}
}

FReply SSCBuildScreen::SelectSlot(ESCPartSlot Slot)
{
	SelectedSlot = Slot;
	RestoreFocusList = EFocusList::Slots;
	RestoreFocusIndex = 0;
	for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(AllSlots)); ++i)
	{
		if (AllSlots[i] == Slot)
		{
			RestoreFocusIndex = i;
		}
	}
	RebuildSlots();
	RebuildParts();
	RebuildStyle();
	RestoreFocusList = EFocusList::None;
	return FReply::Handled();
}

FReply SSCBuildScreen::EquipPart(TWeakObjectPtr<USCBotPartDefinition> Part, int32 Index)
{
	USCWorkshopSubsystem* W = Workshop.Get();
	if (W && Part.IsValid())
	{
		RestoreFocusList = EFocusList::Parts;
		RestoreFocusIndex = Index;
		W->Equip(Part.Get());
		RestoreFocusList = EFocusList::None;
	}
	return FReply::Handled();
}

FReply SSCBuildScreen::RemovePart()
{
	if (USCWorkshopSubsystem* W = Workshop.Get())
	{
		RestoreFocusList = EFocusList::Slots;
		RestoreFocusIndex = 0;
		for (int32 i = 0; i < static_cast<int32>(UE_ARRAY_COUNT(AllSlots)); ++i)
		{
			if (AllSlots[i] == SelectedSlot)
			{
				RestoreFocusIndex = i;
			}
		}
		W->Unequip(SelectedSlot);
		RestoreFocusList = EFocusList::None;
	}
	return FReply::Handled();
}

FReply SSCBuildScreen::SetPaint(FLinearColor Color, bool bTrim)
{
	if (USCWorkshopSubsystem* W = Workshop.Get())
	{
		FSCBotCosmetics Cosmetics = W->GetActiveBot().Cosmetics;
		(bTrim ? Cosmetics.Trim : Cosmetics.Paint) = Color;
		W->SetCosmetics(Cosmetics);
	}
	return FReply::Handled();
}

FReply SSCBuildScreen::NudgeShape(int32 Axis, float Delta)
{
	if (USCWorkshopSubsystem* W = Workshop.Get())
	{
		FSCBotCosmetics Cosmetics = W->GetActiveBot().Cosmetics;
		FVector Shape = Cosmetics.GetShape(SelectedSlot);
		Shape[Axis] += Delta;
		Cosmetics.SetShape(SelectedSlot, Shape);
		W->SetCosmetics(Cosmetics);
	}
	return FReply::Handled();
}

TSharedRef<SWidget> SSCBuildScreen::MakeStatRow(const FText& Name, TAttribute<FText> Value, TAttribute<float> Fraction, const FLinearColor& Color)
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SCUI::Label(Name, 13, SCUI::Muted(), true)
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(STextBlock).Text(Value).Font(SCUI::Font(15, true)).ColorAndOpacity(SCUI::Text())
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 12.f)
		[
			SCUI::Meter(Fraction, FSlateColor(Color))
		];
}

TSharedRef<SWidget> SSCBuildScreen::MakeStatsPanel()
{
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
					SCUI::Heading(LOCTEXT("StatsHeading", "LIVE STATS"), GetAccent())
				]

				// Weight class, the headline number
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
				[
					SNew(STextBlock)
					.Font(SCUI::Font(30, true))
					.Text_Lambda([this]() { return UEnum::GetDisplayValueAsText(GetStats().WeightClass).ToUpper(); })
					.ColorAndOpacity_Lambda([this]() { return FSlateColor(ClassColor(GetStats().WeightClass)); })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 14.f)
				[
					MakeStatRow(LOCTEXT("Mass", "Mass"),
						TAttribute<FText>::CreateLambda([this]()
						{
							const FSCBotStats Stats = GetStats();
							return FText::Format(LOCTEXT("MassValue", "{0} / {1} kg"), SCUI::OneDp(Stats.TotalMassKg), SCUI::OneDp(ClassLimit(Stats.WeightClass)));
						}),
						TAttribute<float>::CreateLambda([this]() { const FSCBotStats S = GetStats(); return S.TotalMassKg / ClassLimit(S.WeightClass); }),
						SCUI::Amber())
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					MakeStatRow(LOCTEXT("TopSpeed", "Top speed"),
						TAttribute<FText>::CreateLambda([this]() { return FText::Format(LOCTEXT("SpeedValue", "{0} m/s"), SCUI::OneDp(GetStats().TopSpeedMps)); }),
						TAttribute<float>::CreateLambda([this]() { return GetStats().TopSpeedMps / 10.f; }),
						SCUI::Cyan())
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					MakeStatRow(LOCTEXT("Launch", "Launch"),
						TAttribute<FText>::CreateLambda([this]() { return FText::Format(LOCTEXT("LaunchValue", "{0} m/s2"), SCUI::OneDp(GetStats().AccelerationMps2)); }),
						TAttribute<float>::CreateLambda([this]() { return GetStats().AccelerationMps2 / 10.f; }),
						SCUI::Cyan())
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					MakeStatRow(LOCTEXT("Power", "Power draw"),
						TAttribute<FText>::CreateLambda([this]() { return FText::Format(LOCTEXT("PowerValue", "{0} W"), WholeNumber(GetStats().PowerDrawWatts)); }),
						TAttribute<float>::CreateLambda([this]() { return GetStats().PowerDrawWatts / 1000.f; }),
						SCUI::Amber())
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					MakeStatRow(LOCTEXT("Runtime", "Runtime"),
						TAttribute<FText>::CreateLambda([this]() { return FText::Format(LOCTEXT("RuntimeValue", "{0} min"), SCUI::OneDp(GetStats().RuntimeMinutes)); }),
						TAttribute<float>::CreateLambda([this]() { return GetStats().RuntimeMinutes / 10.f; }),
						SCUI::Green())
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					MakeStatRow(LOCTEXT("Armor", "Armor"),
						TAttribute<FText>::CreateLambda([this]() { return WholeNumber(GetStats().ArmorRating); }),
						TAttribute<float>::CreateLambda([this]() { return GetStats().ArmorRating / 50.f; }),
						SCUI::Violet())
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					MakeStatRow(LOCTEXT("Damage", "Weapon damage"),
						TAttribute<FText>::CreateLambda([this]() { return SCUI::OneDp(GetStats().WeaponDamage); }),
						TAttribute<float>::CreateLambda([this]() { return GetStats().WeaponDamage / 80.f; }),
						SCUI::Magenta())
				]

				// Plain-language warnings
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Font(SCUI::Font(13))
					.ColorAndOpacity(SCUI::Magenta())
					.AutoWrapText(true)
					.Text_Lambda([this]()
					{
						TArray<FString> Lines;
						for (const FText& Warning : GetStats().Warnings)
						{
							Lines.Add(TEXT("! ") + Warning.ToString());
						}
						return FText::FromString(FString::Join(Lines, TEXT("\n")));
					})
				]
			]
		];
}

#undef LOCTEXT_NAMESPACE
