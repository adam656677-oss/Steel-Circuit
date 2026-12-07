#pragma once

#include "Bots/SCBotTypes.h"
#include "Circuit/SCCircuitTypes.h"
#include "Coding/SCAssistTypes.h"
#include "CoreMinimal.h"
#include "SCWorkshopTypes.generated.h"

class USCBotPartDefinition;

/** The three Garage benches. */
UENUM(BlueprintType)
enum class ESCBench : uint8
{
	Build,
	Wiring,
	Coding
};

/** How the build bench works (GDD section 8). */
UENUM(BlueprintType)
enum class ESCBuildMode : uint8
{
	/** School League: curated parts snapped into slots. */
	ModularKit,
	/** Neon League: the same slots, plus free shaping of every part. Shapes are cosmetic: stats come from the hidden skeleton. */
	Freeform
};

/** Paint and shape. Never read by stats or physics, so creative freedom can't become a competitive exploit. */
USTRUCT(BlueprintType)
struct STEELCIRCUIT_API FSCBotCosmetics
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cosmetics")
	FLinearColor Paint = FLinearColor(1.f, 0.78f, 0.05f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cosmetics")
	FLinearColor Trim = FLinearColor(0.05f, 0.05f, 0.06f);

	/** Freeform only: per-part stretch on each axis. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cosmetics")
	TMap<ESCPartSlot, FVector> Shape;

	FVector GetShape(ESCPartSlot Slot) const;
	void SetShape(ESCPartSlot Slot, const FVector& Scale);

	static constexpr float MinShape = 0.75f;
	static constexpr float MaxShape = 1.4f;
};

/** One bot as the workshop keeps it: parts, paint, wiring board and assist program. */
USTRUCT(BlueprintType)
struct STEELCIRCUIT_API FSCWorkshopBot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot")
	FText Nickname;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot")
	FSCBotLoadout Loadout;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot")
	FSCBotCosmetics Cosmetics;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot")
	FSCCircuitBoard Board;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot")
	FSCAssistProgram Program;
};

/** Build bench rules, kept free of widgets so they are tested directly. */
class STEELCIRCUIT_API FSCBuildBench
{
public:
	/** Neon-only parts stay out of the School League bench, and School-only parts out of Adam's. */
	static bool IsAvailable(const USCBotPartDefinition* Part, bool bNeonTrack);

	/** Parts for a slot, lightest first. */
	static TArray<USCBotPartDefinition*> PartsForSlot(TConstArrayView<TObjectPtr<USCBotPartDefinition>> Catalog, ESCPartSlot Slot, bool bNeonTrack);

	/**
	 * Live stats. A battle-ready board feeds its real power fractions in; an unfinished board
	 * shows full-power numbers with a note, so the build tutorial is readable before any wiring.
	 */
	static FSCBotStats ComputeStats(const FSCWorkshopBot& Bot);

	/** Stats as they would be with Part swapped in. */
	static FSCBotStats PreviewWith(const FSCWorkshopBot& Bot, USCBotPartDefinition* Part);

	/** Human name for a slot, e.g. "Power core". */
	static FText SlotLabel(ESCPartSlot Slot);

	static constexpr int32 NumSlots = 6;
};
