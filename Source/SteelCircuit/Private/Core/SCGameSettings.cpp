#include "Core/SCGameSettings.h"

#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

ESCEdition USCGameSettings::GetActiveEdition()
{
	if (FParse::Param(FCommandLine::Get(), TEXT("SchoolEdition")))
	{
		return ESCEdition::SchoolLeague;
	}
	return GetDefault<USCGameSettings>()->Edition;
}

bool USCGameSettings::IsNeonLeagueAvailable()
{
	return GetActiveEdition() == ESCEdition::Full;
}
