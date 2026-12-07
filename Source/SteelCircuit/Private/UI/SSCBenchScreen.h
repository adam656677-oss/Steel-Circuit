#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Workshop/SCWorkshopTypes.h"

class USCWorkshopSubsystem;

/**
 * Base for the three bench screens: the frame (title, tutorial coach, controls line), closing on
 * Esc or gamepad B, and refreshing when the workshop changes.
 */
class SSCBenchScreen : public SCompoundWidget
{
public:
	virtual ~SSCBenchScreen() override;

	/** Where keyboard and gamepad focus starts. */
	virtual TSharedPtr<SWidget> GetInitialFocus() const = 0;

	FSimpleDelegate OnCloseRequested;

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

	static bool IsBackKey(const FKey& Key);
	static bool IsAcceptKey(const FKey& Key);

protected:
	void InitBench(USCWorkshopSubsystem* InWorkshop, ESCBench InBench);

	/** Called after any workshop change. */
	virtual void OnWorkshopChanged() {}

	/** Title bar, coach panel, the body, and a line naming the controls. */
	TSharedRef<SWidget> MakeFrame(const FText& Title, TSharedRef<SWidget> Body, const FText& Controls);

	/** Moves keyboard and gamepad focus to Widget. */
	static void Focus(const TSharedPtr<SWidget>& Widget);

	bool IsNight() const;
	FLinearColor GetAccent() const { return SCUI_AccentFor(IsNight()); }

	TWeakObjectPtr<USCWorkshopSubsystem> Workshop;
	ESCBench Bench = ESCBench::Build;

private:
	static FLinearColor SCUI_AccentFor(bool bNight);

	EVisibility GetCoachVisibility() const;
	FText GetCoachName() const;
	FText GetCoachLine() const;
	FText GetCoachProgress() const;
	FText GetBotName() const;

	FDelegateHandle ChangedHandle;
};
