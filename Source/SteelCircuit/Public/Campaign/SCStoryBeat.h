#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "SCStoryBeat.generated.h"

class UWorld;

/** Which half of the day/night calendar a beat belongs to. */
UENUM(BlueprintType)
enum class ESCStoryTrack : uint8
{
	Prologue,
	/** Andrew's School League days. */
	Day,
	/** Adam's Neon League nights (full edition only). */
	Night
};

/** What the player does during a beat; decides which systems the beat starts. */
UENUM(BlueprintType)
enum class ESCBeatKind : uint8
{
	Cutscene,
	/** Free time in a walkable hub (garage, salvage yard, school). */
	Hub,
	Tutorial,
	/** A School League tournament match. */
	SchoolMatch,
	/** A Neon League pit fight. */
	PitFight,
	/** An on-foot set piece: hand-to-hand, stealth and, from Act 2, guns. */
	SetPiece
};

/** Which edition a beat appears in. */
UENUM(BlueprintType)
enum class ESCBeatEdition : uint8
{
	Both,
	FullOnly,
	SchoolOnly
};

/**
 * One beat of the campaign, from docs/story-outline-draft.md (e.g. D1.3, N2.7).
 * Rows live in Data/Campaign/StoryBeats.csv; the row name is the beat id.
 */
USTRUCT(BlueprintType)
struct STEELCIRCUIT_API FSCStoryBeat : public FTableRowBase
{
	GENERATED_BODY()

	/** Play order on the shared school-year calendar. Day and night beats interleave by this number. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story")
	int32 Order = 0;

	/** 0 = prologue, then acts 1 to 3. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story")
	int32 Act = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story")
	ESCStoryTrack Track = ESCStoryTrack::Day;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story")
	ESCBeatKind Kind = ESCBeatKind::Cutscene;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story")
	ESCBeatEdition Edition = ESCBeatEdition::Both;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story")
	FText Summary;

	/** Calendar text shown on chapter cards, e.g. "Late August". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story")
	FString CalendarLabel;

	/** Level the beat plays in. Empty until the level is built. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story")
	TSoftObjectPtr<UWorld> Map;

	/** Story flag set when the beat is completed (None for no flag). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story")
	FName GrantsFlag;

	/** Filled from the data table row name when loaded. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story")
	FName BeatId;

	/** True if this beat belongs in the given edition. */
	bool IsInEdition(bool bNeonLeagueAvailable) const
	{
		if (Edition == ESCBeatEdition::FullOnly && !bNeonLeagueAvailable)
		{
			return false;
		}
		if (Edition == ESCBeatEdition::SchoolOnly && bNeonLeagueAvailable)
		{
			return false;
		}
		// Night beats are Neon League content whatever their edition column says.
		return bNeonLeagueAvailable || Track != ESCStoryTrack::Night;
	}
};
