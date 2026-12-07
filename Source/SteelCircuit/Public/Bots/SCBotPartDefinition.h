#pragma once

#include "Bots/SCBotTypes.h"
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SCBotPartDefinition.generated.h"

class UStaticMesh;

/**
 * A bot part. Starter parts are created by Content/Python/sc_create_parts.py from Data/Parts/Parts.json.
 * Fields that do not apply to a slot stay at zero.
 */
UCLASS(BlueprintType)
class STEELCIRCUIT_API USCBotPartDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	ESCPartSlot Slot = ESCPartSlot::Chassis;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part")
	ESCLeagueAvailability League = ESCLeagueAvailability::Both;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part", meta = (ClampMin = 0))
	float MassKg = 1.f;

	/** Electrical power the part uses at full output. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part", meta = (ClampMin = 0))
	float PowerDrawWatts = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part", meta = (ClampMin = 0))
	float ArmorRating = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Part", meta = (ClampMin = 0))
	float Durability = 0.f;

	/** Chassis: the most total mass it is built to carry. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chassis", meta = (ClampMin = 0))
	float MaxPayloadKg = 0.f;

	/** Chassis: frontal area times drag coefficient (m^2), for top speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chassis", meta = (ClampMin = 0))
	float DragArea = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	ESCLocomotion Locomotion = ESCLocomotion::None;

	/** Locomotion: peak pushing force of the drive motors (newtons). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion", meta = (ClampMin = 0))
	float DriveForceN = 0.f;

	/** Locomotion: grip on the arena floor (friction coefficient). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion", meta = (ClampMin = 0))
	float Traction = 0.f;

	/** Locomotion: rolling resistance coefficient. Wheels roll easily, legs do not. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion", meta = (ClampMin = 0))
	float RollingResistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	ESCWeaponArchetype Weapon = ESCWeaponArchetype::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = 0))
	float WeaponDamage = 0.f;

	/** Power core: stored energy in watt-hours. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power", meta = (ClampMin = 0))
	float CapacityWh = 0.f;

	/** Power core: nominal battery voltage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Power", meta = (ClampMin = 0))
	float Voltage = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TSoftObjectPtr<UStaticMesh> Mesh;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("BotPart"), GetFName());
	}
};
