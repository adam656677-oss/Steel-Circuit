#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SCHUD.generated.h"

/**
 * Phase 0 heads-up display drawn with the canvas: current story beat, the interact prompt,
 * and a readout panel for stations. Replaced by styled UMG screens in Phase 1.
 */
UCLASS()
class STEELCIRCUIT_API ASCHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	/** Shows a multi-line panel for a few seconds (the station readouts). */
	void ShowPanel(const FText& Text, float Seconds = 12.f);

private:
	void DrawBeatBanner();
	void DrawPrompt();
	void DrawPanel();

	FText PanelText;
	double PanelHideTime = 0.0;
};
