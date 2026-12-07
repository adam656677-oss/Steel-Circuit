#include "Hub/SCInteractionStation.h"

#include "Bots/SCBotPartDefinition.h"
#include "Bots/SCBotStatsLibrary.h"
#include "Campaign/SCCampaignSubsystem.h"
#include "Circuit/SCCircuitSimulator.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "SCStation"

ASCInteractionStation::ASCInteractionStation()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;

	UseVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("UseVolume"));
	UseVolume->SetupAttachment(Mesh);
	UseVolume->SetBoxExtent(FVector(150.f, 150.f, 120.f));
	UseVolume->SetRelativeLocation(FVector(0.f, 0.f, 120.f));
	UseVolume->SetCollisionProfileName(UCollisionProfile::CustomCollisionProfileName);
	UseVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	UseVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	UseVolume->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	UseVolume->SetGenerateOverlapEvents(true);

	Sign = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Sign"));
	Sign->SetupAttachment(Mesh);
	Sign->SetRelativeLocation(FVector(0.f, 0.f, 230.f));
	Sign->SetHorizontalAlignment(EHTA_Center);
	Sign->SetVerticalAlignment(EVRTA_TextCenter);
	Sign->SetWorldSize(28.f);
	// Forged Voltage cyan.
	Sign->SetTextRenderColor(FColor(64, 224, 255));
}

void ASCInteractionStation::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Sign->SetText(DisplayName.IsEmpty() ? UEnum::GetDisplayValueAsText(StationType) : DisplayName);
}

FText ASCInteractionStation::GetPrompt() const
{
	const FText Name = DisplayName.IsEmpty() ? UEnum::GetDisplayValueAsText(StationType) : DisplayName;
	return ActionText.IsEmpty()
		? FText::Format(LOCTEXT("PromptShort", "[E]  {0}"), Name)
		: FText::Format(LOCTEXT("Prompt", "[E]  {0}: {1}"), Name, ActionText);
}

FText ASCInteractionStation::Use(ASCCharacter* User)
{
	OnUsed.Broadcast(this, User);
	switch (StationType)
	{
	case ESCStationType::BuildBench: return UseBuildBench();
	case ESCStationType::WiringBench: return UseWiringBench();
	case ESCStationType::StoryTrigger: return UseStoryTrigger();
	case ESCStationType::Door: return UseDoor();
	case ESCStationType::CodingBench: return LOCTEXT("Coding", "Coding bench: the block editor for assist behaviours arrives in Phase 1.");
	case ESCStationType::RepairBay: return LOCTEXT("Repair", "Repair bay: damage diagnostics arrive with arena combat in Phase 2.");
	}
	return FText::GetEmpty();
}

FText ASCInteractionStation::UseBuildBench() const
{
	FSCBotLoadout Loadout;
	for (USCBotPartDefinition* Part : BenchParts)
	{
		if (Part)
		{
			Loadout.Parts.Add(Part->Slot, Part);
		}
	}

	// Stats as wired on the starter board, so the bench shows what the arena will actually feel.
	const FSCCircuitResult Wiring = USCCircuitSimulator::Simulate(USCCircuitSimulator::MakeStarterBoard());
	const FSCBotStats Stats = USCBotStatsLibrary::ComputeStats(Loadout, Wiring.DrivePowerFraction, Wiring.WeaponPowerFraction);

	FNumberFormattingOptions OneDp;
	OneDp.MinimumFractionalDigits = 1;
	OneDp.MaximumFractionalDigits = 1;

	FText Readout = FText::Format(
		LOCTEXT("BuildReadout", "BOT ON THE BENCH\nMass {0} kg   ({1})\nTop speed {2} m/s   Launch {3} m/s^2\nPower draw {4} W   Runtime {5} min\nArmor {6}   Weapon damage {7}"),
		FText::AsNumber(Stats.TotalMassKg, &OneDp),
		UEnum::GetDisplayValueAsText(Stats.WeightClass),
		FText::AsNumber(Stats.TopSpeedMps, &OneDp),
		FText::AsNumber(Stats.AccelerationMps2, &OneDp),
		FText::AsNumber(FMath::RoundToInt(Stats.PowerDrawWatts)),
		FText::AsNumber(Stats.RuntimeMinutes, &OneDp),
		FText::AsNumber(FMath::RoundToInt(Stats.ArmorRating)),
		FText::AsNumber(Stats.WeaponDamage, &OneDp));

	for (const FText& Warning : Stats.Warnings)
	{
		Readout = FText::Format(LOCTEXT("AppendWarning", "{0}\n! {1}"), Readout, Warning);
	}
	return Readout;
}

FText ASCInteractionStation::UseWiringBench() const
{
	const FSCCircuitResult Result = USCCircuitSimulator::Simulate(USCCircuitSimulator::MakeStarterBoard());

	FNumberFormattingOptions OneDp;
	OneDp.MinimumFractionalDigits = 1;
	OneDp.MaximumFractionalDigits = 1;

	FText Readout = FText::Format(
		LOCTEXT("WiringReadout", "WIRING BOARD: {0}\nBattery current {1} A   Fuse headroom {2}x\nDrive power {3}%   Weapon power {4}%"),
		Result.bBattleReady ? LOCTEXT("Ready", "BATTLE READY") : LOCTEXT("NotReady", "NOT READY"),
		FText::AsNumber(Result.BatteryCurrentAmps, &OneDp),
		FText::AsNumber(Result.FuseHeadroom, &OneDp),
		FText::AsNumber(FMath::RoundToInt(Result.DrivePowerFraction * 100.f)),
		FText::AsNumber(FMath::RoundToInt(Result.WeaponPowerFraction * 100.f)));

	for (const FSCComponentReading& Reading : Result.Readings)
	{
		Readout = FText::Format(LOCTEXT("ReadingLine", "{0}\n  {1}: {2} V, {3} A"), Readout,
			FText::FromName(Reading.Id), FText::AsNumber(Reading.VoltageAcross, &OneDp), FText::AsNumber(Reading.CurrentAmps, &OneDp));
	}
	for (const FSCCircuitDiagnostic& Diagnostic : Result.Diagnostics)
	{
		Readout = FText::Format(LOCTEXT("AppendDiagnostic", "{0}\n! {1}"), Readout, Diagnostic.Message);
	}
	return Readout;
}

FText ASCInteractionStation::UseStoryTrigger() const
{
	const UGameInstance* GameInstance = UGameplayStatics::GetGameInstance(this);
	USCCampaignSubsystem* Campaign = GameInstance ? GameInstance->GetSubsystem<USCCampaignSubsystem>() : nullptr;
	if (!Campaign)
	{
		return FText::GetEmpty();
	}

	FSCStoryBeat Finished;
	if (!Campaign->GetCurrentBeat(Finished))
	{
		return LOCTEXT("CampaignDone", "The campaign is complete.");
	}
	Campaign->CompleteCurrentBeat();

	FSCStoryBeat Next;
	return Campaign->GetCurrentBeat(Next)
		? FText::Format(LOCTEXT("BeatDone", "Completed {0}  {1}\nNext: {2}  {3}"), FText::FromName(Finished.BeatId), Finished.Title, FText::FromName(Next.BeatId), Next.Title)
		: FText::Format(LOCTEXT("LastBeatDone", "Completed {0}  {1}\nThat was the final beat."), FText::FromName(Finished.BeatId), Finished.Title);
}

FText ASCInteractionStation::UseDoor() const
{
	if (DestinationLevel.IsNull())
	{
		return LOCTEXT("DoorLocked", "This door opens once its level is built.");
	}
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, DestinationLevel);
	return FText::GetEmpty();
}

#undef LOCTEXT_NAMESPACE
