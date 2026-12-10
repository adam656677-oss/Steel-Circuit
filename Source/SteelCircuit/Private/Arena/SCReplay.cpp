#include "Arena/SCReplay.h"

FSCBotPose FSCBotPose::Lerp(const FSCBotPose& A, const FSCBotPose& B, float Alpha)
{
	FSCBotPose Out;
	Out.Actor.Blend(A.Actor, B.Actor, Alpha);
	Out.Body = FMath::Lerp(A.Body, B.Body, Alpha);
	Out.WeaponA = FMath::Lerp(A.WeaponA, B.WeaponA, Alpha);
	Out.WeaponB = FMath::Lerp(A.WeaponB, B.WeaponB, Alpha);
	// Wheels and spinning weapons wrap at 360: take the short way round.
	Out.WheelRoll = A.WheelRoll + FMath::FindDeltaAngleDegrees(A.WheelRoll, B.WheelRoll) * Alpha;
	return Out;
}

void FSCReplayBuffer::Record(float Time, const FSCBotPose& Bot0, const FSCBotPose& Bot1)
{
	if (Frames.Num() && Time < Frames.Last().Time)
	{
		return;
	}
	FSCReplayFrame& Frame = Frames.AddDefaulted_GetRef();
	Frame.Time = Time;
	Frame.Bots[0] = Bot0;
	Frame.Bots[1] = Bot1;

	int32 Drop = 0;
	while (Drop < Frames.Num() - 1 && Frames[Drop].Time < Time - Seconds)
	{
		++Drop;
	}
	if (Drop > 0)
	{
		Frames.RemoveAt(0, Drop);
	}
}

FSCReplayFrame FSCReplayBuffer::Sample(float Time) const
{
	if (Frames.Num() == 0)
	{
		return FSCReplayFrame();
	}
	if (Time <= Frames[0].Time)
	{
		return Frames[0];
	}
	if (Time >= Frames.Last().Time)
	{
		return Frames.Last();
	}
	// Frames are in time order: binary search for the pair around Time.
	int32 Lo = 0;
	int32 Hi = Frames.Num() - 1;
	while (Hi - Lo > 1)
	{
		const int32 Mid = (Lo + Hi) / 2;
		(Frames[Mid].Time <= Time ? Lo : Hi) = Mid;
	}
	const FSCReplayFrame& A = Frames[Lo];
	const FSCReplayFrame& B = Frames[Hi];
	const float Span = B.Time - A.Time;
	const float Alpha = Span > 0.f ? (Time - A.Time) / Span : 0.f;
	FSCReplayFrame Out;
	Out.Time = Time;
	for (int32 i = 0; i < 2; ++i)
	{
		Out.Bots[i] = FSCBotPose::Lerp(A.Bots[i], B.Bots[i], Alpha);
	}
	return Out;
}
