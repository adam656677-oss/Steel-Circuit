#pragma once

#include "Circuit/SCCircuitTypes.h"
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SCCircuitSimulator.generated.h"

/**
 * Solves a wiring board with nodal analysis, the same method electrical engineers use:
 * wires merge terminals into nodes, every part is a conductance between two nodes,
 * and each battery is a current source in parallel with its internal resistance.
 * Any topology works: series, parallel, mixed, backwards, shorted or half-finished.
 */
UCLASS()
class STEELCIRCUIT_API USCCircuitSimulator : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "Circuit")
	static FSCCircuitResult Simulate(const FSCCircuitBoard& Board);

	/** The board the Hornets start with: battery, fuse, two drive motors and a weapon motor, all correctly wired in parallel. */
	UFUNCTION(BlueprintPure, Category = "Circuit")
	static FSCCircuitBoard MakeStarterBoard();

	/** The same parts with no wires, for the wiring tutorial. */
	UFUNCTION(BlueprintPure, Category = "Circuit")
	static FSCCircuitBoard MakeUnwiredStarterBoard();

	/** Below this fraction of rated power a load is flagged as undervolted. */
	static constexpr float UndervoltFraction = 0.5f;

	/** Above this fraction a load is flagged as overdriven (it will run hot). */
	static constexpr float OvervoltFraction = 1.44f;

	/** External resistance below this is a short circuit. */
	static constexpr float ShortThresholdOhms = 0.1f;
};
