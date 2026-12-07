#include "ErlingReferee.h"
#include "Football.h"
#include "ErlingTuning.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

UErlingReferee::UErlingReferee()
{
	PrimaryComponentTick.bCanEverTick = false;
}
AFootballMode* UErlingReferee::Mode() const
{
	return CastChecked<AFootballMode>(GetOwner());
}
void UErlingReferee::StartShot(AFootballPlayer* Shooter)
{
	LastShooter = Shooter;
	LastShot = GetWorld()->GetTimeSeconds();
	ShotInFlight = true;
	bDemoShotJudged = false;
}
bool UErlingReferee::CrossedIntoGoal(const FVector& From, const FVector& To) const
{
	if (FMath::Abs(To.X) <= ErlingPitch::GoalPlaneX || FMath::Abs(From.X) > ErlingPitch::GoalPlaneX)
		return false;
	FVector Crossing = To;
	if (!FMath::IsNearlyEqual(To.X, From.X))
		Crossing = FMath::Lerp(From, To, (ErlingPitch::GoalPlaneFor(To.X) - From.X) / (To.X - From.X));
	return FMath::Abs(Crossing.Y) < ErlingPitch::ScoringHalfWidth && Crossing.Z < ErlingPitch::ScoringMaxZ && Crossing.Z > 0;
}
bool UErlingReferee::IsOffTarget(const FVector& Position) const
{
	return FMath::Abs(Position.X) > ErlingPitch::GoalPlaneX ||
	       (FMath::Abs(Position.X) > ErlingPitch::MissCheckX &&
	           (FMath::Abs(Position.Y) > ErlingPitch::ScoringHalfWidth || Position.Z > ErlingPitch::ScoringMaxZ)) ||
	       FMath::Abs(Position.Y) > ErlingPitch::TouchlineY;
}
void UErlingReferee::WatchDemoShot(AFootballPlayer* Runner)
{
	const FVector P = Mode()->Ball->GetComponentLocation();
	const FVector OldBall = PreviousBall;
	PreviousBall = P;
	if (!Runner || !ShotInFlight || bDemoShotJudged)
		return;
	const bool Goal = CrossedIntoGoal(OldBall, P);
	if (!Goal && !IsOffTarget(P))
		return;
	bDemoShotJudged = true;
	// Shorter than in a match, so the reaction is over before the next demo shot.
	Runner->React(Goal ? AFootballPlayer::EFaceReaction::Goal : AFootballPlayer::EFaceReaction::Miss, 2.5f);
}
void UErlingReferee::HideMiss()
{
	if (BallHidden)
		return;
	if (auto PC = Cast<AFootballController>(GetWorld()->GetFirstPlayerController()))
	{
		PC->PlayEffect(TEXT("fail"));
		if (PC->Avatar)
			PC->Avatar->React(AFootballPlayer::EFaceReaction::Miss, 2.5f);
	}
	BallHidden = true;
	Mode()->Ball->SetLinearDamping(1.2f);
	ResetAt = GetWorld()->GetTimeSeconds() + 1.2f;
}
void UErlingReferee::Update(AFootballController* PC)
{
	AFootballMode* M = Mode();
	auto P = M->Ball->GetComponentLocation();
	const FVector OldBall = PreviousBall;
	PreviousBall = P;
	float T = GetWorld()->GetTimeSeconds();
	if (ResetAt > 0 && T >= ResetAt)
	{
		M->ResetBall();
		return;
	}
	if (!Scored && CrossedIntoGoal(OldBall, P))
	{
		Goals++;
		PC->OnGoal(LastShooter.Get());
		if (PC->Avatar)
			PC->Avatar->React(AFootballPlayer::EFaceReaction::Goal, 5.f);
		PC->PlayEffect(TEXT("goal"), 1.5f);
		Scored = true;
		ResetAt = T + 1.5f;
		PC->Toast = PC->Localize(TEXT("GOAL!  +1"), TEXT("GOL!  +1"));
		PC->ToastUntil = T + 2;
	}
	if (!Scored && ShotInFlight && !BallHidden && IsOffTarget(P))
		HideMiss();
	if (P.Z < -200)
		M->ResetBall();
}
