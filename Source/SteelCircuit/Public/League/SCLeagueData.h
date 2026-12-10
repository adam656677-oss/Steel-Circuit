#pragma once

#include "Bots/SCBotTypes.h"
#include "CoreMinimal.h"

/** Which league a venue or team belongs to. */
enum class ESCLeague : uint8
{
	School,
	Neon
};

/**
 * How an AI pilot fights. Each school and each crime lord's crew has its own (cast sheet
 * section 5): the Gators never block, the Knights block by the book, the Senators wait and counter.
 */
enum class ESCAIStyle : uint8
{
	Balanced,
	/** Presses forward, attacks constantly, rarely blocks. */
	Aggressive,
	/** Blocks often, attacks from range, never overextends. */
	Disciplined,
	/** Throws flashy specials and Overcharges early; drops its guard. */
	Showboat,
	/** Slow, heavy, shoves toward the edge, ignores chip damage. */
	Tank,
	/** Dashes around, flanks, mixes attacks unpredictably. */
	Trickster,
	/** Waits, blocks, punishes every whiff. */
	Counter,
	/** Does everything well. */
	Elite,
	/** Close-range slugger. */
	Brawler,
	/** Specials and Overcharge for the stream. */
	Flashy,
	/** Hits during recovery, grabs, pushes toward hazards. */
	Dirty,
	/** Viktor Lang: patient, precise, reads you. */
	Warden
};

/** Tuning the AI controller reads from a style. All 0 to 1 except where noted. */
struct STEELCIRCUIT_API FSCAIStyleTuning
{
	/** How often it starts attacks. */
	float Aggression = 0.5f;
	/** Chance to block an attack it sees coming. */
	float Guard = 0.5f;
	/** Chance to punish an opening. */
	float Punish = 0.5f;
	/** How keen it is to push you toward the edge and hazards. */
	float EdgePressure = 0.3f;
	/** Chance per second to Overcharge when ready. */
	float OverchargeEagerness = 0.5f;
	/** How much it dashes and circles. */
	float Mobility = 0.3f;
	/** Multiplier on the gap it keeps (1 = light-attack range). */
	float RangeScale = 0.8f;

	static FSCAIStyleTuning For(ESCAIStyle Style);
};

struct STEELCIRCUIT_API FSCVenue
{
	FName Id;
	FText Name;
	ESCLeague League = ESCLeague::School;
	/** Long package name of the level, e.g. /Game/Maps/Arenas/Hull. */
	FString Map;
	float RingHalf = 650.f;
	int32 Crowd = 0;
	/** School venues soften their hazards (GDD section 19: forgiving for younger players). */
	float HazardScale = 1.f;
	FText Description;
};

struct STEELCIRCUIT_API FSCTeam
{
	FName Id;
	FText Name;
	/** The school or the crime lord. */
	FText Group;
	FText Mascot;
	ESCLeague League = ESCLeague::School;
	FLinearColor Paint = FLinearColor::Gray;
	FLinearColor Trim = FLinearColor::Black;
	FText Motto;
};

struct STEELCIRCUIT_API FSCOpponent
{
	FName Id;
	FName Team;
	FText BotName;
	FText Pilot;
	float Difficulty = 0.5f;
	ESCAIStyle Style = ESCAIStyle::Balanced;
	/** Part asset names by slot. */
	TMap<ESCPartSlot, FName> Parts;
	FText EntranceLine;
	/** A crime lord's champion: the last fight of a pit tier. */
	bool bChampion = false;
	/** Damage multiplier for bots running parts nobody else can get (the Titans' prototypes, the Warden). */
	float Boost = 1.f;
};

/** The matches one story beat plays, in order, at one venue. */
struct STEELCIRCUIT_API FSCSeries
{
	FName Beat;
	FText Title;
	FName Venue;
	TArray<FName> Opponents;
	/** Arena Workshop countdown between matches. */
	float PitStopSeconds = 120.f;
	/** A story loss (The Wreck): the beat moves on whatever the result. */
	bool bCompleteOnLoss = false;
};

/**
 * Every venue, team, opposing bot and match series in both leagues, from Data/League/League.json.
 * Plain data and lookups, so tests can load and check it without a world.
 */
class STEELCIRCUIT_API FSCLeagueData
{
public:
	/** Parses League.json text. False with a message on the first problem. */
	static bool Parse(const FString& JsonText, FSCLeagueData& Out, FString& OutError);

	/** Data/League/League.json under the project folder. */
	static FString DefaultPath();

	/** Loads DefaultPath(). */
	static bool LoadDefault(FSCLeagueData& Out, FString& OutError);

	static bool ParseStyle(const FString& Name, ESCAIStyle& Out);

	const FSCVenue* FindVenue(FName Id) const;
	/** The venue whose map is this long package name (/Game/Maps/Arenas/Hull). */
	const FSCVenue* FindVenueByMap(const FString& PackageName) const;
	const FSCTeam* FindTeam(FName Id) const;
	const FSCOpponent* FindOpponent(FName Id) const;
	const FSCSeries* FindSeriesForBeat(FName Beat) const;
	/** The first series played at a venue: used for exhibition matches when no beat is due there. */
	const FSCSeries* FindFirstSeriesAt(FName Venue) const;

	TArray<FSCVenue> Venues;
	TArray<FSCTeam> Teams;
	TArray<FSCOpponent> Opponents;
	TArray<FSCSeries> Series;
};
