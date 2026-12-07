#include "Hub/SCPlayerController.h"

#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Hub/SCInputConfig.h"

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
		Input->AddMappingContext(GetInputConfig()->OnFootContext, 0);
	}
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
}
