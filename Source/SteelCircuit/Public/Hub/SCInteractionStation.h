#pragma once

#include "Workshop/SCWorkshopTypes.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SCInteractionStation.generated.h"

class ASCCharacter;
class ASCInteractionStation;
class UWorld;
class UBoxComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

/** The physical stations of the Garage and other hubs (GDD section 7). */
UENUM(BlueprintType)
enum class ESCStationType : uint8
{
	BuildBench,
	WiringBench,
	CodingBench,
	RepairBay,
	/** Leads to another level (Warehouse, Arena). */
	Door,
	/** Completes the current story beat, for scenes not built yet. */
	StoryTrigger
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FSCOnStationUsed, ASCInteractionStation*, Station, ASCCharacter*, User);

/**
 * Something the player walks up to and uses with Interact. Placed by Content/Python/sc_build_garage.py.
 * Benches open their full-screen editors; stations whose systems arrive later say so.
 */
UCLASS()
class STEELCIRCUIT_API ASCInteractionStation : public AActor
{
	GENERATED_BODY()

public:
	ASCInteractionStation();

	/** Runs the station and returns the text the HUD shows. */
	virtual FText Use(ASCCharacter* User);

	FText GetPrompt() const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	ESCStationType StationType = ESCStationType::BuildBench;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	FText DisplayName;

	/** Short line under the name, e.g. "Design your bot". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	FText ActionText;

	/** Door: the level it opens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	TSoftObjectPtr<UWorld> DestinationLevel;

	/** Doors only: when the campaign's current beat is a match, go to its venue instead of DestinationLevel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	bool bGoesToMatches = false;

	UPROPERTY(BlueprintAssignable, Category = "Station")
	FSCOnStationUsed OnUsed;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Station")
	TObjectPtr<UBoxComponent> UseVolume;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Station")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Floating neon sign over the station. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Station")
	TObjectPtr<UTextRenderComponent> Sign;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	/** Build, wiring and coding benches open their screen through the user's controller. */
	FText OpenBench(ASCCharacter* User, ESCBench Bench) const;
	FText UseStoryTrigger() const;
	FText UseDoor() const;
};
