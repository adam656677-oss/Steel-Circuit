#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SCArenaHUD.generated.h"

class ASCBotPawn;

/**
 * Fight HUD drawn with the canvas: per-part health, heat, Overcharge and battery for both bots,
 * the round clock and banner, and the Training Mode overlay (frame data, input display, dummy settings).
 * Around the fight it draws the broadcast package: entrance cards, the countdown, the replay
 * letterbox, the judges' scorecards, the Arena Workshop repair board and the series board.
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
	void DrawLetterbox(float Amount);
	void DrawSeriesStrip(const class ASCArenaGameMode* Mode);
	void DrawEntranceCard(const class ASCArenaGameMode* Mode);
	void DrawCountdown(const class ASCArenaGameMode* Mode);
	void DrawReplayTag(const class ASCArenaGameMode* Mode);
	void DrawResult(const class ASCArenaGameMode* Mode);
	void DrawScorecards(const class ASCArenaGameMode* Mode, float Top);
	void DrawPitStop(const class ASCArenaGameMode* Mode);
	void DrawSeriesBoard(const class ASCArenaGameMode* Mode);
	void DrawPrompt(const class ASCArenaGameMode* Mode);
	void Centered(const FString& Text, float Y, const FLinearColor& Color, float Scale, bool bLarge = true);
	void Line(const FString& Text, float X, float& Y, const FLinearColor& Color, bool bRightAligned = false, float Scale = 1.f);
};
