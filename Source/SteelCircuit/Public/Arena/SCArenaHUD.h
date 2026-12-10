#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SCArenaHUD.generated.h"

class ASCBotPawn;

/**
 * Fight HUD drawn with the canvas: per-part health, heat, Overcharge and battery for both bots,
 * the round clock and banner, and the Training Mode overlay (frame data, input display, dummy settings).
 */
UCLASS()
class STEELCIRCUIT_API ASCArenaHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawBotPanel(const ASCBotPawn* Bot, float X, float Y, bool bRightAligned);
	void DrawBar(float X, float Y, float Width, float Height, float Fraction, const FLinearColor& Fill, const FString& Label, bool bRightAligned);
	void DrawClockAndBanner();
	void DrawTrainingOverlay(const ASCBotPawn* Bot);
	void DrawLockOnMarker(const ASCBotPawn* Bot);
	void DrawAssistLog(const ASCBotPawn* Bot);
	void DrawPanel(float X, float Y, float W, float H);
	void Line(const FString& Text, float X, float& Y, const FLinearColor& Color, bool bRightAligned = false, float Scale = 1.f);
};
