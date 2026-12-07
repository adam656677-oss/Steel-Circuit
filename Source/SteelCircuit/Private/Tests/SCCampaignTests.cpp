#include "Campaign/SCCampaignSubsystem.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#define SC_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace SCCampaignTests
{
	FSCStoryBeat MakeBeat(FName Id, int32 Order, ESCStoryTrack Track, ESCBeatEdition Edition = ESCBeatEdition::Both, FName Flag = NAME_None)
	{
		FSCStoryBeat Beat;
		Beat.BeatId = Id;
		Beat.Order = Order;
		Beat.Track = Track;
		Beat.Edition = Edition;
		Beat.GrantsFlag = Flag;
		return Beat;
	}

	/** Deliberately out of order, as rows might be in the CSV. */
	TArray<FSCStoryBeat> MakeCalendar()
	{
		return {
			MakeBeat(TEXT("N1.1"), 115, ESCStoryTrack::Night),
			MakeBeat(TEXT("P0.1"), 0, ESCStoryTrack::Prologue, ESCBeatEdition::FullOnly),
			MakeBeat(TEXT("P0.1K"), 0, ESCStoryTrack::Prologue, ESCBeatEdition::SchoolOnly),
			MakeBeat(TEXT("D1.1"), 100, ESCStoryTrack::Day, ESCBeatEdition::Both, TEXT("MetTheGarage")),
			MakeBeat(TEXT("D1.2"), 110, ESCStoryTrack::Day)
		};
	}

	TArray<FName> Ids(const TArray<FSCStoryBeat>& Beats)
	{
		TArray<FName> Result;
		for (const FSCStoryBeat& Beat : Beats)
		{
			Result.Add(Beat.BeatId);
		}
		return Result;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCCampaignFullOrderTest, "SteelCircuit.Campaign.FullEditionInterleavesDayAndNight", SC_TEST_FLAGS)
bool FSCCampaignFullOrderTest::RunTest(const FString& Parameters)
{
	const TArray<FName> Order = SCCampaignTests::Ids(USCCampaignSubsystem::BuildPlaythroughOrder(SCCampaignTests::MakeCalendar(), true));
	const TArray<FName> Expected = { TEXT("P0.1"), TEXT("D1.1"), TEXT("D1.2"), TEXT("N1.1") };
	TestTrue(TEXT("Full edition: ER prologue, then days and nights by calendar order"), Order == Expected);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCCampaignSchoolOrderTest, "SteelCircuit.Campaign.SchoolEditionHasNoNights", SC_TEST_FLAGS)
bool FSCCampaignSchoolOrderTest::RunTest(const FString& Parameters)
{
	const TArray<FName> Order = SCCampaignTests::Ids(USCCampaignSubsystem::BuildPlaythroughOrder(SCCampaignTests::MakeCalendar(), false));
	const TArray<FName> Expected = { TEXT("P0.1K"), TEXT("D1.1"), TEXT("D1.2") };
	TestTrue(TEXT("School edition: bedtime-story prologue and days only"), Order == Expected);

	// A night beat mislabelled "Both" in the table still never reaches the kids' edition.
	const FSCStoryBeat Mislabelled = SCCampaignTests::MakeBeat(TEXT("N9.9"), 1, ESCStoryTrack::Night, ESCBeatEdition::Both);
	TestFalse(TEXT("Night beats are full edition only"), Mislabelled.IsInEdition(false));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSCCampaignProgressTest, "SteelCircuit.Campaign.CompletingBeatsAdvancesAndGrantsFlags", SC_TEST_FLAGS)
bool FSCCampaignProgressTest::RunTest(const FString& Parameters)
{
	USCCampaignSubsystem* Campaign = NewObject<USCCampaignSubsystem>();
	Campaign->bAutoSave = false;
	Campaign->SetBeats(USCCampaignSubsystem::BuildPlaythroughOrder(SCCampaignTests::MakeCalendar(), true));

	FSCStoryBeat Current;
	TestTrue(TEXT("Has a first beat"), Campaign->GetCurrentBeat(Current));
	TestTrue(TEXT("Starts on the prologue"), Current.BeatId == TEXT("P0.1"));

	Campaign->CompleteCurrentBeat();
	Campaign->CompleteCurrentBeat();
	TestTrue(TEXT("D1.1 grants its flag"), Campaign->HasFlag(TEXT("MetTheGarage")));
	TestTrue(TEXT("Now on D1.2"), Campaign->GetCurrentBeat(Current) && Current.BeatId == TEXT("D1.2"));

	Campaign->CompleteCurrentBeat();
	Campaign->CompleteCurrentBeat();
	TestTrue(TEXT("Finished after the last beat"), Campaign->IsFinished());
	TestFalse(TEXT("No beat once finished"), Campaign->GetCurrentBeat(Current));
	TestFalse(TEXT("Completing past the end does nothing"), Campaign->CompleteCurrentBeat());
	return true;
}

#undef SC_TEST_FLAGS

#endif
