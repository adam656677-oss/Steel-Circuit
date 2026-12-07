#pragma once

#include "Bots/SCBotTypes.h"
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SCBotStatsLibrary.generated.h"

/** Turns a loadout (and how well it is wired) into the numbers the player sees and the arena uses. */
UCLASS()
class STEELCIRCUIT_API USCBotStatsLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * DrivePowerFraction and WeaponPowerFraction come from the circuit simulation (1 = full rated power).
	 * A badly wired bot is slower and hits softer, exactly as the GDD promises.
	 */
	UFUNCTION(BlueprintPure, Category = "Bot")
	static FSCBotStats ComputeStats(const FSCBotLoadout& Loadout, float DrivePowerFraction = 1.f, float WeaponPowerFraction = 1.f);

	UFUNCTION(BlueprintPure, Category = "Bot")
	static ESCWeightClass WeightClassForMass(float MassKg);

	/** Solves P = Crr*m*g*v + 0.5*rho*CdA*v^3 for v by bisection. */
	static float SolveTopSpeed(float DrivePowerWatts, float MassKg, float RollingResistance, float DragArea);

	static constexpr float LightLimitKg = 13.6f;   // 30 lb
	static constexpr float MiddleLimitKg = 27.2f;  // 60 lb
	static constexpr float HeavyLimitKg = 113.4f;  // 250 lb
	static constexpr float Gravity = 9.81f;
	static constexpr float AirDensity = 1.225f;
};
