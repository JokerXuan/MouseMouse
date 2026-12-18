#include "Rat/MouseRatCharacter.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Items/Tools/MouseDeflectableFlight.h"
#include "Items/Tools/MousePackedPropShell.h"
#include "MouseMouseCharacter.h"
#include "Navigation/PathFollowingComponent.h"
#include "Rat/MouseRatAIController.h"
#include "Rat/RatDefinition.h"
#include "TimerManager.h"

bool AMouseRatCharacter::IsVolleyRat() const
{
	return RatDefinition && RatDefinition->Volley.bEnabled;
}

bool AMouseRatCharacter::TryVolleyFlight(AActor& FlyingActor, const FVector& IncomingVelocity, const FHitResult& Hit,
	FMouseVolleyResult& OutResult)
{
	if (!IsVolleyRat() || !HasAuthority() || Health <= 0.0f || IsActorBeingDestroyed() ||
		bCaptureInProgress || !Hit.bBlockingHit || &FlyingActor == this || IncomingVelocity.ContainsNaN())
	{
		return false;
	}

	const FRatVolleySettings& Settings = RatDefinition->Volley;
	const FVector Origin = FlyingActor.GetActorLocation();
	const FVector Normal = Hit.ImpactNormal.GetSafeNormal();
	FVector Direction = IncomingVelocity.GetSafeNormal().MirrorByVector(Normal);
	if (Direction.IsNearlyZero() || FVector::DotProduct(Direction, Normal) < 0.15)
	{
		Direction = Normal.IsNearlyZero() ? GetActorForwardVector() : Normal;
	}

	const double Speed = FMath::Max(IncomingVelocity.Size(), double(Settings.MinimumReturnSpeed));
	const AActor* Source = FlyingActor.GetInstigator();
	AMouseMouseCharacter* ChosenTarget = nullptr;
	double TotalWeight = 0.0;
	FCollisionQueryParams Sight(SCENE_QUERY_STAT(VolleyTarget), false, this);
	Sight.AddIgnoredActor(&FlyingActor);
	for (TActorIterator<AMouseMouseCharacter> It(GetWorld()); It; ++It)
	{
		AMouseMouseCharacter* Player = *It;
		if (!Player->CanReceiveVolleyEffect())
		{
			continue;
		}
		const FVector Offset = Player->GetActorLocation() - Origin;
		const double Distance = Offset.Size();
		const FVector Aim = Offset.GetSafeNormal();
		FHitResult Obstruction;
		if (Distance < 30.0 || Distance > Settings.TargetRange || FVector::DotProduct(Aim, Normal) < -0.12 ||
			(GetWorld()->LineTraceSingleByChannel(Obstruction, Origin, Player->GetActorLocation(), ECC_Visibility, Sight) &&
				Obstruction.GetActor() != Player))
		{
			continue;
		}
		const double Weight = Player == Source ? 1.0 : Settings.TeammateWeight;
		TotalWeight += Weight;
		if (FMath::FRandRange(0.0, TotalWeight) < Weight)
		{
			ChosenTarget = Player;
			Direction = Aim;
		}
	}

	OutResult.Defender = this;
	OutResult.Target = ChosenTarget;
	OutResult.Velocity = Direction * Speed;
	ShowVolleyCue(Direction);
	return true;
}

void AMouseRatCharacter::ShowVolleyCue_Implementation(FVector_NetQuantizeNormal Direction)
{
	VolleyBadge->SetRelativeScale3D(FVector(0.64, 0.39, 0.35));
	VolleyBadge->SetRelativeLocation(GetActorQuat().UnrotateVector(FVector(Direction)) * 28.0 + FVector(0, 0, 73));
	BP_OnVolley(Direction);
	GetWorldTimerManager().SetTimer(VolleyCueTimer, this, &ThisClass::ResetVolleyBadge, 0.26f, false);
}

void AMouseRatCharacter::ResetVolleyBadge()
{
	VolleyBadge->SetVisibility(IsVolleyRat());
	VolleyBadge->SetRelativeScale3D(bVolleyPreparing ? FVector(0.35, 0.34, 0.34) : FVector(0.50, 0.34, 0.22));
	VolleyBadge->SetRelativeLocation(bVolleyPreparing ? FVector(23, 0, 47) : FVector(17, 0, 57));
}

void AMouseRatCharacter::SetVolleyPreparing(bool bPreparing)
{
	if (bVolleyPreparing != bPreparing)
	{
		bVolleyPreparing = bPreparing;
		ResetVolleyBadge();
		ForceNetUpdate();
	}
}

void AMouseRatAIController::CancelActiveVolley()
{
	if (FoodBehaviorState == ERatFoodBehaviorState::ApproachingBubble || FoodBehaviorState == ERatFoodBehaviorState::PreparingVolley)
	{
		StopMovement();
		if (AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(GetPawn()))
		{
			Rat->SetVolleyPreparing(false);
		}
		StartWandering();
	}
	VolleyBubble.Reset();
	NextVolleyMove = 0.0;
}

bool AMouseRatAIController::UpdateVolleyBehavior(AMouseRatCharacter& Rat)
{
	const FRatVolleySettings& Settings = Rat.GetRatDefinition()->Volley;
	const FVector Origin = Rat.GetActorLocation();
	if (IsValid(CurrentThreat) && FVector::DistSquared2D(Origin, CurrentThreat->GetActorLocation()) <
		FMath::Square(Settings.PressureRadius))
	{
		CancelActiveVolley();
		return false;
	}

	const double Now = GetWorldTimeSeconds();
	if (!VolleyBubble.IsValid() || !VolleyBubble->IsFreeForVolley())
	{
		CancelActiveVolley();
		if (Now < NextVolleySearch)
		{
			return false;
		}
		NextVolleySearch = Now + 0.5;
		double BestDistance = FMath::Square(Settings.ActiveSearchRadius);
		for (TActorIterator<AMousePackedPropShell> It(GetWorld()); It; ++It)
		{
			AMousePackedPropShell* Shell = *It;
			const FVector Goal = Shell->GetActorLocation();
			const double Distance = FVector::DistSquared(Origin, Goal);
			FCollisionQueryParams Sight(SCENE_QUERY_STAT(VolleyBubbleSight), false, &Rat);
			Sight.AddIgnoredActor(Shell);
			Sight.AddIgnoredActor(Shell->GetPayload());
			if (Distance < BestDistance && Shell->IsFreeForVolley() &&
				!GetWorld()->LineTraceTestByChannel(Origin, Goal, ECC_Visibility, Sight))
			{
				BestDistance = Distance;
				VolleyBubble = Shell;
			}
		}
	}
	AMousePackedPropShell* Shell = VolleyBubble.Get();
	if (!Shell)
	{
		return false;
	}

	const FVector Goal = Shell->GetActorLocation();
	const FVector Offset = Goal - Origin;
	if (Offset.SizeSquared() > FMath::Square(Settings.ActiveSearchRadius))
	{
		CancelActiveVolley();
		return false;
	}
	FCollisionQueryParams Sight(SCENE_QUERY_STAT(VolleyBubbleContact), false, &Rat);
	Sight.AddIgnoredActor(Shell);
	Sight.AddIgnoredActor(Shell->GetPayload());
	if (Offset.SizeSquared() <= FMath::Square(105.0) && !GetWorld()->LineTraceTestByChannel(Origin, Goal, ECC_Visibility, Sight))
	{
		if (FoodBehaviorState != ERatFoodBehaviorState::PreparingVolley)
		{
			StopMovement();
			Rat.SetActorRotation(Offset.GetSafeNormal2D().Rotation());
			SetFoodBehaviorState(ERatFoodBehaviorState::PreparingVolley);
			Rat.SetVolleyPreparing(true);
			VolleyReadyTime = Now + 0.22;
		}
		else if (Now >= VolleyReadyTime)
		{
			Rat.SetVolleyPreparing(false);
			Shell->VolleyFrom(Rat);
			CancelActiveVolley();
			NextVolleySearch = Now + 1.1;
		}
		return true;
	}

	Rat.SetVolleyPreparing(false);
	SetFoodBehaviorState(ERatFoodBehaviorState::ApproachingBubble);
	if (Now >= NextVolleyMove)
	{
		NextVolleyMove = Now + 0.45;
		if (MoveToLocation(Goal, 55.0f, false, true, true, true, nullptr, false) == EPathFollowingRequestResult::Failed)
		{
			CancelActiveVolley();
			NextVolleySearch = Now + 0.65;
			return false;
		}
	}
	return true;
}
