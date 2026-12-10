#pragma once

#include "Camera/CameraActor.h"
#include "CoreMinimal.h"
#include "SCBroadcastCamera.generated.h"

class ASCBotPawn;

/** Camera set-ups the director cuts between. */
enum class ESCBroadcastShot : uint8
{
	/** Slow orbit round one bot, for its entrance. */
	Entrance,
	/** High corner shot of the whole ring. */
	Wide,
	/** Low, side-on, following the fight. */
	Tracking,
	/** Low in a corner looking up at the bots. */
	LowCorner,
	/** Straight down from the rig. */
	Overhead,
	/** Slow orbit round the action, for replays and the result. */
	Orbit
};

/**
 * The broadcast package's camera (GDD section 12): entrances, a TV-style director during the
 * fight when the player switches to it, and slow orbits for replays and results. The arena game
 * mode owns it and tells it what to look at; it cuts between shots itself when Auto is on.
 */
UCLASS()
class STEELCIRCUIT_API ASCBroadcastCamera : public ACameraActor
{
	GENERATED_BODY()

public:
	ASCBroadcastCamera();

	virtual void Tick(float DeltaSeconds) override;

	/** The two bots. Focus picks one of them for Entrance shots (0 or 1), or -1 for both. */
	void SetSubjects(ASCBotPawn* InA, ASCBotPawn* InB);
	void SetFocus(int32 InFocus) { Focus = InFocus; }

	/** Cuts to a shot. With bAuto on, the director picks the next shots itself. */
	void Cut(ESCBroadcastShot Shot, bool bInAuto = false);

	/** The ring, so wide shots frame it. */
	void SetArena(const FVector& Center, float HalfExtent);

	ESCBroadcastShot GetShot() const { return Shot; }

	/** Something big happened: the director cuts in closer. */
	void Punch();

private:
	void Frame(float Dt, bool bSnap);
	FVector SubjectPoint() const;
	float SubjectSpread() const;

	TWeakObjectPtr<ASCBotPawn> A;
	TWeakObjectPtr<ASCBotPawn> B;
	int32 Focus = -1;
	FVector ArenaCenter = FVector::ZeroVector;
	float ArenaHalf = 650.f;

	ESCBroadcastShot Shot = ESCBroadcastShot::Wide;
	bool bAuto = false;
	bool bSnap = true;
	float ShotTime = 0.f;
	float NextCut = 5.f;
	/** Which corner or side the current shot is from, so consecutive shots vary. */
	int32 Angle = 0;
	FVector SmoothedLook = FVector::ZeroVector;
};
