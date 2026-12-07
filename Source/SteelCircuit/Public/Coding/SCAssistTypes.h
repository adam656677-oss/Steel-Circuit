#pragma once

#include "CoreMinimal.h"
#include "SCAssistTypes.generated.h"

/**
 * Assist code (GDD section 10). The player pilots every move live; assist code is the
 * automated layer on top: sensor-triggered behaviours like bracing for a hit.
 */

/** What starts a handler. */
UENUM(BlueprintType)
enum class ESCAssistEvent : uint8
{
	MatchStart,
	ImpactDetected,
	ProximityToEdge,
	HeatCritical,
	BatteryLow,
	EnemyClose
};

/** Readings a condition can test. */
UENUM(BlueprintType)
enum class ESCAssistSensor : uint8
{
	/** Size of the last hit, 0 to 100. */
	ImpactForce,
	/** Metres to the nearest arena edge or pit. */
	EdgeDistance,
	/** Weapon heat, 0 to 100 percent. */
	Heat,
	/** Battery charge, 0 to 100 percent. */
	Battery,
	/** Metres to the opponent. */
	EnemyDistance,
	/** Metres per second. */
	Speed
};

UENUM(BlueprintType)
enum class ESCCompareOp : uint8
{
	Less,
	LessEqual,
	Greater,
	GreaterEqual,
	Equal,
	NotEqual
};

/** What assist code can do. None of these steer or attack: the player does that. */
UENUM(BlueprintType)
enum class ESCAssistAction : uint8
{
	/** Stiffen the chassis for an incoming hit. */
	Brace,
	/** Cut drive power before the bot rolls over an edge. */
	AutoBrake,
	/** Dump weapon heat at the cost of a short weapon pause. */
	EmergencyVent,
	/** Nudge the bot back from an edge. */
	EvadeEdge,
	/** Pre-spin the weapon motor. */
	SpinUpWeapon,
	/** Pause this handler for Value seconds. */
	Wait
};

UENUM(BlueprintType)
enum class ESCBlockKind : uint8
{
	/** Starts a handler: "on heat_critical:". */
	Event,
	Action,
	/** "if heat > 80:" Closed by Else or End. */
	If,
	/** Ends the true branch of an If; closed by End. */
	Else,
	/** "repeat 3:" Closed by End. */
	Repeat,
	/** Closes an If, Else or Repeat. Has no line in the code view (Python closes blocks by indentation). */
	End
};

/** One block in the editor, one line in the code view. Only the fields its Kind uses matter. */
USTRUCT(BlueprintType)
struct STEELCIRCUIT_API FSCAssistBlock
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Assist")
	ESCBlockKind Kind = ESCBlockKind::Action;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Assist")
	ESCAssistEvent Event = ESCAssistEvent::ImpactDetected;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Assist")
	ESCAssistAction Action = ESCAssistAction::Brace;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Assist")
	ESCAssistSensor Sensor = ESCAssistSensor::ImpactForce;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Assist")
	ESCCompareOp Op = ESCCompareOp::Greater;

	/** If: the number compared against. Wait: seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Assist")
	float Value = 0.f;

	/** Repeat: how many times. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Assist")
	int32 Count = 1;

	static FSCAssistBlock MakeEvent(ESCAssistEvent InEvent);
	static FSCAssistBlock MakeAction(ESCAssistAction InAction, float InValue = 0.f);
	static FSCAssistBlock MakeIf(ESCAssistSensor InSensor, ESCCompareOp InOp, float InValue);
	static FSCAssistBlock MakeElse();
	static FSCAssistBlock MakeRepeat(int32 InCount);
	static FSCAssistBlock MakeEnd();

	bool operator==(const FSCAssistBlock& Other) const;
	bool operator!=(const FSCAssistBlock& Other) const { return !(*this == Other); }
};

/**
 * A program is a flat list of blocks. Each Event block starts a handler that runs to the next Event.
 * Flat storage keeps one block per row in the editor and one line per block in the code view,
 * which is what lets Debug Mode highlight "the current line" in both at once.
 */
USTRUCT(BlueprintType)
struct STEELCIRCUIT_API FSCAssistProgram
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Assist")
	TArray<FSCAssistBlock> Blocks;

	bool operator==(const FSCAssistProgram& Other) const { return Blocks == Other.Blocks; }
};

/** A problem in a program, pointing at a block (editor) or a line (code view). */
struct STEELCIRCUIT_API FSCAssistError
{
	/** Block index, or INDEX_NONE. */
	int32 BlockIndex = INDEX_NONE;
	/** 1-based line in the code view, or 0. */
	int32 Line = 0;
	FText Message;
};

/** What the sensors read when an event fires. */
USTRUCT(BlueprintType)
struct STEELCIRCUIT_API FSCAssistSensors
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Assist")
	float ImpactForce = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Assist")
	float EdgeDistance = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Assist")
	float Heat = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Assist")
	float Battery = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Assist")
	float EnemyDistance = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Assist")
	float Speed = 0.f;

	float Get(ESCAssistSensor Sensor) const;
	void Set(ESCAssistSensor Sensor, float Value);
};

/** One action the runtime asks the bot to perform. */
struct STEELCIRCUIT_API FSCAssistOutput
{
	ESCAssistAction Action = ESCAssistAction::Brace;
	/** The block that issued it, for Debug Mode. */
	int32 BlockIndex = INDEX_NONE;
	/** Runtime clock when it fired, in seconds. */
	float Time = 0.f;
};

/** Names shared by the block editor, the code view and the parser. */
namespace SCAssistNames
{
	STEELCIRCUIT_API FString EventKeyword(ESCAssistEvent Event);
	STEELCIRCUIT_API FString SensorKeyword(ESCAssistSensor Sensor);
	STEELCIRCUIT_API FString ActionKeyword(ESCAssistAction Action);
	STEELCIRCUIT_API FString OpSymbol(ESCCompareOp Op);
	STEELCIRCUIT_API bool Compare(float A, ESCCompareOp Op, float B);

	/** Plain-language name for the block palette, e.g. "Heat critical". */
	STEELCIRCUIT_API FText EventLabel(ESCAssistEvent Event);
	STEELCIRCUIT_API FText ActionLabel(ESCAssistAction Action);
	STEELCIRCUIT_API FText SensorLabel(ESCAssistSensor Sensor);

	/** Sensible range for each sensor, for the editor's stepper and the test panel. */
	STEELCIRCUIT_API FVector2f SensorRange(ESCAssistSensor Sensor);
	STEELCIRCUIT_API float SensorStep(ESCAssistSensor Sensor);
}
