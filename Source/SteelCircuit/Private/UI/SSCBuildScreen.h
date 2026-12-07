#pragma once

#include "CoreMinimal.h"
#include "UI/SSCBenchScreen.h"

class SVerticalBox;
class SButton;
class USCBotPartDefinition;

/**
 * Build bench (GDD section 8): pick a slot, pick a part, watch the live stats. Each part shows what
 * it would change before it is fitted. Adam's bench adds paint and free shaping, which are cosmetic.
 */
class SSCBuildScreen : public SSCBenchScreen
{
public:
	SLATE_BEGIN_ARGS(SSCBuildScreen) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, USCWorkshopSubsystem* InWorkshop);

	virtual TSharedPtr<SWidget> GetInitialFocus() const override;

protected:
	virtual void OnWorkshopChanged() override;

private:
	void RebuildSlots();
	void RebuildParts();
	void RebuildStyle();

	FReply SelectSlot(ESCPartSlot Slot);
	FReply EquipPart(TWeakObjectPtr<USCBotPartDefinition> Part, int32 Index);
	FReply RemovePart();
	FReply SetPaint(FLinearColor Color, bool bTrim);
	FReply NudgeShape(int32 Axis, float Delta);

	TSharedRef<SWidget> MakeStatsPanel();
	TSharedRef<SWidget> MakeStatRow(const FText& Name, TAttribute<FText> Value, TAttribute<float> Fraction, const FLinearColor& Color);

	FSCBotStats GetStats() const;
	FText DeltaText(const FSCBotStats& Before, const FSCBotStats& After) const;

	ESCPartSlot SelectedSlot = ESCPartSlot::Chassis;

	TSharedPtr<SVerticalBox> SlotList;
	TSharedPtr<SVerticalBox> PartList;
	TSharedPtr<SVerticalBox> StylePanel;
	TArray<TSharedPtr<SButton>> SlotButtons;
	TArray<TSharedPtr<SButton>> PartButtons;

	/** Which list should get focus back after a rebuild (lists are rebuilt when the bot changes). */
	enum class EFocusList : uint8 { None, Slots, Parts };
	EFocusList RestoreFocusList = EFocusList::None;
	int32 RestoreFocusIndex = 0;

	/** Cached once per frame: the stats lambdas all read this. */
	mutable FSCBotStats CachedStats;
	mutable uint64 CachedFrame = MAX_uint64;
};
