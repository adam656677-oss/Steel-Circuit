#include "Hub/SCHUD.h"

#include "Campaign/SCCampaignSubsystem.h"
#include "Core/SCGameSettings.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/GameInstance.h"
#include "Hub/SCCharacter.h"
#include "Hub/SCInteractionStation.h"
#include "Hub/SCPlayerController.h"

#define LOCTEXT_NAMESPACE "SCHUD"

namespace SCHUDStyle
{
	// Forged Voltage palette: cyan current, magenta night, gunmetal panels.
	const FLinearColor Cyan(0.25f, 0.88f, 1.f);
	const FLinearColor Magenta(1.f, 0.25f, 0.7f);
	const FLinearColor Steel(0.85f, 0.88f, 0.92f);
	const FLinearColor Panel(0.02f, 0.03f, 0.05f, 0.82f);
}

void ASCHUD::ShowPanel(const FText& Text, float Seconds)
{
	PanelText = Text;
	PanelHideTime = GetWorld()->GetTimeSeconds() + Seconds;
}

void ASCHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}
	// A bench screen covers the view; the banner and prompt would only show through it.
	if (const ASCPlayerController* PC = Cast<ASCPlayerController>(GetOwningPlayerController()); PC && PC->IsBenchOpen())
	{
		return;
	}
	DrawBeatBanner();
	DrawPrompt();
	DrawPanel();
}

void ASCHUD::DrawBeatBanner()
{
	const UGameInstance* GameInstance = GetGameInstance();
	const USCCampaignSubsystem* Campaign = GameInstance ? GameInstance->GetSubsystem<USCCampaignSubsystem>() : nullptr;
	UFont* Font = GEngine->GetMediumFont();

	const FText Edition = USCGameSettings::IsNeonLeagueAvailable()
		? LOCTEXT("FullEdition", "STEEL CIRCUIT")
		: LOCTEXT("SchoolEdition", "STEEL CIRCUIT: SCHOOL LEAGUE");
	DrawText(Edition.ToString(), SCHUDStyle::Steel, 32.f, 24.f, Font, 1.2f);

	FSCStoryBeat Beat;
	if (Campaign && Campaign->GetCurrentBeat(Beat))
	{
		const bool bNight = Beat.Track == ESCStoryTrack::Night;
		const FString Line = FString::Printf(TEXT("%s  %s  |  %s  |  %s"),
			bNight ? TEXT("NIGHT") : (Beat.Track == ESCStoryTrack::Day ? TEXT("DAY") : TEXT("PROLOGUE")),
			*Beat.BeatId.ToString(), *Beat.Title.ToString(), *Beat.CalendarLabel);
		DrawText(Line, bNight ? SCHUDStyle::Magenta : SCHUDStyle::Cyan, 32.f, 52.f, Font, 1.f);
	}
	else if (!Campaign || Campaign->GetBeatCount() == 0)
	{
		DrawText(TEXT("No campaign data yet: run sc_build_all in the editor."), SCHUDStyle::Magenta, 32.f, 52.f, Font, 1.f);
	}
}

void ASCHUD::DrawPrompt()
{
	const ASCCharacter* Character = Cast<ASCCharacter>(GetOwningPawn());
	const ASCInteractionStation* Station = Character ? Character->GetFocusedStation() : nullptr;
	if (!Station)
	{
		return;
	}

	UFont* Font = GEngine->GetLargeFont();
	const FString Prompt = Station->GetPrompt().ToString();
	float Width = 0.f, Height = 0.f;
	GetTextSize(Prompt, Width, Height, Font, 1.f);
	const float X = (Canvas->ClipX - Width) * 0.5f;
	const float Y = Canvas->ClipY * 0.80f;
	DrawRect(SCHUDStyle::Panel, X - 18.f, Y - 10.f, Width + 36.f, Height + 20.f);
	DrawText(Prompt, SCHUDStyle::Cyan, X, Y, Font, 1.f);
}

void ASCHUD::DrawPanel()
{
	if (PanelText.IsEmpty() || GetWorld()->GetTimeSeconds() > PanelHideTime)
	{
		return;
	}

	UFont* Font = GEngine->GetMediumFont();
	TArray<FString> Lines;
	PanelText.ToString().ParseIntoArrayLines(Lines, false);

	const float LineHeight = 22.f;
	float MaxWidth = 0.f;
	for (const FString& Line : Lines)
	{
		float W = 0.f, H = 0.f;
		GetTextSize(Line, W, H, Font, 1.f);
		MaxWidth = FMath::Max(MaxWidth, W);
	}

	const float X = Canvas->ClipX - MaxWidth - 64.f;
	float Y = 96.f;
	DrawRect(SCHUDStyle::Panel, X - 20.f, Y - 14.f, MaxWidth + 40.f, Lines.Num() * LineHeight + 28.f);
	for (int32 I = 0; I < Lines.Num(); ++I)
	{
		const bool bAlert = Lines[I].StartsWith(TEXT("!"));
		const FLinearColor Color = I == 0 ? SCHUDStyle::Cyan : (bAlert ? SCHUDStyle::Magenta : SCHUDStyle::Steel);
		DrawText(Lines[I], Color, X, Y, Font, 1.f);
		Y += LineHeight;
	}
}

#undef LOCTEXT_NAMESPACE
