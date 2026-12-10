#include "League/SCLeagueData.h"

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	FLinearColor ReadColor(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, const FLinearColor& Default)
	{
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (!Obj->TryGetArrayField(Field, Values) || Values->Num() < 3)
		{
			return Default;
		}
		return FLinearColor((*Values)[0]->AsNumber(), (*Values)[1]->AsNumber(), (*Values)[2]->AsNumber());
	}

	FText ReadText(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field)
	{
		FString Value;
		Obj->TryGetStringField(Field, Value);
		return FText::FromString(Value);
	}

	FName ReadName(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field)
	{
		FString Value;
		Obj->TryGetStringField(Field, Value);
		return Value.IsEmpty() ? NAME_None : FName(*Value);
	}

	float ReadNumber(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, float Default)
	{
		double Value = Default;
		Obj->TryGetNumberField(Field, Value);
		return static_cast<float>(Value);
	}

	bool ReadLeague(const TSharedPtr<FJsonObject>& Obj, ESCLeague& Out)
	{
		FString Value;
		Obj->TryGetStringField(TEXT("league"), Value);
		if (Value == TEXT("School"))
		{
			Out = ESCLeague::School;
			return true;
		}
		if (Value == TEXT("Neon"))
		{
			Out = ESCLeague::Neon;
			return true;
		}
		return false;
	}

	const TArray<TSharedPtr<FJsonValue>>& ArrayOrEmpty(const TSharedPtr<FJsonObject>& Root, const TCHAR* Field)
	{
		static const TArray<TSharedPtr<FJsonValue>> Empty;
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		return Root->TryGetArrayField(Field, Values) ? *Values : Empty;
	}
}

FSCAIStyleTuning FSCAIStyleTuning::For(ESCAIStyle Style)
{
	FSCAIStyleTuning T;
	switch (Style)
	{
	case ESCAIStyle::Aggressive:  T.Aggression = 0.9f; T.Guard = 0.15f; T.Punish = 0.4f; T.EdgePressure = 0.5f; T.OverchargeEagerness = 0.7f; T.Mobility = 0.3f; T.RangeScale = 0.6f; break;
	case ESCAIStyle::Disciplined: T.Aggression = 0.4f; T.Guard = 0.85f; T.Punish = 0.7f; T.EdgePressure = 0.2f; T.OverchargeEagerness = 0.3f; T.Mobility = 0.2f; T.RangeScale = 0.95f; break;
	case ESCAIStyle::Showboat:    T.Aggression = 0.6f; T.Guard = 0.3f; T.Punish = 0.3f; T.EdgePressure = 0.2f; T.OverchargeEagerness = 1.f; T.Mobility = 0.6f; T.RangeScale = 0.9f; break;
	case ESCAIStyle::Tank:        T.Aggression = 0.5f; T.Guard = 0.4f; T.Punish = 0.5f; T.EdgePressure = 0.9f; T.OverchargeEagerness = 0.4f; T.Mobility = 0.05f; T.RangeScale = 0.6f; break;
	case ESCAIStyle::Trickster:   T.Aggression = 0.6f; T.Guard = 0.5f; T.Punish = 0.6f; T.EdgePressure = 0.4f; T.OverchargeEagerness = 0.5f; T.Mobility = 0.9f; T.RangeScale = 1.f; break;
	case ESCAIStyle::Counter:     T.Aggression = 0.3f; T.Guard = 0.9f; T.Punish = 0.95f; T.EdgePressure = 0.3f; T.OverchargeEagerness = 0.4f; T.Mobility = 0.4f; T.RangeScale = 1.f; break;
	case ESCAIStyle::Elite:       T.Aggression = 0.75f; T.Guard = 0.8f; T.Punish = 0.85f; T.EdgePressure = 0.6f; T.OverchargeEagerness = 0.6f; T.Mobility = 0.5f; T.RangeScale = 0.8f; break;
	case ESCAIStyle::Brawler:     T.Aggression = 0.8f; T.Guard = 0.4f; T.Punish = 0.6f; T.EdgePressure = 0.6f; T.OverchargeEagerness = 0.5f; T.Mobility = 0.2f; T.RangeScale = 0.55f; break;
	case ESCAIStyle::Flashy:      T.Aggression = 0.7f; T.Guard = 0.45f; T.Punish = 0.5f; T.EdgePressure = 0.4f; T.OverchargeEagerness = 0.9f; T.Mobility = 0.7f; T.RangeScale = 0.85f; break;
	case ESCAIStyle::Dirty:       T.Aggression = 0.75f; T.Guard = 0.5f; T.Punish = 0.9f; T.EdgePressure = 0.95f; T.OverchargeEagerness = 0.6f; T.Mobility = 0.4f; T.RangeScale = 0.6f; break;
	case ESCAIStyle::Warden:      T.Aggression = 0.6f; T.Guard = 0.95f; T.Punish = 1.f; T.EdgePressure = 0.7f; T.OverchargeEagerness = 0.5f; T.Mobility = 0.5f; T.RangeScale = 0.85f; break;
	default: break;
	}
	return T;
}

bool FSCLeagueData::ParseStyle(const FString& Name, ESCAIStyle& Out)
{
	static const TPair<const TCHAR*, ESCAIStyle> Styles[] = {
		{ TEXT("Balanced"), ESCAIStyle::Balanced }, { TEXT("Aggressive"), ESCAIStyle::Aggressive },
		{ TEXT("Disciplined"), ESCAIStyle::Disciplined }, { TEXT("Showboat"), ESCAIStyle::Showboat },
		{ TEXT("Tank"), ESCAIStyle::Tank }, { TEXT("Trickster"), ESCAIStyle::Trickster },
		{ TEXT("Counter"), ESCAIStyle::Counter }, { TEXT("Elite"), ESCAIStyle::Elite },
		{ TEXT("Brawler"), ESCAIStyle::Brawler }, { TEXT("Flashy"), ESCAIStyle::Flashy },
		{ TEXT("Dirty"), ESCAIStyle::Dirty }, { TEXT("Warden"), ESCAIStyle::Warden },
	};
	for (const TPair<const TCHAR*, ESCAIStyle>& Pair : Styles)
	{
		if (Name == Pair.Key)
		{
			Out = Pair.Value;
			return true;
		}
	}
	return false;
}

bool FSCLeagueData::Parse(const FString& JsonText, FSCLeagueData& Out, FString& OutError)
{
	Out = FSCLeagueData();
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		OutError = TEXT("League.json is not valid JSON.");
		return false;
	}

	for (const TSharedPtr<FJsonValue>& Value : ArrayOrEmpty(Root, TEXT("venues")))
	{
		const TSharedPtr<FJsonObject> Obj = Value->AsObject();
		FSCVenue& V = Out.Venues.AddDefaulted_GetRef();
		V.Id = ReadName(Obj, TEXT("id"));
		V.Name = ReadText(Obj, TEXT("name"));
		Obj->TryGetStringField(TEXT("map"), V.Map);
		V.RingHalf = ReadNumber(Obj, TEXT("ring_half"), 650.f);
		V.Crowd = FMath::RoundToInt(ReadNumber(Obj, TEXT("crowd"), 0.f));
		V.HazardScale = ReadNumber(Obj, TEXT("hazard_scale"), 1.f);
		V.Description = ReadText(Obj, TEXT("description"));
		if (V.Id.IsNone() || !ReadLeague(Obj, V.League))
		{
			OutError = FString::Printf(TEXT("Venue %d needs an id and a league (School or Neon)."), Out.Venues.Num() - 1);
			return false;
		}
	}

	for (const TSharedPtr<FJsonValue>& Value : ArrayOrEmpty(Root, TEXT("teams")))
	{
		const TSharedPtr<FJsonObject> Obj = Value->AsObject();
		FSCTeam& T = Out.Teams.AddDefaulted_GetRef();
		T.Id = ReadName(Obj, TEXT("id"));
		T.Name = ReadText(Obj, TEXT("name"));
		T.Group = ReadText(Obj, TEXT("group"));
		T.Mascot = ReadText(Obj, TEXT("mascot"));
		T.Paint = ReadColor(Obj, TEXT("paint"), T.Paint);
		T.Trim = ReadColor(Obj, TEXT("trim"), T.Trim);
		T.Motto = ReadText(Obj, TEXT("motto"));
		if (T.Id.IsNone() || !ReadLeague(Obj, T.League))
		{
			OutError = FString::Printf(TEXT("Team %d needs an id and a league."), Out.Teams.Num() - 1);
			return false;
		}
	}

	const UEnum* SlotEnum = StaticEnum<ESCPartSlot>();
	for (const TSharedPtr<FJsonValue>& Value : ArrayOrEmpty(Root, TEXT("opponents")))
	{
		const TSharedPtr<FJsonObject> Obj = Value->AsObject();
		FSCOpponent& O = Out.Opponents.AddDefaulted_GetRef();
		O.Id = ReadName(Obj, TEXT("id"));
		O.Team = ReadName(Obj, TEXT("team"));
		O.BotName = ReadText(Obj, TEXT("bot"));
		O.Pilot = ReadText(Obj, TEXT("pilot"));
		O.Difficulty = FMath::Clamp(ReadNumber(Obj, TEXT("difficulty"), 0.5f), 0.f, 1.f);
		O.EntranceLine = ReadText(Obj, TEXT("entrance"));
		O.Boost = ReadNumber(Obj, TEXT("boost"), 1.f);
		Obj->TryGetBoolField(TEXT("champion"), O.bChampion);

		FString Style = TEXT("Balanced");
		Obj->TryGetStringField(TEXT("style"), Style);
		if (!ParseStyle(Style, O.Style))
		{
			OutError = FString::Printf(TEXT("Opponent %s has an unknown style '%s'."), *O.Id.ToString(), *Style);
			return false;
		}

		const TSharedPtr<FJsonObject>* PartsObj = nullptr;
		if (Obj->TryGetObjectField(TEXT("parts"), PartsObj))
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*PartsObj)->Values)
			{
				const int64 SlotValue = SlotEnum ? SlotEnum->GetValueByNameString(Pair.Key) : INDEX_NONE;
				if (SlotValue == INDEX_NONE)
				{
					OutError = FString::Printf(TEXT("Opponent %s names an unknown slot '%s'."), *O.Id.ToString(), *Pair.Key);
					return false;
				}
				O.Parts.Add(static_cast<ESCPartSlot>(SlotValue), FName(*Pair.Value->AsString()));
			}
		}
		if (O.Id.IsNone() || !Out.FindTeam(O.Team))
		{
			OutError = FString::Printf(TEXT("Opponent %s needs an id and a known team."), *O.Id.ToString());
			return false;
		}
	}

	for (const TSharedPtr<FJsonValue>& Value : ArrayOrEmpty(Root, TEXT("series")))
	{
		const TSharedPtr<FJsonObject> Obj = Value->AsObject();
		FSCSeries& S = Out.Series.AddDefaulted_GetRef();
		S.Beat = ReadName(Obj, TEXT("beat"));
		S.Title = ReadText(Obj, TEXT("title"));
		S.Venue = ReadName(Obj, TEXT("venue"));
		S.PitStopSeconds = ReadNumber(Obj, TEXT("pit_stop"), 120.f);
		Obj->TryGetBoolField(TEXT("complete_on_loss"), S.bCompleteOnLoss);
		for (const TSharedPtr<FJsonValue>& Id : ArrayOrEmpty(Obj, TEXT("opponents")))
		{
			S.Opponents.Add(FName(*Id->AsString()));
		}
		if (!Out.FindVenue(S.Venue))
		{
			OutError = FString::Printf(TEXT("Series for %s plays at an unknown venue."), *S.Beat.ToString());
			return false;
		}
		for (const FName& Id : S.Opponents)
		{
			if (!Out.FindOpponent(Id))
			{
				OutError = FString::Printf(TEXT("Series for %s names an unknown opponent %s."), *S.Beat.ToString(), *Id.ToString());
				return false;
			}
		}
		if (S.Opponents.Num() == 0)
		{
			OutError = FString::Printf(TEXT("Series for %s has no opponents."), *S.Beat.ToString());
			return false;
		}
	}
	return true;
}

FString FSCLeagueData::DefaultPath()
{
	return FPaths::Combine(FPaths::ProjectDir(), TEXT("Data"), TEXT("League"), TEXT("League.json"));
}

bool FSCLeagueData::LoadDefault(FSCLeagueData& Out, FString& OutError)
{
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *DefaultPath()))
	{
		OutError = FString::Printf(TEXT("Could not read %s."), *DefaultPath());
		return false;
	}
	return Parse(Text, Out, OutError);
}

const FSCVenue* FSCLeagueData::FindVenue(FName Id) const
{
	return Venues.FindByPredicate([Id](const FSCVenue& V) { return V.Id == Id; });
}

const FSCVenue* FSCLeagueData::FindVenueByMap(const FString& PackageName) const
{
	return Venues.FindByPredicate([&PackageName](const FSCVenue& V) { return V.Map.Equals(PackageName, ESearchCase::IgnoreCase); });
}

const FSCTeam* FSCLeagueData::FindTeam(FName Id) const
{
	return Teams.FindByPredicate([Id](const FSCTeam& T) { return T.Id == Id; });
}

const FSCOpponent* FSCLeagueData::FindOpponent(FName Id) const
{
	return Opponents.FindByPredicate([Id](const FSCOpponent& O) { return O.Id == Id; });
}

const FSCSeries* FSCLeagueData::FindSeriesForBeat(FName Beat) const
{
	return Series.FindByPredicate([Beat](const FSCSeries& S) { return S.Beat == Beat; });
}

const FSCSeries* FSCLeagueData::FindFirstSeriesAt(FName Venue) const
{
	return Series.FindByPredicate([Venue](const FSCSeries& S) { return S.Venue == Venue; });
}
