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

	BuildBot();
}

void USCInputConfig::BuildBot()
{
	using namespace SCInput;

	LightAttack = MakeAction(this, TEXT("IA_LightAttack"), EInputActionValueType::Boolean);
	HeavyAttack = MakeAction(this, TEXT("IA_HeavyAttack"), EInputActionValueType::Boolean);
	SpecialAttack = MakeAction(this, TEXT("IA_SpecialAttack"), EInputActionValueType::Boolean);
	Block = MakeAction(this, TEXT("IA_Block"), EInputActionValueType::Boolean);
	Dash = MakeAction(this, TEXT("IA_Dash"), EInputActionValueType::Boolean);
	Overcharge = MakeAction(this, TEXT("IA_Overcharge"), EInputActionValueType::Boolean);
	LockOn = MakeAction(this, TEXT("IA_LockOn"), EInputActionValueType::Boolean);
	BroadcastCamera = MakeAction(this, TEXT("IA_BroadcastCamera"), EInputActionValueType::Boolean);
	TrainingOverlay = MakeAction(this, TEXT("IA_TrainingOverlay"), EInputActionValueType::Boolean);
	TrainingDummy = MakeAction(this, TEXT("IA_TrainingDummy"), EInputActionValueType::Boolean);
	TrainingReset = MakeAction(this, TEXT("IA_TrainingReset"), EInputActionValueType::Boolean);
	TrainingWeapon = MakeAction(this, TEXT("IA_TrainingWeapon"), EInputActionValueType::Boolean);
	TrainingMoveset = MakeAction(this, TEXT("IA_TrainingMoveset"), EInputActionValueType::Boolean);

	BotContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Bot"));
	UInputMappingContext* C = BotContext;

	C->MapKey(Move, EKeys::W).Modifiers.Add(ToY(C));
	{
		FEnhancedActionKeyMapping& S = C->MapKey(Move, EKeys::S);
		S.Modifiers.Add(ToY(C));
		S.Modifiers.Add(Negate(C, true, true));
	}
	C->MapKey(Move, EKeys::A).Modifiers.Add(Negate(C, true, false));
	C->MapKey(Move, EKeys::D);
	C->MapKey(Move, EKeys::Gamepad_Left2D).Modifiers.Add(NewObject<UInputModifierDeadZone>(C));
	C->MapKey(Look, EKeys::Mouse2D).Modifiers.Add(Negate(C, false, true));
	C->MapKey(Look, EKeys::Gamepad_Right2D).Modifiers.Add(NewObject<UInputModifierDeadZone>(C));

	C->MapKey(LightAttack, EKeys::LeftMouseButton);
	C->MapKey(LightAttack, EKeys::Gamepad_FaceButton_Left);
	C->MapKey(HeavyAttack, EKeys::RightMouseButton);
	C->MapKey(HeavyAttack, EKeys::Gamepad_FaceButton_Top);
	C->MapKey(SpecialAttack, EKeys::Q);
	C->MapKey(SpecialAttack, EKeys::Gamepad_FaceButton_Right);
	C->MapKey(Block, EKeys::LeftShift);
	C->MapKey(Block, EKeys::Gamepad_LeftShoulder);
	C->MapKey(Dash, EKeys::SpaceBar);
	C->MapKey(Dash, EKeys::Gamepad_FaceButton_Bottom);
	C->MapKey(Overcharge, EKeys::F);
	C->MapKey(Overcharge, EKeys::Gamepad_RightTrigger);
	C->MapKey(LockOn, EKeys::Tab);
	C->MapKey(LockOn, EKeys::Gamepad_RightThumbstick);

	C->MapKey(BroadcastCamera, EKeys::V);
	C->MapKey(BroadcastCamera, EKeys::Gamepad_LeftThumbstick);

	C->MapKey(TrainingOverlay, EKeys::F1);
	C->MapKey(TrainingOverlay, EKeys::Gamepad_Special_Left);
	C->MapKey(TrainingDummy, EKeys::F2);
	C->MapKey(TrainingDummy, EKeys::Gamepad_DPad_Up);
	C->MapKey(TrainingReset, EKeys::F3);
	C->MapKey(TrainingReset, EKeys::Gamepad_DPad_Down);
	C->MapKey(TrainingWeapon, EKeys::F4);
	C->MapKey(TrainingWeapon, EKeys::Gamepad_DPad_Right);
	C->MapKey(TrainingMoveset, EKeys::F5);
	C->MapKey(TrainingMoveset, EKeys::Gamepad_DPad_Left);
}
