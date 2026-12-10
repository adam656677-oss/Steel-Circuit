#include "Hub/SCInteractionStation.h"

#include "Campaign/SCCampaignSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/GameInstance.h"
#include "Hub/SCCharacter.h"
#include "Hub/SCPlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "League/SCLeagueSubsystem.h"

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
	case ESCStationType::BuildBench: return OpenBench(User, ESCBench::Build);
	case ESCStationType::WiringBench: return OpenBench(User, ESCBench::Wiring);
	case ESCStationType::CodingBench: return OpenBench(User, ESCBench::Coding);
	case ESCStationType::StoryTrigger: return UseStoryTrigger();
	case ESCStationType::Door: return UseDoor();
	case ESCStationType::RepairBay: return LOCTEXT("Repair", "Repair bay: damage diagnostics arrive with arena combat in Phase 2.");
	}
	return FText::GetEmpty();
}

FText ASCInteractionStation::OpenBench(ASCCharacter* User, ESCBench Bench) const
{
	ASCPlayerController* PC = User ? Cast<ASCPlayerController>(User->GetController()) : nullptr;
	if (!PC || !PC->OpenBench(Bench))
	{
		return LOCTEXT("BenchUnavailable", "This bench can't open right now.");
	}
	// The screen takes over; nothing to show on the HUD.
	return FText::GetEmpty();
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
	// When the story calls for a match, the door takes the bot to that venue instead.
	if (bGoesToMatches)
	{
		const USCLeagueSubsystem* LeagueSys = GetGameInstance() ? GetGameInstance()->GetSubsystem<USCLeagueSubsystem>() : nullptr;
		const FString MatchMap = LeagueSys ? LeagueSys->GetCurrentMatchMap() : FString();
		if (!MatchMap.IsEmpty())
		{
			UGameplayStatics::OpenLevel(this, FName(*MatchMap));
			return FText::GetEmpty();
		}
	}
	if (DestinationLevel.IsNull())
	{
		return LOCTEXT("DoorLocked", "This door opens once its level is built.");
	}
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, DestinationLevel);
	return FText::GetEmpty();
}

#undef LOCTEXT_NAMESPACE
