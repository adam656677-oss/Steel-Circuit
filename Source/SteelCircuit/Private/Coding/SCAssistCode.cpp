#include "Coding/SCAssistCode.h"

#define LOCTEXT_NAMESPACE "SCAssist"

// ---------------------------------------------------------------------------
// Blocks

FSCAssistBlock FSCAssistBlock::MakeEvent(ESCAssistEvent InEvent)
{
	FSCAssistBlock B;
	B.Kind = ESCBlockKind::Event;
	B.Event = InEvent;
	return B;
}

FSCAssistBlock FSCAssistBlock::MakeAction(ESCAssistAction InAction, float InValue)
{
	FSCAssistBlock B;
	B.Kind = ESCBlockKind::Action;
	B.Action = InAction;
	B.Value = InAction == ESCAssistAction::Wait ? InValue : 0.f;
	return B;
}

FSCAssistBlock FSCAssistBlock::MakeIf(ESCAssistSensor InSensor, ESCCompareOp InOp, float InValue)
{
	FSCAssistBlock B;
	B.Kind = ESCBlockKind::If;
	B.Sensor = InSensor;
	B.Op = InOp;
	B.Value = InValue;
	return B;
}

FSCAssistBlock FSCAssistBlock::MakeElse()
{
	FSCAssistBlock B;
	B.Kind = ESCBlockKind::Else;
	return B;
}

FSCAssistBlock FSCAssistBlock::MakeRepeat(int32 InCount)
{
	FSCAssistBlock B;
	B.Kind = ESCBlockKind::Repeat;
	B.Count = InCount;
	return B;
}

FSCAssistBlock FSCAssistBlock::MakeEnd()
{
	FSCAssistBlock B;
	B.Kind = ESCBlockKind::End;
	return B;
}

bool FSCAssistBlock::operator==(const FSCAssistBlock& Other) const
{
	if (Kind != Other.Kind)
	{
		return false;
	}
	switch (Kind)
	{
	case ESCBlockKind::Event: return Event == Other.Event;
	case ESCBlockKind::Action: return Action == Other.Action && (Action != ESCAssistAction::Wait || FMath::IsNearlyEqual(Value, Other.Value, 0.001f));
	case ESCBlockKind::If: return Sensor == Other.Sensor && Op == Other.Op && FMath::IsNearlyEqual(Value, Other.Value, 0.001f);
	case ESCBlockKind::Repeat: return Count == Other.Count;
	default: return true;
	}
}

// ---------------------------------------------------------------------------
// Sensors

float FSCAssistSensors::Get(ESCAssistSensor Sensor) const
{
	switch (Sensor)
	{
	case ESCAssistSensor::ImpactForce: return ImpactForce;
	case ESCAssistSensor::EdgeDistance: return EdgeDistance;
	case ESCAssistSensor::Heat: return Heat;
	case ESCAssistSensor::Battery: return Battery;
	case ESCAssistSensor::EnemyDistance: return EnemyDistance;
	case ESCAssistSensor::Speed: return Speed;
	}
	return 0.f;
}

void FSCAssistSensors::Set(ESCAssistSensor Sensor, float Value)
{
	switch (Sensor)
	{
	case ESCAssistSensor::ImpactForce: ImpactForce = Value; break;
	case ESCAssistSensor::EdgeDistance: EdgeDistance = Value; break;
	case ESCAssistSensor::Heat: Heat = Value; break;
	case ESCAssistSensor::Battery: Battery = Value; break;
	case ESCAssistSensor::EnemyDistance: EnemyDistance = Value; break;
	case ESCAssistSensor::Speed: Speed = Value; break;
	}
}

// ---------------------------------------------------------------------------
// Names

namespace
{
	constexpr int32 NumEvents = 6;
	constexpr int32 NumSensors = 6;
	constexpr int32 NumActions = 6;
	constexpr int32 NumOps = 6;
}

FString SCAssistNames::EventKeyword(ESCAssistEvent Event)
{
	switch (Event)
	{
	case ESCAssistEvent::MatchStart: return TEXT("match_start");
	case ESCAssistEvent::ImpactDetected: return TEXT("impact_detected");
	case ESCAssistEvent::ProximityToEdge: return TEXT("proximity_to_edge");
	case ESCAssistEvent::HeatCritical: return TEXT("heat_critical");
	case ESCAssistEvent::BatteryLow: return TEXT("battery_low");
	case ESCAssistEvent::EnemyClose: return TEXT("enemy_close");
	}
	return FString();
}

FString SCAssistNames::SensorKeyword(ESCAssistSensor Sensor)
{
	switch (Sensor)
	{
	case ESCAssistSensor::ImpactForce: return TEXT("impact_force");
	case ESCAssistSensor::EdgeDistance: return TEXT("edge_distance");
	case ESCAssistSensor::Heat: return TEXT("heat");
	case ESCAssistSensor::Battery: return TEXT("battery");
	case ESCAssistSensor::EnemyDistance: return TEXT("enemy_distance");
	case ESCAssistSensor::Speed: return TEXT("speed");
	}
	return FString();
}

FString SCAssistNames::ActionKeyword(ESCAssistAction Action)
{
	switch (Action)
	{
	case ESCAssistAction::Brace: return TEXT("brace");
	case ESCAssistAction::AutoBrake: return TEXT("auto_brake");
	case ESCAssistAction::EmergencyVent: return TEXT("emergency_vent");
	case ESCAssistAction::EvadeEdge: return TEXT("evade_edge");
	case ESCAssistAction::SpinUpWeapon: return TEXT("spin_up_weapon");
	case ESCAssistAction::Wait: return TEXT("wait");
	}
	return FString();
}

FString SCAssistNames::OpSymbol(ESCCompareOp Op)
{
	switch (Op)
	{
	case ESCCompareOp::Less: return TEXT("<");
	case ESCCompareOp::LessEqual: return TEXT("<=");
	case ESCCompareOp::Greater: return TEXT(">");
	case ESCCompareOp::GreaterEqual: return TEXT(">=");
	case ESCCompareOp::Equal: return TEXT("==");
	case ESCCompareOp::NotEqual: return TEXT("!=");
	}
	return FString();
}

bool SCAssistNames::Compare(float A, ESCCompareOp Op, float B)
{
	switch (Op)
	{
	case ESCCompareOp::Less: return A < B;
	case ESCCompareOp::LessEqual: return A <= B;
	case ESCCompareOp::Greater: return A > B;
	case ESCCompareOp::GreaterEqual: return A >= B;
	case ESCCompareOp::Equal: return FMath::IsNearlyEqual(A, B, 0.001f);
	case ESCCompareOp::NotEqual: return !FMath::IsNearlyEqual(A, B, 0.001f);
	}
	return false;
}

FText SCAssistNames::EventLabel(ESCAssistEvent Event)
{
	switch (Event)
	{
	case ESCAssistEvent::MatchStart: return LOCTEXT("EvMatchStart", "Match starts");
	case ESCAssistEvent::ImpactDetected: return LOCTEXT("EvImpact", "Impact detected");
	case ESCAssistEvent::ProximityToEdge: return LOCTEXT("EvEdge", "Near the edge");
	case ESCAssistEvent::HeatCritical: return LOCTEXT("EvHeat", "Heat critical");
	case ESCAssistEvent::BatteryLow: return LOCTEXT("EvBattery", "Battery low");
	case ESCAssistEvent::EnemyClose: return LOCTEXT("EvEnemy", "Enemy close");
	}
	return FText::GetEmpty();
}

FText SCAssistNames::ActionLabel(ESCAssistAction Action)
{
	switch (Action)
	{
	case ESCAssistAction::Brace: return LOCTEXT("AcBrace", "Brace");
	case ESCAssistAction::AutoBrake: return LOCTEXT("AcBrake", "Auto-brake");
	case ESCAssistAction::EmergencyVent: return LOCTEXT("AcVent", "Emergency vent");
	case ESCAssistAction::EvadeEdge: return LOCTEXT("AcEvade", "Evade edge");
	case ESCAssistAction::SpinUpWeapon: return LOCTEXT("AcSpin", "Spin up weapon");
	case ESCAssistAction::Wait: return LOCTEXT("AcWait", "Wait");
	}
	return FText::GetEmpty();
}

FText SCAssistNames::SensorLabel(ESCAssistSensor Sensor)
{
	switch (Sensor)
	{
	case ESCAssistSensor::ImpactForce: return LOCTEXT("SeImpact", "Impact force");
	case ESCAssistSensor::EdgeDistance: return LOCTEXT("SeEdge", "Edge distance (m)");
	case ESCAssistSensor::Heat: return LOCTEXT("SeHeat", "Heat (%)");
	case ESCAssistSensor::Battery: return LOCTEXT("SeBattery", "Battery (%)");
	case ESCAssistSensor::EnemyDistance: return LOCTEXT("SeEnemy", "Enemy distance (m)");
	case ESCAssistSensor::Speed: return LOCTEXT("SeSpeed", "Speed (m/s)");
	}
	return FText::GetEmpty();
}

FVector2f SCAssistNames::SensorRange(ESCAssistSensor Sensor)
{
	switch (Sensor)
	{
	case ESCAssistSensor::EdgeDistance:
	case ESCAssistSensor::EnemyDistance: return FVector2f(0.f, 20.f);
	case ESCAssistSensor::Speed: return FVector2f(0.f, 15.f);
	default: return FVector2f(0.f, 100.f);
	}
}

float SCAssistNames::SensorStep(ESCAssistSensor Sensor)
{
	switch (Sensor)
	{
	case ESCAssistSensor::EdgeDistance:
	case ESCAssistSensor::EnemyDistance:
	case ESCAssistSensor::Speed: return 0.5f;
	default: return 5.f;
	}
}

// ---------------------------------------------------------------------------
// Structure

FSCAssistStructure FSCAssistCode::Analyze(const FSCAssistProgram& Program)
{
	const TArray<FSCAssistBlock>& Blocks = Program.Blocks;
	const int32 N = Blocks.Num();

	FSCAssistStructure S;
	S.Match.Init(INDEX_NONE, N);
	S.Depth.Init(0, N);
	S.Handler.Init(INDEX_NONE, N);
	S.HandlerEnd.Init(INDEX_NONE, N);

	auto Fail = [&S](int32 Index, const FText& Message)
	{
		FSCAssistError Error;
		Error.BlockIndex = Index;
		Error.Message = Message;
		S.Error = Error;
		return S;
	};

	TArray<int32> Open;
	TSet<ESCAssistEvent> SeenEvents;
	int32 CurrentHandler = INDEX_NONE;

	for (int32 i = 0; i < N; ++i)
	{
		const FSCAssistBlock& B = Blocks[i];
		if (B.Kind == ESCBlockKind::Event)
		{
			if (Open.Num() > 0)
			{
				return Fail(Open.Last(), LOCTEXT("ErrUnclosedBeforeEvent", "This block is never closed. Add an End block before the next event."));
			}
			if (SeenEvents.Contains(B.Event))
			{
				return Fail(i, FText::Format(LOCTEXT("ErrDuplicateEvent", "There is already an \"on {0}\" handler. Put everything for that event in one handler."),
					FText::FromString(SCAssistNames::EventKeyword(B.Event))));
			}
			SeenEvents.Add(B.Event);
			if (CurrentHandler != INDEX_NONE)
			{
				S.HandlerEnd[CurrentHandler] = i;
			}
			CurrentHandler = i;
			S.Handler[i] = i;
			S.Depth[i] = 0;
			continue;
		}

		if (CurrentHandler == INDEX_NONE)
		{
			return Fail(i, LOCTEXT("ErrOutsideHandler", "Every block has to sit inside an event. Start with an event block, like \"on impact_detected\"."));
		}
		S.Handler[i] = CurrentHandler;
		S.Depth[i] = 1 + Open.Num();

		switch (B.Kind)
		{
		case ESCBlockKind::If:
		case ESCBlockKind::Repeat:
			if (Open.Num() >= MaxDepth)
			{
				return Fail(i, FText::Format(LOCTEXT("ErrTooDeep", "Blocks can only nest {0} deep. Try splitting this into simpler steps."), MaxDepth));
			}
			if (B.Kind == ESCBlockKind::Repeat && (B.Count < 1 || B.Count > MaxRepeat))
			{
				return Fail(i, FText::Format(LOCTEXT("ErrRepeatCount", "Repeat can run 1 to {0} times."), MaxRepeat));
			}
			Open.Push(i);
			break;

		case ESCBlockKind::Else:
			if (Open.Num() == 0 || Blocks[Open.Last()].Kind != ESCBlockKind::If)
			{
				return Fail(i, LOCTEXT("ErrElseWithoutIf", "An else needs an if right above it."));
			}
			S.Depth[i] = Open.Num();
			S.Match[Open.Last()] = i;
			Open.Last() = i;
			break;

		case ESCBlockKind::End:
		{
			if (Open.Num() == 0)
			{
				return Fail(i, LOCTEXT("ErrStrayEnd", "This End has nothing to close."));
			}
			const int32 Opener = Open.Pop();
			S.Depth[i] = 1 + Open.Num();
			S.Match[i] = Opener;
			S.Match[Opener] = i;
			break;
		}

		case ESCBlockKind::Action:
			if (B.Action == ESCAssistAction::Wait && (B.Value <= 0.f || B.Value > MaxWaitSeconds))
			{
				return Fail(i, FText::Format(LOCTEXT("ErrWait", "Wait can pause for more than 0 and up to {0} seconds."), FText::AsNumber(MaxWaitSeconds)));
			}
			break;

		default:
			break;
		}
	}

	if (Open.Num() > 0)
	{
		return Fail(Open.Last(), LOCTEXT("ErrUnclosed", "This block is never closed. Add an End block after the blocks inside it."));
	}
	if (CurrentHandler != INDEX_NONE)
	{
		S.HandlerEnd[CurrentHandler] = N;
	}
	return S;
}

int32 FSCAssistCode::FindHandler(const FSCAssistProgram& Program, ESCAssistEvent Event)
{
	return Program.Blocks.IndexOfByPredicate([Event](const FSCAssistBlock& B) { return B.Kind == ESCBlockKind::Event && B.Event == Event; });
}

// ---------------------------------------------------------------------------
// Code generation

FString FSCAssistCode::FormatNumber(float Value)
{
	const float Rounded = FMath::RoundToFloat(Value * 100.f) / 100.f;
	if (FMath::IsNearlyEqual(Rounded, FMath::RoundToFloat(Rounded), 0.001f))
	{
		return FString::Printf(TEXT("%d"), FMath::RoundToInt(Rounded));
	}
	FString Text = FString::Printf(TEXT("%.2f"), Rounded);
	while (Text.EndsWith(TEXT("0")))
	{
		Text.LeftChopInline(1);
	}
	return Text;
}

namespace
{
	FString BlockLine(const FSCAssistBlock& B)
	{
		switch (B.Kind)
		{
		case ESCBlockKind::Event:
			return FString::Printf(TEXT("on %s:"), *SCAssistNames::EventKeyword(B.Event));
		case ESCBlockKind::If:
			return FString::Printf(TEXT("if %s %s %s:"), *SCAssistNames::SensorKeyword(B.Sensor), *SCAssistNames::OpSymbol(B.Op), *FSCAssistCode::FormatNumber(B.Value));
		case ESCBlockKind::Else:
			return TEXT("else:");
		case ESCBlockKind::Repeat:
			return FString::Printf(TEXT("repeat %d:"), B.Count);
		case ESCBlockKind::Action:
			return B.Action == ESCAssistAction::Wait
				? FString::Printf(TEXT("wait(%s)"), *FSCAssistCode::FormatNumber(B.Value))
				: FString::Printf(TEXT("%s()"), *SCAssistNames::ActionKeyword(B.Action));
		default:
			return FString();
		}
	}
}

FSCGeneratedCode FSCAssistCode::Generate(const FSCAssistProgram& Program)
{
	FSCGeneratedCode Out;
	Out.BlockToLine.Init(0, Program.Blocks.Num());

	TArray<FString> Lines;
	// Open containers (the handler's Event, then any If/Else/Repeat) and whether each has a line inside it yet.
	TArray<bool> HasChild;

	auto Indent = [](int32 Level) { return FString::ChrN(Level * 4, TEXT(' ')); };
	// Python needs at least one line in every block; an empty one gets "pass".
	auto CloseTop = [&]()
	{
		if (!HasChild.Last())
		{
			Lines.Add(Indent(HasChild.Num()) + TEXT("pass"));
		}
		HasChild.Pop();
	};

	for (int32 i = 0; i < Program.Blocks.Num(); ++i)
	{
		const FSCAssistBlock& B = Program.Blocks[i];
		switch (B.Kind)
		{
		case ESCBlockKind::Event:
			while (HasChild.Num() > 0)
			{
				CloseTop();
			}
			if (Lines.Num() > 0)
			{
				Lines.Add(FString());
			}
			Lines.Add(BlockLine(B));
			Out.BlockToLine[i] = Lines.Num();
			HasChild.Add(false);
			break;

		case ESCBlockKind::Else:
			if (HasChild.Num() > 1)
			{
				CloseTop();
			}
			Lines.Add(Indent(HasChild.Num()) + BlockLine(B));
			Out.BlockToLine[i] = Lines.Num();
			HasChild.Add(false);
			break;

		case ESCBlockKind::End:
			if (HasChild.Num() > 1)
			{
				CloseTop();
			}
			break;

		default:
			if (HasChild.Num() == 0)
			{
				// Invalid program (block before any event): still show it, flush left.
				Lines.Add(BlockLine(B));
				Out.BlockToLine[i] = Lines.Num();
				break;
			}
			HasChild.Last() = true;
			Lines.Add(Indent(HasChild.Num()) + BlockLine(B));
			Out.BlockToLine[i] = Lines.Num();
			if (B.Kind == ESCBlockKind::If || B.Kind == ESCBlockKind::Repeat)
			{
				HasChild.Add(false);
			}
			break;
		}
	}
	while (HasChild.Num() > 0)
	{
		CloseTop();
	}

	Out.Text = FString::Join(Lines, TEXT("\n"));
	if (!Out.Text.IsEmpty())
	{
		Out.Text += TEXT("\n");
	}
	return Out;
}

// ---------------------------------------------------------------------------
// Parsing

namespace
{
	struct FOpenBlock
	{
		ESCBlockKind Kind = ESCBlockKind::Event;
		int32 Indent = 0;
		/** Indentation of the lines inside; -1 until the first one is read. */
		int32 BodyIndent = -1;
		int32 Line = 0;
	};

	FText List(const TArray<FString>& Words)
	{
		return FText::FromString(FString::Join(Words, TEXT(", ")));
	}

	template <typename EnumType>
	bool LookUp(const FString& Word, int32 Count, FString (*Keyword)(EnumType), EnumType& Out, TArray<FString>& OutAll)
	{
		bool bFound = false;
		for (int32 i = 0; i < Count; ++i)
		{
			const EnumType Value = static_cast<EnumType>(i);
			const FString Name = Keyword(Value);
			OutAll.Add(Name);
			if (!bFound && Name == Word)
			{
				Out = Value;
				bFound = true;
			}
		}
		return bFound;
	}

	bool ParseNumber(const FString& Word, float& Out)
	{
		const FString Trimmed = Word.TrimStartAndEnd();
		return !Trimmed.IsEmpty() && LexTryParseString(Out, *Trimmed);
	}
}

bool FSCAssistCode::Parse(const FString& Text, FSCAssistProgram& OutProgram, FSCAssistError& OutError)
{
	FSCAssistProgram Program;
	TArray<FOpenBlock> Open;
	TSet<ESCAssistEvent> SeenEvents;
	bool bExpectBody = false;

	auto Fail = [&OutError](int32 Line, const FText& Message)
	{
		OutError.Line = Line;
		OutError.BlockIndex = INDEX_NONE;
		OutError.Message = FText::Format(LOCTEXT("LinePrefix", "Line {0}: {1}"), Line, Message);
		return false;
	};

	auto CloseOpen = [&Program](const FOpenBlock& Block)
	{
		if (Block.Kind != ESCBlockKind::Event)
		{
			Program.Blocks.Add(FSCAssistBlock::MakeEnd());
		}
	};

	TArray<FString> Lines;
	Text.ParseIntoArrayLines(Lines, false);

	for (int32 LineIndex = 0; LineIndex < Lines.Num(); ++LineIndex)
	{
		const int32 LineNo = LineIndex + 1;
		FString Line = Lines[LineIndex];

		int32 Hash = INDEX_NONE;
		if (Line.FindChar(TEXT('#'), Hash))
		{
			Line.LeftInline(Hash);
		}
		Line.TrimEndInline();
		if (Line.TrimStart().IsEmpty())
		{
			continue;
		}

		int32 Indent = 0;
		int32 Pos = 0;
		for (; Pos < Line.Len(); ++Pos)
		{
			if (Line[Pos] == TEXT(' '))
			{
				++Indent;
			}
			else if (Line[Pos] == TEXT('\t'))
			{
				Indent = (Indent / 4 + 1) * 4;
			}
			else
			{
				break;
			}
		}
		const FString Stmt = Line.Mid(Pos);
		bool bHandledElse = false;

		if (bExpectBody)
		{
			const FOpenBlock& Parent = Open.Last();
			if (Indent <= Parent.Indent)
			{
				return Fail(LineNo, FText::Format(LOCTEXT("ErrExpectIndent", "the line {0} ends with \":\", so the lines under it need to be indented. Indent this line, or put \"pass\" under line {0}."), Parent.Line));
			}
			Open.Last().BodyIndent = Indent;
			bExpectBody = false;
		}
		else
		{
			// Leaving blocks by un-indenting closes them; "else:" at an if's indentation turns that if's close into an else.
			while (Open.Num() > 0 && Indent < Open.Last().BodyIndent)
			{
				const FOpenBlock Top = Open.Pop();
				if (Top.Kind == ESCBlockKind::If && Indent == Top.Indent && (Stmt == TEXT("else:") || Stmt.StartsWith(TEXT("else "))))
				{
					if (Stmt != TEXT("else:"))
					{
						return Fail(LineNo, LOCTEXT("ErrElseForm", "write else on its own, as \"else:\"."));
					}
					Program.Blocks.Add(FSCAssistBlock::MakeElse());
					FOpenBlock Else;
					Else.Kind = ESCBlockKind::Else;
					Else.Indent = Indent;
					Else.Line = LineNo;
					Open.Push(Else);
					bExpectBody = true;
					bHandledElse = true;
					break;
				}
				CloseOpen(Top);
			}
			if (bHandledElse)
			{
				continue;
			}
			if (Open.Num() == 0 && Indent != 0)
			{
				return Fail(LineNo, LOCTEXT("ErrHandlerIndent", "handlers start at the left edge, with no spaces before \"on\"."));
			}
			if (Open.Num() > 0 && Indent != Open.Last().BodyIndent)
			{
				return Fail(LineNo, LOCTEXT("ErrIndentMismatch", "this line's indentation doesn't line up with the lines above it."));
			}
		}

		if (Stmt == TEXT("pass"))
		{
			continue;
		}

		const bool bOpener = Stmt.EndsWith(TEXT(":"));
		const FString Body = bOpener ? Stmt.LeftChop(1).TrimEnd() : Stmt;

		if (Body.StartsWith(TEXT("on ")) || Body == TEXT("on"))
		{
			if (Open.Num() > 0)
			{
				return Fail(LineNo, LOCTEXT("ErrNestedHandler", "a handler can't go inside another block. Start it at the left edge."));
			}
			if (!bOpener)
			{
				return Fail(LineNo, LOCTEXT("ErrHandlerColon", "a handler line ends with a colon, like \"on heat_critical:\"."));
			}
			ESCAssistEvent Event = ESCAssistEvent::MatchStart;
			TArray<FString> All;
			if (!LookUp(Body.Mid(2).TrimStartAndEnd(), NumEvents, &SCAssistNames::EventKeyword, Event, All))
			{
				return Fail(LineNo, FText::Format(LOCTEXT("ErrUnknownEvent", "I don't know that event. Try one of: {0}."), List(All)));
			}
			if (SeenEvents.Contains(Event))
			{
				return Fail(LineNo, FText::Format(LOCTEXT("ErrDupHandler", "there is already an \"on {0}\" handler above. Put everything for that event in one handler."), FText::FromString(SCAssistNames::EventKeyword(Event))));
			}
			SeenEvents.Add(Event);
			Program.Blocks.Add(FSCAssistBlock::MakeEvent(Event));
			FOpenBlock Handler;
			Handler.Kind = ESCBlockKind::Event;
			Handler.Indent = Indent;
			Handler.Line = LineNo;
			Open.Push(Handler);
			bExpectBody = true;
			continue;
		}

		if (Open.Num() == 0)
		{
			return Fail(LineNo, LOCTEXT("ErrNoHandler", "code has to be inside a handler. Start with a line like \"on impact_detected:\"."));
		}

		auto PushContainer = [&](ESCBlockKind Kind) -> bool
		{
			if (Open.Num() - 1 >= MaxDepth)
			{
				return Fail(LineNo, FText::Format(LOCTEXT("ErrDepth", "blocks can only nest {0} deep."), MaxDepth));
			}
			FOpenBlock Block;
			Block.Kind = Kind;
			Block.Indent = Indent;
			Block.Line = LineNo;
			Open.Push(Block);
			bExpectBody = true;
			return true;
		};

		if (Body.StartsWith(TEXT("if ")))
		{
			if (!bOpener)
			{
				return Fail(LineNo, LOCTEXT("ErrIfColon", "an if line ends with a colon, like \"if heat > 80:\"."));
			}
			const FString Condition = Body.Mid(3);
			int32 OpPos = INDEX_NONE;
			for (int32 c = 0; c < Condition.Len(); ++c)
			{
				const TCHAR Ch = Condition[c];
				if (Ch == TEXT('<') || Ch == TEXT('>') || Ch == TEXT('=') || Ch == TEXT('!'))
				{
					OpPos = c;
					break;
				}
			}
			if (OpPos == INDEX_NONE)
			{
				return Fail(LineNo, LOCTEXT("ErrNoOp", "an if compares a sensor to a number, like \"if heat > 80:\". Use <, <=, >, >=, == or !=."));
			}
			const bool bTwoChar = OpPos + 1 < Condition.Len() && Condition[OpPos + 1] == TEXT('=');
			const FString OpText = Condition.Mid(OpPos, bTwoChar ? 2 : 1);

			ESCCompareOp Op = ESCCompareOp::Greater;
			bool bOpFound = false;
			for (int32 o = 0; o < NumOps; ++o)
			{
				if (SCAssistNames::OpSymbol(static_cast<ESCCompareOp>(o)) == OpText)
				{
					Op = static_cast<ESCCompareOp>(o);
					bOpFound = true;
				}
			}
			if (!bOpFound)
			{
				return Fail(LineNo, FText::Format(LOCTEXT("ErrBadOp", "\"{0}\" isn't a comparison. Use <, <=, >, >=, == or !=."), FText::FromString(OpText)));
			}

			ESCAssistSensor Sensor = ESCAssistSensor::ImpactForce;
			TArray<FString> All;
			const FString SensorWord = Condition.Left(OpPos).TrimStartAndEnd();
			if (!LookUp(SensorWord, NumSensors, &SCAssistNames::SensorKeyword, Sensor, All))
			{
				return Fail(LineNo, FText::Format(LOCTEXT("ErrUnknownSensor", "I don't know the sensor \"{0}\". Try one of: {1}."), FText::FromString(SensorWord), List(All)));
			}
			float Value = 0.f;
			const FString NumberWord = Condition.Mid(OpPos + OpText.Len());
			if (!ParseNumber(NumberWord, Value))
			{
				return Fail(LineNo, FText::Format(LOCTEXT("ErrNumber", "\"{0}\" should be a number."), FText::FromString(NumberWord.TrimStartAndEnd())));
			}
			Program.Blocks.Add(FSCAssistBlock::MakeIf(Sensor, Op, Value));
			if (!PushContainer(ESCBlockKind::If))
			{
				return false;
			}
			continue;
		}

		if (Body.StartsWith(TEXT("repeat ")))
		{
			if (!bOpener)
			{
				return Fail(LineNo, LOCTEXT("ErrRepeatColon", "a repeat line ends with a colon, like \"repeat 3:\"."));
			}
			const FString CountWord = Body.Mid(7).TrimStartAndEnd();
			if (!CountWord.IsNumeric() || CountWord.Contains(TEXT(".")))
			{
				return Fail(LineNo, LOCTEXT("ErrRepeatWhole", "repeat needs a whole number, like \"repeat 3:\"."));
			}
			const int32 Count = FCString::Atoi(*CountWord);
			if (Count < 1 || Count > MaxRepeat)
			{
				return Fail(LineNo, FText::Format(LOCTEXT("ErrRepeatRange", "repeat can run 1 to {0} times."), MaxRepeat));
			}
			Program.Blocks.Add(FSCAssistBlock::MakeRepeat(Count));
			if (!PushContainer(ESCBlockKind::Repeat))
			{
				return false;
			}
			continue;
		}

		if (Body == TEXT("else") || Body.StartsWith(TEXT("else ")))
		{
			return Fail(LineNo, LOCTEXT("ErrElsePlace", "an else needs an if above it, at the same indentation."));
		}

		if (bOpener)
		{
			return Fail(LineNo, FText::Format(LOCTEXT("ErrUnknownOpener", "I don't understand \"{0}\". Lines ending in \":\" start with on, if, else or repeat."), FText::FromString(Stmt)));
		}

		// An action: name() or wait(seconds).
		int32 Paren = INDEX_NONE;
		if (!Body.FindChar(TEXT('('), Paren) || !Body.EndsWith(TEXT(")")))
		{
			return Fail(LineNo, FText::Format(LOCTEXT("ErrUnknownLine", "I don't understand \"{0}\". Actions end with brackets, like \"brace()\"."), FText::FromString(Stmt)));
		}
		const FString Name = Body.Left(Paren).TrimStartAndEnd();
		const FString Argument = Body.Mid(Paren + 1, Body.Len() - Paren - 2).TrimStartAndEnd();

		ESCAssistAction Action = ESCAssistAction::Brace;
		TArray<FString> All;
		if (!LookUp(Name, NumActions, &SCAssistNames::ActionKeyword, Action, All))
		{
			return Fail(LineNo, FText::Format(LOCTEXT("ErrUnknownAction", "I don't know the action \"{0}\". Try one of: {1}."), FText::FromString(Name), List(All)));
		}
		float Seconds = 0.f;
		if (Action == ESCAssistAction::Wait)
		{
			if (!ParseNumber(Argument, Seconds) || Seconds <= 0.f || Seconds > MaxWaitSeconds)
			{
				return Fail(LineNo, FText::Format(LOCTEXT("ErrWaitArg", "wait needs the seconds in the brackets, more than 0 and up to {0}, like \"wait(0.5)\"."), FText::AsNumber(MaxWaitSeconds)));
			}
		}
		else if (!Argument.IsEmpty())
		{
			return Fail(LineNo, FText::Format(LOCTEXT("ErrNoArgs", "{0}() doesn't take anything in its brackets."), FText::FromString(Name)));
		}
		Program.Blocks.Add(FSCAssistBlock::MakeAction(Action, Seconds));
	}

	if (bExpectBody)
	{
		return Fail(Open.Last().Line, LOCTEXT("ErrEmptyBlockAtEnd", "this line ends with \":\" but nothing is under it. Add an indented line, or \"pass\"."));
	}
	while (Open.Num() > 0)
	{
		CloseOpen(Open.Pop());
	}

	const FSCAssistStructure Structure = Analyze(Program);
	if (!Structure.IsValid())
	{
		OutError = Structure.Error.GetValue();
		return false;
	}
	OutProgram = MoveTemp(Program);
	return true;
}

// ---------------------------------------------------------------------------
// Starter programs

FSCAssistProgram FSCAssistCode::MakeEmptyProgram()
{
	return FSCAssistProgram();
}

FSCAssistProgram FSCAssistCode::MakeHawkProgram()
{
	// Adam's own assists: he has been doing this a while.
	FSCAssistProgram P;
	P.Blocks.Add(FSCAssistBlock::MakeEvent(ESCAssistEvent::ImpactDetected));
	P.Blocks.Add(FSCAssistBlock::MakeIf(ESCAssistSensor::ImpactForce, ESCCompareOp::Greater, 30.f));
	P.Blocks.Add(FSCAssistBlock::MakeAction(ESCAssistAction::Brace));
	P.Blocks.Add(FSCAssistBlock::MakeEnd());
	P.Blocks.Add(FSCAssistBlock::MakeEvent(ESCAssistEvent::ProximityToEdge));
	P.Blocks.Add(FSCAssistBlock::MakeAction(ESCAssistAction::AutoBrake));
	P.Blocks.Add(FSCAssistBlock::MakeAction(ESCAssistAction::EvadeEdge));
	P.Blocks.Add(FSCAssistBlock::MakeEvent(ESCAssistEvent::HeatCritical));
	P.Blocks.Add(FSCAssistBlock::MakeIf(ESCAssistSensor::Heat, ESCCompareOp::GreaterEqual, 90.f));
	P.Blocks.Add(FSCAssistBlock::MakeAction(ESCAssistAction::EmergencyVent));
	P.Blocks.Add(FSCAssistBlock::MakeElse());
	P.Blocks.Add(FSCAssistBlock::MakeAction(ESCAssistAction::Wait, 0.5f));
	P.Blocks.Add(FSCAssistBlock::MakeAction(ESCAssistAction::EmergencyVent));
	P.Blocks.Add(FSCAssistBlock::MakeEnd());
	return P;
}

#undef LOCTEXT_NAMESPACE
