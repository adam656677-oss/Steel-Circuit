#include "Arena/SCArenaHUD.h"

#include "Arena/SCArenaGameMode.h"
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

	DrawBotPanel(Mine, 24.f, 24.f, false);
	DrawBotPanel(Theirs, Canvas->ClipX - 24.f, 24.f, true);
	DrawClockAndBanner();
	DrawLockOnMarker(Mine);
	DrawAssistLog(Mine);
	if (Mode && Mode->IsTrainingOverlayOn())
	{
		DrawTrainingOverlay(Mine);
	}
	else if (Mode && Mode->bTrainingMode)
	{
		float Y = Canvas->ClipY - 40.f;
		Line(TEXT("F1 / View: training overlay"), 24.f, Y, Dim);
	}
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

#undef LOCTEXT_NAMESPACE
