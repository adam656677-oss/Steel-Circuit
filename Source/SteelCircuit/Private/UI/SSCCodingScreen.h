#pragma once

#include "Coding/SCAssistTypes.h"
#include "CoreMinimal.h"
#include "UI/SSCBenchScreen.h"

class SButton;
class SMultiLineEditableTextBox;
class SVerticalBox;

/**
 * Coding bench (GDD section 10). Left: the block palette. Middle: the program as blocks, with the
 * selected block's settings. Right: the same program as Python-flavoured code (editable), and the
 * test panel: fire an event with chosen sensor readings and watch which blocks and lines run.
 */
class SSCCodingScreen : public SSCBenchScreen
{
public:
	SLATE_BEGIN_ARGS(SSCCodingScreen) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, USCWorkshopSubsystem* InWorkshop);

	virtual TSharedPtr<SWidget> GetInitialFocus() const override { return FirstPaletteButton; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

protected:
	virtual void OnWorkshopChanged() override;

private:
	// Building the panels
	TSharedRef<SWidget> MakePalette();
	TSharedRef<SWidget> MakeProgramColumn();
	TSharedRef<SWidget> MakeCodeColumn();
	TSharedRef<SWidget> MakeTestPanel();
	void RebuildBlocks();
	void RebuildCode();
	void RebuildParams();

	// Editing
	void Commit();
	FReply Insert(TArray<FSCAssistBlock> Blocks);
	FReply SelectBlock(int32 Index);
	FReply DeleteSelected();
	bool CanDeleteSelected() const;
	bool CanMoveSelected(int32 Direction) const;
	FReply MoveSelected(int32 Direction);
	FReply CycleEvent(int32 Direction);
	FReply CycleAction(int32 Direction);
	FReply CycleSensor(int32 Direction);
	FReply CycleOp(int32 Direction);
	FReply NudgeValue(int32 Direction);
	FReply NudgeCount(int32 Direction);

	// Code view
	FReply BeginEditCode();
	FReply ApplyCode();
	FReply CancelEditCode();

	// Test panel
	FReply CycleTestEvent(int32 Direction);
	FReply NudgeSensor(ESCAssistSensor Sensor, int32 Direction);
	FReply RunTest();

	FSCAssistBlock* GetSelected();
	const FSCAssistBlock* GetSelected() const;
	FText BlockLabel(const FSCAssistBlock& Block) const;
	FText GetStatusText() const;
	FSlateColor GetStatusColor() const;

	FSCAssistProgram Program;
	int32 Selected = INDEX_NONE;
	ESCBlockKind ParamsShownFor = ESCBlockKind::End;
	int32 ParamsShownIndex = INDEX_NONE;
	bool bParamsShownWait = false;
	bool bApplyingOwnChange = false;
	bool bRestoreBlockFocus = false;

	// Debug Mode
	TArray<int32> Trace;
	FText RunLog;
	ESCAssistEvent TestEvent = ESCAssistEvent::HeatCritical;
	FSCAssistSensors TestSensors;

	// Code editing
	bool bEditingCode = false;
	FText CodeError;

	TSharedPtr<SWidget> FirstPaletteButton;
	TSharedPtr<SVerticalBox> BlockList;
	TSharedPtr<SVerticalBox> CodeListing;
	TSharedPtr<SVerticalBox> ParamPanel;
	TSharedPtr<SMultiLineEditableTextBox> CodeBox;
	TArray<TSharedPtr<SButton>> BlockButtons;
};
