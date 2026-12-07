#pragma once

#include "CoreMinimal.h"
#include "SCBotTypes.generated.h"

class USCBotPartDefinition;

/** The slots a bot is assembled from (GDD section 8). */
UENUM(BlueprintType)
enum class ESCPartSlot : uint8
{
	Chassis,
	Locomotion,
	Armor,
	Weapon,
	PowerCore,
	Controller
};

UENUM(BlueprintType)
enum class ESCLocomotion : uint8
{
	None,
	Wheels,
	Treads,
	Legs
};

/** The six weapon archetypes, each its own moveset (GDD section 11). */
UENUM(BlueprintType)
enum class ESCWeaponArchetype : uint8
{
	None,
	Spinner,
	Hammer,
	Flipper,
	Clamp,
	Flame,
	Saw
};

/** Real robot-combat weight classes: 30 lb, 60 lb, 250 lb limits. */
UENUM(BlueprintType)
enum class ESCWeightClass : uint8
{
	Light,
	Middle,
	Heavy,
	/** Over the heavyweight limit: not allowed to fight. */
	Overweight
};

/** Which league's shop a part appears in. */
UENUM(BlueprintType)
enum class ESCLeagueAvailability : uint8
{
	Both,
	SchoolOnly,
	NeonOnly
};

/** One part per slot. */
USTRUCT(BlueprintType)
struct STEELCIRCUIT_API FSCBotLoadout
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot")
	TMap<ESCPartSlot, TObjectPtr<USCBotPartDefinition>> Parts;

	USCBotPartDefinition* GetPart(ESCPartSlot Slot) const;
};

/** The live stat readout shown while building (GDD section 8). */
USTRUCT(BlueprintType)
struct STEELCIRCUIT_API FSCBotStats
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Bot")
	float TotalMassKg = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Bot")
	ESCWeightClass WeightClass = ESCWeightClass::Light;

	/** Flat-ground top speed where drive power equals rolling resistance plus air drag. */
	UPROPERTY(BlueprintReadOnly, Category = "Bot")
	float TopSpeedMps = 0.f;

	/** Launch acceleration, limited by motor force or by traction, whichever is lower. */
	UPROPERTY(BlueprintReadOnly, Category = "Bot")
	float AccelerationMps2 = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Bot")
	float PowerDrawWatts = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Bot")
	float ArmorRating = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Bot")
	float Durability = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Bot")
	float WeaponDamage = 0.f;

	/** Minutes of full-power running the power core can supply. */
	UPROPERTY(BlueprintReadOnly, Category = "Bot")
	float RuntimeMinutes = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Bot")
	bool bHasRequiredParts = false;

	/** Parts weigh more than the chassis can carry. */
	UPROPERTY(BlueprintReadOnly, Category = "Bot")
	bool bOverPayload = false;

	/** Plain-language problems, shown in the build bench readout. */
	UPROPERTY(BlueprintReadOnly, Category = "Bot")
	TArray<FText> Warnings;
};
