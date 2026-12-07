#include "Hub/SCInputConfig.h"

#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

namespace SCInput
{
	UInputAction* MakeAction(UObject* Outer, const TCHAR* Name, EInputActionValueType ValueType)
	{
		UInputAction* Action = NewObject<UInputAction>(Outer, Name);
		Action->ValueType = ValueType;
		return Action;
	}

	UInputModifierNegate* Negate(UObject* Outer, bool bX, bool bY)
	{
		UInputModifierNegate* Modifier = NewObject<UInputModifierNegate>(Outer);
		Modifier->bX = bX;
		Modifier->bY = bY;
		Modifier->bZ = false;
		return Modifier;
	}

	/** Maps a 1D key onto the forward (Y) axis of a 2D action. */
	UInputModifierSwizzleAxis* ToY(UObject* Outer)
	{
		UInputModifierSwizzleAxis* Modifier = NewObject<UInputModifierSwizzleAxis>(Outer);
		Modifier->Order = EInputAxisSwizzle::YXZ;
		return Modifier;
	}
}

void USCInputConfig::Build()
{
	using namespace SCInput;

	Move = MakeAction(this, TEXT("IA_Move"), EInputActionValueType::Axis2D);
	Look = MakeAction(this, TEXT("IA_Look"), EInputActionValueType::Axis2D);
	Jump = MakeAction(this, TEXT("IA_Jump"), EInputActionValueType::Boolean);
	Interact = MakeAction(this, TEXT("IA_Interact"), EInputActionValueType::Boolean);

	OnFootContext = NewObject<UInputMappingContext>(this, TEXT("IMC_OnFoot"));
	UInputMappingContext* C = OnFootContext;

	// WASD into one 2D move vector: X = right, Y = forward.
	C->MapKey(Move, EKeys::W).Modifiers.Add(ToY(C));
	{
		FEnhancedActionKeyMapping& S = C->MapKey(Move, EKeys::S);
		S.Modifiers.Add(ToY(C));
		S.Modifiers.Add(Negate(C, true, true));
	}
	C->MapKey(Move, EKeys::A).Modifiers.Add(Negate(C, true, false));
	C->MapKey(Move, EKeys::D);
	C->MapKey(Move, EKeys::Gamepad_Left2D).Modifiers.Add(NewObject<UInputModifierDeadZone>(C));

	// Mouse Y is inverted relative to the stick; matches the Unreal third-person template.
	C->MapKey(Look, EKeys::Mouse2D).Modifiers.Add(Negate(C, false, true));
	C->MapKey(Look, EKeys::Gamepad_Right2D).Modifiers.Add(NewObject<UInputModifierDeadZone>(C));

	C->MapKey(Jump, EKeys::SpaceBar);
	C->MapKey(Jump, EKeys::Gamepad_FaceButton_Bottom);

	C->MapKey(Interact, EKeys::E);
	C->MapKey(Interact, EKeys::Gamepad_FaceButton_Left);
}
