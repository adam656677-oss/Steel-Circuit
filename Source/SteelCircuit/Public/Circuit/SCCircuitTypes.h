#pragma once

#include "CoreMinimal.h"
#include "SCCircuitTypes.generated.h"

/** Parts on the wiring board (GDD section 9). */
UENUM(BlueprintType)
enum class ESCCircuitComponentType : uint8
{
	Battery,
	Fuse,
	DriveMotor,
	WeaponMotor,
	Sensor,
	Resistor
};

/** Every board component has a positive and a negative terminal. */
UENUM(BlueprintType)
enum class ESCPin : uint8
{
	Positive,
	Negative
};

USTRUCT(BlueprintType)
struct STEELCIRCUIT_API FSCCircuitComponent
{
	GENERATED_BODY()

	/** Unique on the board, e.g. "Battery", "LeftMotor". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Circuit")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Circuit")
	ESCCircuitComponentType Type = ESCCircuitComponentType::Resistor;

	/** Battery: open-circuit voltage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Circuit")
	float Voltage = 0.f;

	/** Battery: internal resistance. Loads and fuses: their resistance. Ohms. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Circuit")
	float ResistanceOhms = 1.f;

	/** Loads: the voltage they are designed to run at. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Circuit")
	float RatedVoltage = 12.f;

	/** Fuse: current at which it blows. Amps. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Circuit")
	float RatedCurrentAmps = 0.f;

	static FSCCircuitComponent MakeBattery(FName InId, float InVoltage, float InternalOhms);
	static FSCCircuitComponent MakeFuse(FName InId, float RatingAmps);
	static FSCCircuitComponent MakeLoad(FName InId, ESCCircuitComponentType InType, float Ohms, float InRatedVoltage);
};

USTRUCT(BlueprintType)
struct STEELCIRCUIT_API FSCTerminal
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Circuit")
	FName ComponentId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Circuit")
	ESCPin Pin = ESCPin::Positive;
};

/** A wire the player drags between two terminals. */
USTRUCT(BlueprintType)
struct STEELCIRCUIT_API FSCWire
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Circuit")
	FSCTerminal A;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Circuit")
	FSCTerminal B;

	static FSCWire Connect(FName ComponentA, ESCPin PinA, FName ComponentB, ESCPin PinB);
};

USTRUCT(BlueprintType)
struct STEELCIRCUIT_API FSCCircuitBoard
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Circuit")
	TArray<FSCCircuitComponent> Components;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Circuit")
	TArray<FSCWire> Wires;
};

/** Problems the diagnostic panel names in plain language. */
UENUM(BlueprintType)
enum class ESCCircuitIssue : uint8
{
	NoBattery,
	ShortCircuit,
	FuseBlown,
	OpenCircuit,
	ReversedPolarity,
	Undervoltage,
	Overvoltage,
	NoFuse
};

UENUM(BlueprintType)
enum class ESCDiagnosticSeverity : uint8
{
	/** Shown, but the bot can still fight. */
	Warning,
	/** Battle stays locked until fixed. */
	Blocking
};

USTRUCT(BlueprintType)
struct STEELCIRCUIT_API FSCCircuitDiagnostic
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Circuit")
	ESCCircuitIssue Issue = ESCCircuitIssue::OpenCircuit;

	UPROPERTY(BlueprintReadOnly, Category = "Circuit")
	ESCDiagnosticSeverity Severity = ESCDiagnosticSeverity::Warning;

	/** The component the problem is on (None for board-wide problems). */
	UPROPERTY(BlueprintReadOnly, Category = "Circuit")
	FName ComponentId;

	UPROPERTY(BlueprintReadOnly, Category = "Circuit")
	FText Message;
};

USTRUCT(BlueprintType)
struct STEELCIRCUIT_API FSCComponentReading
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Circuit")
	FName Id;

	/** Positive terminal minus negative terminal. Negative means wired backwards. */
	UPROPERTY(BlueprintReadOnly, Category = "Circuit")
	float VoltageAcross = 0.f;

	/** Current flowing from the positive to the negative terminal. */
	UPROPERTY(BlueprintReadOnly, Category = "Circuit")
	float CurrentAmps = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Circuit")
	float PowerWatts = 0.f;

	/** Loads: power delivered divided by rated power, (V / Vrated)^2. Zero when reversed. */
	UPROPERTY(BlueprintReadOnly, Category = "Circuit")
	float PowerFraction = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Circuit")
	bool bReversed = false;

	/** Both terminals have at least one wire. */
	UPROPERTY(BlueprintReadOnly, Category = "Circuit")
	bool bConnected = false;

	/** Fuses only. */
	UPROPERTY(BlueprintReadOnly, Category = "Circuit")
	bool bBlown = false;
};

/** What a board does when powered, and what that means in the arena. */
USTRUCT(BlueprintType)
struct STEELCIRCUIT_API FSCCircuitResult
{
	GENERATED_BODY()

	/** No blocking diagnostics: the Battle button can unlock. */
	UPROPERTY(BlueprintReadOnly, Category = "Circuit")
	bool bBattleReady = false;

	/** Current leaving the battery's positive terminal. */
	UPROPERTY(BlueprintReadOnly, Category = "Circuit")
	float BatteryCurrentAmps = 0.f;

	/** Average power fraction of the drive motors; feeds top speed and acceleration. */
	UPROPERTY(BlueprintReadOnly, Category = "Circuit")
	float DrivePowerFraction = 0.f;

	/** Average power fraction of the weapon motors; feeds weapon damage. */
	UPROPERTY(BlueprintReadOnly, Category = "Circuit")
	float WeaponPowerFraction = 0.f;

	/**
	 * Smallest fuse rating divided by the current through it. Above 1 means room before it blows;
	 * this sets weapon-heat tolerance and Overcharge reliability. Zero with no fuse.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Circuit")
	float FuseHeadroom = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Circuit")
	TArray<FSCComponentReading> Readings;

	UPROPERTY(BlueprintReadOnly, Category = "Circuit")
	TArray<FSCCircuitDiagnostic> Diagnostics;

	const FSCComponentReading* FindReading(FName Id) const
	{
		return Readings.FindByPredicate([Id](const FSCComponentReading& Reading) { return Reading.Id == Id; });
	}

	bool HasIssue(ESCCircuitIssue Issue) const
	{
		return Diagnostics.ContainsByPredicate([Issue](const FSCCircuitDiagnostic& D) { return D.Issue == Issue; });
	}
};
