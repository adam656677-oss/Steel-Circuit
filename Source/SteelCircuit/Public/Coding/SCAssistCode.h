#pragma once

#include "Coding/SCAssistTypes.h"
#include "CoreMinimal.h"

/** Nesting of a program: where each block's partner is and how deep it sits. */
struct STEELCIRCUIT_API FSCAssistStructure
{
	/** If -> its Else or End; Else -> its End; Repeat -> its End; End -> its opener. INDEX_NONE otherwise. */
	TArray<int32> Match;
	/** Indent depth of each block inside its handler (Event and its body's first level are 0 and 1). */
	TArray<int32> Depth;
	/** For each block, the Event block of its handler (INDEX_NONE before the first Event). */
	TArray<int32> Handler;
	/** For each Event block, one past the last block of its handler. */
	TArray<int32> HandlerEnd;

	/** First problem found, if any. */
	TOptional<FSCAssistError> Error;

	bool IsValid() const { return !Error.IsSet(); }
};

/** The code view: the same program as Python-flavoured text. */
struct STEELCIRCUIT_API FSCGeneratedCode
{
	FString Text;
	/** 1-based line of each block; 0 for End blocks, which have no line of their own. */
	TArray<int32> BlockToLine;
};

/**
 * Turns programs into code and code into programs.
 * Blocks and text describe the same program, so editing either one updates the other.
 */
class STEELCIRCUIT_API FSCAssistCode
{
public:
	static constexpr int32 MaxDepth = 6;
	static constexpr int32 MaxRepeat = 20;
	static constexpr float MaxWaitSeconds = 10.f;

	/** Checks nesting: every If, Else and Repeat closed, Else only after If, every block inside a handler. */
	static FSCAssistStructure Analyze(const FSCAssistProgram& Program);

	static FSCGeneratedCode Generate(const FSCAssistProgram& Program);

	/** Parses code-view text. On failure OutError names the line and says what to fix, in plain words. */
	static bool Parse(const FString& Text, FSCAssistProgram& OutProgram, FSCAssistError& OutError);

	/** Formats a number the way the code view writes it: 40, 2.5, 0.25. */
	static FString FormatNumber(float Value);

	/** Starter programs. */
	static FSCAssistProgram MakeEmptyProgram();
	static FSCAssistProgram MakeHawkProgram();

	/** True if the handler for Event exists. */
	static int32 FindHandler(const FSCAssistProgram& Program, ESCAssistEvent Event);
};
