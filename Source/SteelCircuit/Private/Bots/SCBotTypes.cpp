#include "Bots/SCBotTypes.h"

#include "Bots/SCBotPartDefinition.h"

USCBotPartDefinition* FSCBotLoadout::GetPart(ESCPartSlot Slot) const
{
	const TObjectPtr<USCBotPartDefinition>* Found = Parts.Find(Slot);
	return Found ? Found->Get() : nullptr;
}
