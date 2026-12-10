#include "Hub/SCPlayerController.h"

#include "Bots/SCBotPawn.h"
#include "Campaign/SCCampaignSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "Hub/SCInputConfig.h"
#include "UI/SSCBuildScreen.h"
#include "UI/SSCCodingScreen.h"
#include "UI/SSCWiringScreen.h"
#include "Workshop/SCWorkshopSubsystem.h"

namespace
{
	/** Above the HUD canvas, below the console. */
	constexpr int32 BenchZOrder = 50;
}

USCInputConfig* ASCPlayerController::GetInputConfig()
{
	if (!InputConfig)
	{
		InputConfig = NewObject<USCInputConfig>(this, TEXT("InputConfig"));
		InputConfig->Build();
	}
	return InputConfig;
}

void ASCPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		// A bot pawn may already be possessed (arena levels): it uses the driving layout instead.
		USCInputConfig* Config = GetInputConfig();
		Input->AddMappingContext(Cast<ASCBotPawn>(GetPawn()) ? Config->BotContext : Config->OnFootContext, 0);
	}
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
}

void ASCPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RemoveBenchWidget();
	Super::EndPlay(EndPlayReason);
}

bool ASCPlayerController::OpenBench(ESCBench Bench)
{
	if (BenchScreen.IsValid() || !IsLocalController())
	{
		return false;
	}
	UGameInstance* GameInstance = GetGameInstance();
	USCWorkshopSubsystem* Workshop = GameInstance ? GameInstance->GetSubsystem<USCWorkshopSubsystem>() : nullptr;
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (!Workshop || !Viewport)
	{
		return false;
	}

	switch (Bench)
	{
	case ESCBench::Build: BenchScreen = SNew(SSCBuildScreen, Workshop); break;
	case ESCBench::Wiring: BenchScreen = SNew(SSCWiringScreen, Workshop); break;
	case ESCBench::Coding: BenchScreen = SNew(SSCCodingScreen, Workshop); break;
	}
	if (!BenchScreen.IsValid())
	{
		return false;
	}
	BenchScreen->OnCloseRequested.BindUObject(this, &ASCPlayerController::CloseBench);
	Viewport->AddViewportWidgetContent(BenchScreen.ToSharedRef(), BenchZOrder);

	FInputModeUIOnly Mode;
	const TSharedPtr<SWidget> Focus = BenchScreen->GetInitialFocus();
	Mode.SetWidgetToFocus(Focus.IsValid() ? Focus : StaticCastSharedPtr<SWidget>(BenchScreen));
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
	bShowMouseCursor = true;
	SetIgnoreMoveInput(true);
	SetIgnoreLookInput(true);
	return true;
}

void ASCPlayerController::CloseBench()
{
	if (!BenchScreen.IsValid())
	{
		return;
	}
	RemoveBenchWidget();

	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
	ResetIgnoreMoveInput();
	ResetIgnoreLookInput();

	// Leaving a bench is a natural save point: parts, wiring and code all live in the save.
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (const USCCampaignSubsystem* Campaign = GameInstance->GetSubsystem<USCCampaignSubsystem>())
		{
			Campaign->SaveCampaign();
		}
	}
}

void ASCPlayerController::RemoveBenchWidget()
{
	if (!BenchScreen.IsValid())
	{
		return;
	}
	// Keep the widget alive until this function returns: CloseBench can be called from its own key handler.
	const TSharedRef<SSCBenchScreen> Screen = BenchScreen.ToSharedRef();
	BenchScreen.Reset();
	if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
	{
		Viewport->RemoveViewportWidgetContent(Screen);
	}
}
