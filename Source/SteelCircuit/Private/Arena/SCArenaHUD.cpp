#include "Arena/SCArenaHUD.h"

#include "Arena/SCArenaGameMode.h"
#include "Arena/SCPitStop.h"
#include "League/SCLeagueData.h"
#include "Bots/SCBotPawn.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "Workshop/SCWorkshopTypes.h"

#define LOCTEXT_NAMESPACE "SCArenaHUD"

namespace SCArenaStyle
{
	const FLinearColor Cyan(0.25f, 0.88f, 1.f);
	const FLinearColor Magenta(1.f, 0.25f, 0.7f);
	const FLinearColor Steel(0.85f, 0.88f, 0.92f);
	const FLinearColor Dim(0.5f, 0.53f, 0.58f);
	const FLinearColor Panel(0.02f, 0.03f, 0.05f, 0.78f);
	const FLinearColor BarBack(0.1f, 0.11f, 0.13f, 0.9f);
	const FLinearColor Healthy(0.3f, 0.9f, 0.45f);
	const FLinearColor Hurt(1.f, 0.75f, 0.15f);
	const FLinearColor Critical(1.f, 0.2f, 0.12f);
	const FLinearColor Heat(1.f, 0.45f, 0.1f);
	const FLinearColor Battery(0.4f, 0.8f, 1.f);
	constexpr float LineHeight = 20.f;
	constexpr float PanelWidth = 320.f;

	FLinearColor HealthColor(float Fraction)
	{
		return Fraction > 0.6f ? Healthy : (Fraction > 0.25f ? Hurt : Critical);
	}

	FString OutcomeLabel(ESCHitOutcome Outcome)
	{
		switch (Outcome)
		{
		case ESCHitOutcome::Hit: return TEXT("HIT");
		case ESCHitOutcome::Blocked: return TEXT("BLOCKED");
		case ESCHitOutcome::Parried: return TEXT("PARRIED");
		default: return TEXT("-");
		}
	}

	FString PhaseLabel(ESCCombatPhase Phase)
	{
		switch (Phase)
		{
		case ESCCombatPhase::Idle: return TEXT("free");
		case ESCCombatPhase::Startup: return TEXT("startup");
		case ESCCombatPhase::Active: return TEXT("ACTIVE");
		case ESCCombatPhase::Recovery: return TEXT("recovery");
		case ESCCombatPhase::HitStun: return TEXT("hit stun");
		case ESCCombatPhase::BlockStun: return TEXT("block stun");
		case ESCCombatPhase::Held: return TEXT("HELD");
		case ESCCombatPhase::Backfire: return TEXT("BACKFIRE");
		default: return TEXT("OUT");
		}
	}

	FString Signed(int32 Value)
	{
		return Value > 0 ? FString::Printf(TEXT("+%d"), Value) : FString::FromInt(Value);
	}
}

using namespace SCArenaStyle;

void ASCArenaHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}
	const ASCArenaGameMode* Mode = GetWorld()->GetAuthGameMode<ASCArenaGameMode>();
	const ASCBotPawn* Mine = Cast<ASCBotPawn>(GetOwningPawn());
	const ASCBotPawn* Theirs = Mine ? Mine->GetOpponent() : (Mode ? Mode->GetOpponentBot() : nullptr);

	const ESCMatchPhase Phase = Mode ? Mode->GetPhase() : ESCMatchPhase::Training;
	switch (Phase)
	{
	case ESCMatchPhase::Entrance:
		DrawLetterbox(1.f);
		DrawEntranceCard(Mode);
		break;

	case ESCMatchPhase::Replay:
		DrawLetterbox(1.f);
		DrawReplayTag(Mode);
		break;

	case ESCMatchPhase::Result:
		DrawLetterbox(0.6f);
		DrawResult(Mode);
		break;

	case ESCMatchPhase::PitStop:
		DrawPitStop(Mode);
		break;

	case ESCMatchPhase::SeriesOver:
		DrawLetterbox(0.6f);
		DrawSeriesBoard(Mode);
		break;

	default:
		// Countdown, fight, the knockout and training: the fight HUD.
		DrawBotPanel(Mine, 24.f, 24.f, false);
		DrawBotPanel(Theirs, Canvas->ClipX - 24.f, 24.f, true);
		DrawClockAndBanner();
		DrawSeriesStrip(Mode);
		if (Phase == ESCMatchPhase::Countdown)
		{
			DrawCountdown(Mode);
		}
		if (Phase == ESCMatchPhase::Fight || Phase == ESCMatchPhase::Training)
		{
			DrawLockOnMarker(Mine);
			DrawAssistLog(Mine);
		}
		if (Mode && Mode->IsTrainingOverlayOn())
		{
			DrawTrainingOverlay(Mine);
		}
		else if (Mode && Mode->bTrainingMode)
		{
			float Y = Canvas->ClipY - 40.f;
			Line(TEXT("F1 / View: training overlay"), 24.f, Y, Dim);
		}
		break;
	}
	DrawPrompt(Mode);
}

void ASCArenaHUD::DrawPanel(float X, float Y, float W, float H)
{
	DrawRect(Panel, X, Y, W, H);
}

void ASCArenaHUD::Line(const FString& Text, float X, float& Y, const FLinearColor& Color, bool bRightAligned, float Scale)
{
	UFont* Font = GEngine->GetSmallFont();
	float W = 0.f, H = 0.f;
	GetTextSize(Text, W, H, Font, Scale);
	DrawText(Text, Color, bRightAligned ? X - W : X, Y, Font, Scale);
	Y += LineHeight * Scale;
}

void ASCArenaHUD::DrawBar(float X, float Y, float Width, float Height, float Fraction, const FLinearColor& Fill, const FString& Label, bool bRightAligned)
{
	const float Left = bRightAligned ? X - Width : X;
	DrawRect(BarBack, Left, Y, Width, Height);
	const float FillW = Width * FMath::Clamp(Fraction, 0.f, 1.f);
	// Right-aligned panels drain toward the screen edge, like a fighting game.
	DrawRect(Fill, bRightAligned ? Left + Width - FillW : Left, Y, FillW, Height);
	if (!Label.IsEmpty())
	{
		UFont* Font = GEngine->GetSmallFont();
		DrawText(Label, Steel, Left + 6.f, Y + (Height - 14.f) * 0.5f, Font, 0.85f);
	}
}

void ASCArenaHUD::DrawBotPanel(const ASCBotPawn* Bot, float X, float Y, bool bRight)
{
	if (!Bot)
	{
		return;
	}
	const float Left = bRight ? X - PanelWidth : X;
	DrawPanel(Left - 12.f, Y - 10.f, PanelWidth + 24.f, 262.f);

	const FSCCombatState& C = Bot->GetCombat();
	const FSCDamageModel& D = Bot->GetDamage();
	const float Anchor = X;

	float Line_Y = Y;
	Line(Bot->GetDisplayName().ToString().ToUpper(), Anchor, Line_Y, bRight ? Magenta : Cyan, bRight, 1.2f);

	// Overall integrity, big.
	DrawBar(Anchor, Line_Y, PanelWidth, 14.f, D.TotalFraction(), HealthColor(D.TotalFraction()), FString(), bRight);
	Line_Y += 22.f;

	// One bar per part: which system is failing matters (GDD: per-part durability).
	for (int32 i = 0; i < FSCDamageModel::NumSlots; ++i)
	{
		const ESCPartSlot Slot = static_cast<ESCPartSlot>(i);
		const FSCPartHealth& H = D.GetPart(Slot);
		FString Label = FSCBuildBench::SlotLabel(Slot).ToString();
		if (!H.bPresent)
		{
			Label += TEXT("  (none)");
		}
		else if (H.IsDisabled())
		{
			Label += TEXT("  OUT");
		}
		DrawBar(Anchor, Line_Y, PanelWidth, 12.f, H.bPresent ? H.Fraction() : 0.f, H.IsDisabled() ? Critical : HealthColor(H.Fraction()), Label, bRight);
		Line_Y += 15.f;
	}
	Line_Y += 4.f;

	// Heat: flashes when the breaker trips.
	const bool bFlash = FMath::Fmod(GetWorld()->GetTimeSeconds(), 0.4) < 0.2;
	FString HeatLabel = C.IsOverheated() ? TEXT("OVERHEAT") : (C.IsWeaponLocked() ? TEXT("VENTING") : TEXT("Heat"));
	DrawBar(Anchor, Line_Y, PanelWidth, 12.f, C.GetHeat() / FSCCombatState::MaxHeat,
		C.IsOverheated() && bFlash ? Critical : Heat, HeatLabel, bRight);
	Line_Y += 15.f;
	const bool bReady = C.IsOverchargeReady();
	DrawBar(Anchor, Line_Y, PanelWidth, 12.f, C.GetOvercharge() / FSCCombatState::MaxOvercharge,
		bReady && bFlash ? FLinearColor::White : Magenta, bReady ? TEXT("OVERCHARGE READY") : TEXT("Overcharge"), bRight);
	Line_Y += 15.f;
	DrawBar(Anchor, Line_Y, PanelWidth, 8.f, Bot->GetBattery() / 100.f, Bot->GetBattery() < 20.f ? Critical : Battery, FString(), bRight);
	Line_Y += 14.f;

	const TCHAR* Armor = C.GetProfile().Armor == ESCArmorTier::Heavy ? TEXT("heavy armor") : (C.GetProfile().Armor == ESCArmorTier::Light ? TEXT("light armor") : TEXT("no armor"));
	const FString Status = FString::Printf(TEXT("%s  |  %s  |  %s"), *C.GetMoveset().Name.ToString(), Armor,
		Bot->IsAssistActive() ? TEXT("assist on") : TEXT("assist off"));
	Line(Status, Anchor, Line_Y, Dim, bRight, 0.85f);
	if (C.GetProfile().BackfireChance > 0.f)
	{
		Line(FString::Printf(TEXT("Overcharge backfire risk %d%%"), FMath::RoundToInt(C.GetProfile().BackfireChance * 100.f)), Anchor, Line_Y,
			C.GetProfile().BackfireChance >= 0.3f ? Critical : Hurt, bRight, 0.85f);
	}
}

void ASCArenaHUD::DrawClockAndBanner()
{
	const ASCArenaGameMode* Mode = GetWorld()->GetAuthGameMode<ASCArenaGameMode>();
	if (!Mode)
	{
		return;
	}
	UFont* Large = GEngine->GetLargeFont();
	float W = 0.f, H = 0.f;

	const FString Clock = Mode->bTrainingMode ? TEXT("TRAINING")
		: FString::Printf(TEXT("%d:%02d"), FMath::FloorToInt(Mode->GetTimeLeft() / 60.f), FMath::FloorToInt(FMath::Fmod(Mode->GetTimeLeft(), 60.f)));
	GetTextSize(Clock, W, H, Large, 1.4f);
	DrawRect(Panel, (Canvas->ClipX - W) * 0.5f - 16.f, 18.f, W + 32.f, H + 12.f);
	DrawText(Clock, Mode->GetTimeLeft() < 30.f && !Mode->bTrainingMode ? Critical : Steel, (Canvas->ClipX - W) * 0.5f, 24.f, Large, 1.4f);

	const FText Banner = Mode->GetBanner();
	if (!Banner.IsEmpty())
	{
		TArray<FString> Lines;
		Banner.ToString().ParseIntoArrayLines(Lines);
		float Y = Canvas->ClipY * 0.36f;
		for (int32 i = 0; i < Lines.Num(); ++i)
		{
			const float Scale = i == 0 ? 2.6f : 1.6f;
			GetTextSize(Lines[i], W, H, Large, Scale);
			DrawText(Lines[i], i == 0 ? Cyan : Steel, (Canvas->ClipX - W) * 0.5f, Y, Large, Scale);
			Y += H + 6.f;
		}
	}
}

void ASCArenaHUD::DrawLockOnMarker(const ASCBotPawn* Bot)
{
	const ASCBotPawn* Foe = Bot ? Bot->GetOpponent() : nullptr;
	if (!Foe || !Bot->IsLockedOn() || Foe->IsKnockedOut())
	{
		return;
	}
	const FVector Screen = Project(Foe->GetActorLocation() + FVector(0.f, 0.f, 70.f));
	if (Screen.Z <= 0.f)
	{
		return;
	}
	const float S = 9.f;
	DrawLine(Screen.X - S, Screen.Y - S, Screen.X, Screen.Y, Magenta, 2.f);
	DrawLine(Screen.X + S, Screen.Y - S, Screen.X, Screen.Y, Magenta, 2.f);
}

void ASCArenaHUD::DrawAssistLog(const ASCBotPawn* Bot)
{
	if (!Bot || Bot->GetAssistLog().Num() == 0)
	{
		return;
	}
	float Y = Canvas->ClipY - 30.f - Bot->GetAssistLog().Num() * LineHeight;
	const float X = Canvas->ClipX - 24.f;
	Line(TEXT("ASSIST"), X, Y, Cyan, true);
	for (const FString& Entry : Bot->GetAssistLog())
	{
		Line(Entry, X, Y, Steel, true, 0.9f);
	}
}

void ASCArenaHUD::DrawTrainingOverlay(const ASCBotPawn* Bot)
{
	const ASCArenaGameMode* Mode = GetWorld()->GetAuthGameMode<ASCArenaGameMode>();
	if (!Bot || !Mode)
	{
		return;
	}
	const FSCCombatState& C = Bot->GetCombat();
	const float X = 24.f;
	const float Top = Canvas->ClipY - 360.f;
	DrawPanel(X - 12.f, Top - 10.f, 430.f, 350.f);
	float Y = Top;

	Line(TEXT("TRAINING"), X, Y, Cyan, false, 1.1f);

	// Frame data for the move in progress, from the move table.
	if (const FSCMove* Move = C.GetMove())
	{
		Line(FString::Printf(TEXT("%s   startup %d  active %d  recovery %d"), *Move->Name.ToString(), Move->Startup, C.GetActiveFrames(), Move->Recovery), X, Y, Steel);
		Line(FString::Printf(TEXT("on hit %s   on block %s   %s"), *Signed(Move->AdvantageOnHit()), *Signed(Move->AdvantageOnBlock()),
			Move->bUnblockable ? TEXT("UNBLOCKABLE") : (Move->bArmored ? TEXT("ARMORED") : TEXT(""))), X, Y, Dim);
	}
	else
	{
		Line(FString::Printf(TEXT("state: %s"), *PhaseLabel(C.GetPhase())), X, Y, Steel);
		Line(TEXT(" "), X, Y, Dim);
	}

	// What the last attack actually did.
	const FSCHitLog& Last = Bot->GetLastHit();
	if (Last.bValid)
	{
		Line(FString::Printf(TEXT("last: %s  %s  %.1f dmg  %s frames"), *Last.MoveName.ToString(), *OutcomeLabel(Last.Outcome), Last.Damage, *Signed(Last.Advantage)),
			X, Y, Last.Advantage >= 0 ? Healthy : Hurt);
	}
	else
	{
		Line(TEXT("last: -"), X, Y, Dim);
	}

	// Opponent state, so you can see your punish window.
	if (const ASCBotPawn* Foe = Bot->GetOpponent())
	{
		Line(FString::Printf(TEXT("dummy: %s  (%s)"), *PhaseLabel(Foe->GetCombat().GetPhase()),
			*ASCBotAIController::BehaviorLabel(Mode->GetDummyBehavior()).ToString()), X, Y, Steel);
	}

	// Input display, newest first, with the frame gap between presses.
	FString Inputs;
	const TArray<FSCInputRecord>& History = Bot->GetInputHistory();
	for (int32 i = History.Num() - 1; i >= 0 && i >= History.Num() - 10; --i)
	{
		const int32 Gap = i > 0 ? History[i].Frame - History[i - 1].Frame : 0;
		Inputs += i > 0 ? FString::Printf(TEXT("%s(%d) "), *History[i].Label, Gap) : History[i].Label;
	}
	Line(FString::Printf(TEXT("inputs: %s"), Inputs.IsEmpty() ? TEXT("-") : *Inputs), X, Y, Steel);

	Y += 6.f;
	const FSCCombatProfile& P = C.GetProfile();
	Line(FString::Printf(TEXT("parry window %d f   block startup %d f   chip x%.1f"), P.bAllowParry ? P.ParryWindow : 0, P.BlockStartup, P.BlockFactor), X, Y, Dim);
	Line(FString::Printf(TEXT("heat %.0f  (sheds %.1f/s)   spin %.0f%%"), C.GetHeat(), P.HeatDissipation, C.GetSpin() * 100.f), X, Y, Dim);
	Line(FString::Printf(TEXT("moveset: %s   max string %d"), Mode->IsFullMoveset() ? TEXT("full") : TEXT("School League"), P.MaxChain), X, Y, Dim);
	Line(FString::Printf(TEXT("weapon: %s%s"), *C.GetMoveset().Name.ToString(),
		Mode->GetPracticeWeapon() == ESCWeaponArchetype::None ? TEXT("  (yours)") : TEXT("  (practice)")), X, Y, Dim);

	Y += 6.f;
	Line(TEXT("F1 overlay   F2 dummy   F3 reset   F4 weapon   F5 moveset"), X, Y, Cyan, false, 0.85f);
	Line(TEXT("LMB light  RMB heavy  Q special  Shift block  Space dash  F overcharge  Tab lock-on"), X, Y, Dim, false, 0.85f);
}

// Broadcast package -------------------------------------------------------------

namespace SCArenaStyle
{
	const FLinearColor Gold(1.f, 0.78f, 0.25f);
	const FLinearColor Black(0.f, 0.f, 0.f, 1.f);

	FString SlotLabel(ESCPartSlot Slot)
	{
		return StaticEnum<ESCPartSlot>()->GetDisplayNameTextByValue(static_cast<int64>(Slot)).ToString();
	}

	FString CategoryLabel(int32 Category)
	{
		switch (static_cast<ESCJudgeCategory>(Category))
		{
		case ESCJudgeCategory::Damage: return TEXT("Damage");
		case ESCJudgeCategory::Aggression: return TEXT("Aggression");
		default: return TEXT("Control");
		}
	}
}

void ASCArenaHUD::Centered(const FString& Text, float Y, const FLinearColor& Color, float Scale, bool bLarge)
{
	UFont* Font = bLarge ? GEngine->GetLargeFont() : GEngine->GetSmallFont();
	float W = 0.f, H = 0.f;
	GetTextSize(Text, W, H, Font, Scale);
	DrawText(Text, Color, (Canvas->ClipX - W) * 0.5f, Y, Font, Scale);
}

void ASCArenaHUD::DrawLetterbox(float Amount)
{
	const float Bar = Canvas->ClipY * 0.1f * Amount;
	DrawRect(Black, 0.f, 0.f, Canvas->ClipX, Bar);
	DrawRect(Black, 0.f, Canvas->ClipY - Bar, Canvas->ClipX, Bar);
}

void ASCArenaHUD::DrawSeriesStrip(const ASCArenaGameMode* Mode)
{
	const FSCSeries* Series = Mode ? Mode->GetSeries() : nullptr;
	const FSCVenue* Venue = Mode ? Mode->GetVenue() : nullptr;
	if (!Series || !Venue)
	{
		return;
	}
	const FString Text = FString::Printf(TEXT("%s  -  %s  -  MATCH %d OF %d%s"), *Venue->Name.ToString().ToUpper(), *Series->Title.ToString(),
		Mode->GetMatchIndex() + 1, Series->Opponents.Num(), Mode->IsStorySeries() ? TEXT("") : TEXT("  (EXHIBITION)"));
	Centered(Text, 78.f, Dim, 0.9f, false);
}

void ASCArenaHUD::DrawEntranceCard(const ASCArenaGameMode* Mode)
{
	const bool bPlayer = Mode->GetEntranceSubject() == 0;
	const ASCBotPawn* Bot = bPlayer ? Mode->GetPlayerBot() : Mode->GetOpponentBot();
	const FSCOpponent* Foe = Mode->GetCurrentOpponent();
	const FSCTeam* Team = bPlayer ? Mode->FindTeam(TEXT("Hornets")) : (Foe ? Mode->FindTeam(Foe->Team) : nullptr);
	if (!Bot)
	{
		return;
	}
	const FLinearColor Accent = bPlayer ? Cyan : Magenta;
	const float X = bPlayer ? 60.f : Canvas->ClipX - 60.f;
	const float Top = Canvas->ClipY * 0.58f;
	const float Width = 560.f;
	const float Left = bPlayer ? X : X - Width;

	// Slides in over the first half second.
	const float Slide = FMath::Clamp(Mode->GetPhaseTime() / 0.5f, 0.f, 1.f);
	const float Ease = 1.f - FMath::Square(1.f - Slide);
	const float Offset = (1.f - Ease) * (bPlayer ? -Width : Width);
	DrawRect(Panel, Left + Offset - 16.f, Top - 12.f, Width + 32.f, 190.f);
	DrawRect(Accent, Left + Offset - 16.f, Top - 12.f, 6.f, 190.f);

	float Y = Top;
	const float TextX = (bPlayer ? Left + 8.f : X - 8.f) + Offset;
	Line(bPlayer ? TEXT("IN THIS CORNER") : TEXT("AND THEIR OPPONENT"), TextX, Y, Dim, !bPlayer, 0.9f);
	Line(Bot->GetDisplayName().ToString().ToUpper(), TextX, Y, Accent, !bPlayer, 2.2f);
	if (Team)
	{
		Line(Team->Name.ToString(), TextX, Y, Steel, !bPlayer, 1.1f);
	}
	if (Foe && !bPlayer)
	{
		Line(FString::Printf(TEXT("Pilot: %s"), *Foe->Pilot.ToString()), TextX, Y, Steel, true);
		if (!Foe->EntranceLine.IsEmpty())
		{
			Line(FString::Printf(TEXT("\"%s\""), *Foe->EntranceLine.ToString()), TextX, Y, Gold, true, 0.95f);
		}
		if (Foe->bChampion)
		{
			Line(TEXT("CHAMPION"), TextX, Y, Critical, true, 1.1f);
		}
	}
	else if (Team && !Team->Motto.IsEmpty())
	{
		Line(FString::Printf(TEXT("\"%s\""), *Team->Motto.ToString()), TextX, Y, Gold, false, 0.95f);
	}

	if (const FSCVenue* Venue = Mode->GetVenue())
	{
		Centered(Venue->Name.ToString().ToUpper(), Canvas->ClipY * 0.1f + 14.f, Steel, 1.3f);
		if (const FSCSeries* Series = Mode->GetSeries())
		{
			Centered(FString::Printf(TEXT("%s  -  match %d of %d"), *Series->Title.ToString(), Mode->GetMatchIndex() + 1, Series->Opponents.Num()),
				Canvas->ClipY * 0.1f + 52.f, Dim, 1.f, false);
		}
	}
}

void ASCArenaHUD::DrawCountdown(const ASCArenaGameMode* Mode)
{
	const int32 Count = Mode->GetCountdown();
	if (Count <= 0)
	{
		return;
	}
	// Each number pops in large and settles.
	const float Into = FMath::Frac(Mode->GetPhaseTime());
	const float Scale = FMath::Lerp(6.f, 4.f, FMath::Clamp(Into * 4.f, 0.f, 1.f));
	Centered(FString::FromInt(Count), Canvas->ClipY * 0.32f, Count == 1 ? Critical : Gold, Scale);
}

void ASCArenaHUD::DrawReplayTag(const ASCArenaGameMode* Mode)
{
	const float Bar = Canvas->ClipY * 0.1f;
	// Blinking REC-style tag and a scrub bar along the bottom letterbox.
	if (FMath::Frac(GetWorld()->GetRealTimeSeconds()) < 0.65f)
	{
		DrawRect(Critical, 40.f, Bar * 0.5f - 6.f, 12.f, 12.f);
	}
	DrawText(TEXT("REPLAY"), Steel, 62.f, Bar * 0.5f - 12.f, GEngine->GetLargeFont(), 1.f);
	const float W = Canvas->ClipX - 80.f;
	DrawRect(BarBack, 40.f, Canvas->ClipY - Bar * 0.5f, W, 4.f);
	DrawRect(Cyan, 40.f, Canvas->ClipY - Bar * 0.5f, W * Mode->GetReplayProgress(), 4.f);
	if (!Mode->GetResultHow().IsEmpty())
	{
		Centered(Mode->GetResultHow().ToString(), Bar * 0.5f - 12.f, Gold, 1.f);
	}
}

void ASCArenaHUD::DrawResult(const ASCArenaGameMode* Mode)
{
	const ASCBotPawn* Mine = Mode->GetPlayerBot();
	const ASCBotPawn* Theirs = Mode->GetOpponentBot();
	float Y = Canvas->ClipY * 0.14f;
	Centered(Mode->GetResultHow().ToString().ToUpper(), Y, Gold, 1.4f);
	Y += 44.f;
	if (Mode->WasDraw())
	{
		Centered(TEXT("DRAW"), Y, Steel, 3.f);
	}
	else
	{
		const ASCBotPawn* Winner = Mode->DidPlayerWin() ? Mine : Theirs;
		Centered(FString::Printf(TEXT("%s WINS"), Winner ? *Winner->GetDisplayName().ToString().ToUpper() : TEXT("")), Y, Mode->DidPlayerWin() ? Cyan : Magenta, 3.f);
	}
	Y += 90.f;
	if (Mode->HasDecision())
	{
		DrawScorecards(Mode, Y);
	}
	else if (Mine)
	{
		Centered(FString::Printf(TEXT("Your bot: %d%% intact"), FMath::RoundToInt(Mine->GetDamage().TotalFraction() * 100.f)), Y, Steel, 1.f, false);
	}
}

void ASCArenaHUD::DrawScorecards(const ASCArenaGameMode* Mode, float Top)
{
	const FSCJudgesDecision& Decision = Mode->GetDecision();
	const float CardW = 300.f;
	const float Gap = 24.f;
	const float Left0 = (Canvas->ClipX - (CardW * 3.f + Gap * 2.f)) * 0.5f;
	const int32 Categories = static_cast<int32>(ESCJudgeCategory::Count);

	for (int32 c = 0; c < 3; ++c)
	{
		const FSCJudgeCard& Card = Decision.Cards[c];
		// Cards turn over one at a time.
		const float Reveal = Mode->GetPhaseTime() - 0.4f * c;
		if (Reveal < 0.f)
		{
			continue;
		}
		const float X = Left0 + c * (CardW + Gap);
		DrawPanel(X, Top, CardW, 200.f);
		const FLinearColor Edge = Card.Winner == 0 ? Cyan : (Card.Winner == 1 ? Magenta : Steel);
		DrawRect(Edge, X, Top, CardW, 4.f);
		float Y = Top + 10.f;
		Line(Card.Judge.ToString(), X + 12.f, Y, Steel, false, 1.f);
		Y += 4.f;
		for (int32 k = 0; k < Categories; ++k)
		{
			float RowY = Y;
			Line(FString::Printf(TEXT("%s  x%d"), *CategoryLabel(k), Card.Weights[k]), X + 12.f, RowY, Dim, false, 0.9f);
			RowY = Y;
			Line(FString::Printf(TEXT("%d - %d"), Card.Points[0][k], Card.Points[1][k]), X + CardW - 12.f, RowY, Steel, true, 0.9f);
			Y += LineHeight;
		}
		Y += 8.f;
		float TotalY = Y;
		Line(TEXT("TOTAL"), X + 12.f, TotalY, Steel, false, 1.1f);
		TotalY = Y;
		Line(FString::Printf(TEXT("%d - %d"), Card.Total[0], Card.Total[1]), X + CardW - 12.f, TotalY, Edge, true, 1.1f);
	}
	if (Mode->GetPhaseTime() > 1.3f)
	{
		Centered(Decision.Describe().ToString().ToUpper(), Top + 220.f, Gold, 1.3f);
	}
}

void ASCArenaHUD::DrawPitStop(const ASCArenaGameMode* Mode)
{
	const FSCPitStop& Pit = Mode->GetPitStop();
	const TArray<FSCRepairTask>& Tasks = Pit.GetTasks();
	const float W = 760.f;
	const float Left = (Canvas->ClipX - W) * 0.5f;
	const float Top = Canvas->ClipY * 0.12f;
	const float Height = 150.f + FMath::Max(1, Tasks.Num()) * 34.f + 150.f;
	DrawPanel(Left - 20.f, Top - 16.f, W + 40.f, Height);
	DrawRect(Gold, Left - 20.f, Top - 16.f, W + 40.f, 4.f);

	float Y = Top;
	Line(TEXT("ARENA WORKSHOP"), Left, Y, Gold, false, 1.6f);
	float ClockY = Top;
	const float T = Pit.GetTimeLeft();
	Line(FString::Printf(TEXT("%d:%02d"), FMath::FloorToInt(T / 60.f), FMath::FloorToInt(FMath::Fmod(T, 60.f))), Left + W, ClockY, T < 15.f ? Critical : Steel, true, 1.6f);
	Line(TEXT("Whatever isn't fixed when the clock runs out goes into the next fight broken."), Left, Y, Dim, false, 0.9f);
	Y += 10.f;

	if (Tasks.Num() == 0)
	{
		Line(TEXT("No repairs needed."), Left, Y, Healthy, false, 1.1f);
	}
	for (int32 i = 0; i < Tasks.Num(); ++i)
	{
		const FSCRepairTask& Task = Tasks[i];
		const bool bSelected = i == Mode->GetPitSelection();
		if (bSelected)
		{
			DrawRect(FLinearColor(0.25f, 0.88f, 1.f, 0.12f), Left - 8.f, Y - 4.f, W + 16.f, 30.f);
		}
		const bool bHeavy = Task.Depth == ESCRepairDepth::Heavy;
		FString State;
		FLinearColor Color = Steel;
		if (Task.bDone)
		{
			State = TEXT("DONE");
			Color = Healthy;
		}
		else if (Pit.GetWorkingTask() == i)
		{
			State = FString::Printf(TEXT("working %d%%"), FMath::RoundToInt(Pit.GetWorkProgress() * 100.f));
			Color = Gold;
		}
		else if (bHeavy && !Task.bDiagnosed)
		{
			State = TEXT("needs diagnosis");
			Color = Critical;
		}
		else
		{
			State = FString::Printf(TEXT("%.0fs"), Task.WorkSeconds);
		}
		float RowY = Y;
		Line(FString::Printf(TEXT("%s%s  -  %s"), bSelected ? TEXT("> ") : TEXT("  "), *SlotLabel(Task.Slot), bHeavy ? TEXT("HEAVY (disabled)") : TEXT("light")),
			Left, RowY, bHeavy ? Hurt : Steel, false, 1.1f);
		RowY = Y;
		Line(State, Left + W, RowY, Color, true, 1.1f);
		if (Pit.GetWorkingTask() == i)
		{
			DrawRect(BarBack, Left + 20.f, Y + 24.f, W - 20.f, 3.f);
			DrawRect(Gold, Left + 20.f, Y + 24.f, (W - 20.f) * Pit.GetWorkProgress(), 3.f);
		}
		Y += 34.f;
	}

	// The diagnosis for the selected heavy job.
	Y += 8.f;
	if (Tasks.IsValidIndex(Mode->GetPitSelection()))
	{
		const FSCRepairTask& Task = Tasks[Mode->GetPitSelection()];
		if (Task.Depth == ESCRepairDepth::Heavy && !Task.bDiagnosed && !Task.bDone)
		{
			Line(FString::Printf(TEXT("SYMPTOM: %s"), *Task.Fault.Symptom.ToString()), Left, Y, Steel, false, 1.f);
			const TCHAR* Buttons[3] = { TEXT("LIGHT"), TEXT("HEAVY"), TEXT("SPECIAL") };
			for (int32 f = 0; f < Task.Fault.Fixes.Num() && f < 3; ++f)
			{
				const bool bWrong = Task.WrongTries.Contains(f);
				Line(FString::Printf(TEXT("  [%s]  %s%s"), Buttons[f], *Task.Fault.Fixes[f].ToString(), bWrong ? TEXT("   X") : TEXT("")),
					Left, Y, bWrong ? Dim : Cyan, false, 0.95f);
			}
		}
	}
	if (!Mode->GetPitMessage().IsEmpty())
	{
		Y += 8.f;
		Line(Mode->GetPitMessage().ToString(), Left, Y, Mode->WasPitMessageGood() ? Healthy : Critical, false, 0.95f);
	}
}

void ASCArenaHUD::DrawSeriesBoard(const ASCArenaGameMode* Mode)
{
	float Y = Canvas->ClipY * 0.16f;
	const FSCSeries* Series = Mode->GetSeries();
	Centered(Mode->IsSeriesComplete() ? TEXT("SERIES COMPLETE") : TEXT("SERIES OVER"), Y, Mode->IsSeriesComplete() ? Gold : Steel, 2.4f);
	Y += 70.f;
	if (Series)
	{
		Centered(Series->Title.ToString(), Y, Steel, 1.2f);
		Y += 40.f;
	}
	for (const FSCMatchRecord& Record : Mode->GetRecords())
	{
		FString Name = Record.Opponent.ToString();
		if (const FSCOpponent* Foe = Mode->FindOpponent(Record.Opponent))
		{
			Name = Foe->BotName.ToString();
		}
		const FString Result = !Record.bPlayed ? TEXT("-") : (Record.bWon ? TEXT("WON") : TEXT("LOST"));
		Centered(FString::Printf(TEXT("%s   %s   %s"), *Name, *Result, *Record.How.ToString()), Y,
			!Record.bPlayed ? Dim : (Record.bWon ? Healthy : Critical), 1.f, false);
		Y += LineHeight * 1.3f;
	}
	if (!Mode->IsStorySeries())
	{
		Y += 10.f;
		Centered(TEXT("Exhibition: the story moves on when this venue's match comes up."), Y, Dim, 0.9f, false);
	}
}

void ASCArenaHUD::DrawPrompt(const ASCArenaGameMode* Mode)
{
	if (!Mode)
	{
		return;
	}
	const FText Prompt = Mode->GetPrompt();
	if (!Prompt.IsEmpty())
	{
		Centered(Prompt.ToString(), Canvas->ClipY - 36.f, Steel, 0.95f, false);
	}
}

#undef LOCTEXT_NAMESPACE
