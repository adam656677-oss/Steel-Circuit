#include "Core/SCGameMode.h"

#include "Hub/SCCharacter.h"
#include "Hub/SCHUD.h"
#include "Hub/SCPlayerController.h"

ASCGameMode::ASCGameMode()
{
	DefaultPawnClass = ASCCharacter::StaticClass();
	PlayerControllerClass = ASCPlayerController::StaticClass();
	HUDClass = ASCHUD::StaticClass();
}
