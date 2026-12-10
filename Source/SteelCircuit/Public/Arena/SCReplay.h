#pragma once

#include "CoreMinimal.h"

/** Everything needed to redraw one bot for a replay frame. */
struct STEELCIRCUIT_API FSCBotPose
{
	FTransform Actor = FTransform::Identity;
	FRotator Body = FRotator::ZeroRotator;
	FRotator WeaponA = FRotator::ZeroRotator;
	FRotator WeaponB = FRotator::ZeroRotator;
	float WheelRoll = 0.f;

	static FSCBotPose Lerp(const FSCBotPose& A, const FSCBotPose& B, float Alpha);
};

struct STEELCIRCUIT_API FSCReplayFrame
{
	float Time = 0.f;
	FSCBotPose Bots[2];
};

/**
 * The last few seconds of a fight, recorded every frame, for the automatic slow-motion replay
 * after a knockout or ring-out (GDD section 12, broadcast package). A ring buffer: old frames
 * fall off the front. Pure, so it is unit-tested.
 */
class STEELCIRCUIT_API FSCReplayBuffer
{
public:
	explicit FSCReplayBuffer(float InSeconds = 6.f) : Seconds(InSeconds) {}

	void Reset() { Frames.Reset(); }

	/** Adds a frame; drops frames older than the buffer length. Times must not go backwards. */
	void Record(float Time, const FSCBotPose& Bot0, const FSCBotPose& Bot1);

	bool IsEmpty() const { return Frames.Num() == 0; }
	float GetStartTime() const { return Frames.Num() ? Frames[0].Time : 0.f; }
	float GetEndTime() const { return Frames.Num() ? Frames.Last().Time : 0.f; }
	float GetDuration() const { return GetEndTime() - GetStartTime(); }
	int32 Num() const { return Frames.Num(); }

	/** Interpolated frame at Time, clamped to the recorded range. */
	FSCReplayFrame Sample(float Time) const;

private:
	float Seconds;
	TArray<FSCReplayFrame> Frames;
};
