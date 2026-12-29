#include "Rat/MouseRatAIController.h"

#include "Capture/MouseDeployableCaptureTool.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Items/Food/MouseFoodActor.h"
#include "Kismet/GameplayStatics.h"
#include "MouseMouse.h"
#include "MouseMouseCharacter.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "Rat/MouseRatCharacter.h"
#include "Rat/MouseRatNest.h"
#include "Rat/RatDefinition.h"
#include "TimerManager.h"


AMouseRatAIController::AMouseRatAIController()
{
	PrimaryActorTick.bCanEverTick = false;
}


void AMouseRatAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	if (HasAuthority() && IsValid(Cast<AMouseRatCharacter>(InPawn)))
	{
		NextToolSearchTime = 0.0f;
		ResetBehavior();
		GetWorldTimerManager().SetTimer(
			FoodBehaviorTimerHandle, this, &AMouseRatAIController::UpdateFoodBehavior,
			BehaviorUpdateInterval, true);
	}
}

void AMouseRatAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(FoodBehaviorTimerHandle);
	ResetBehavior();
	if (AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(GetPawn()))
	{
		Rat->DropCarriedTool();
	}
	Super::OnUnPossess();
}

void AMouseRatAIController::ResetBehavior()
{
	CancelToolTheft();
	CancelActiveVolley();
	bHasToolEscapeGoal = false;
	NextEscapeRetryTime = 0.0f;
	FoodBehaviorState = ERatFoodBehaviorState::SeekingFood;
	CurrentFoodTarget = nullptr;
	CurrentHomeMoveTarget = nullptr;
	CurrentThreat = nullptr;
	PlannedHomeSecondLeg.Reset();
	bHasCurrentFleePoint = false;
	bWanderMoveActive = false;
	NextFoodSearchTime = 0.0f;
	NextFoodMoveRetryTime = 0.0f;
	NextWanderMoveTime = 0.0f;
	NextHomeNestSearchTime = 0.0f;
	NextHomeMoveRetryTime = 0.0f;
	NextHomeSafetyCheckTime = 0.0f;
	ThreatSafeStartTime = -1.0f;
	NoticeUpdatesLeft = 0;
	NextFleeMoveRetryTime = 0.0f;
	NextFleeThreatRedirectTime = 0.0f;
	bHasLoggedMissingHome = false;
	bHasLoggedFoodMoveFailure = false;
	bHasLoggedHomeMoveFailure = false;
	bHasLoggedFleeMoveFailure = false;
}

float AMouseRatAIController::GetWorldTimeSeconds() const
{
	return GetWorld()->GetTimeSeconds();
}

bool AMouseRatAIController::HasThreatLineOfSight(
	const FVector& EyeLocation, const AMouseMouseCharacter& Player) const
{
	// Inspect every static/dynamic object along the ray. Ignoring small props
	// still lets us see a wall further along the same trace.
	FCollisionObjectQueryParams ObjectTypes;
	ObjectTypes.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectTypes.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RatThreatSight), false, GetPawn());
	Params.AddIgnoredActor(&Player);

	TArray<FHitResult> Hits;
	GetWorld()->LineTraceMultiByObjectType(Hits, EyeLocation, Player.GetActorLocation(), ObjectTypes, Params);
	for (const FHitResult& Hit : Hits)
	{
		const UPrimitiveComponent* Component = Hit.GetComponent();
		if (Component && Component->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Block &&
			!Component->IsSimulatingPhysics(Hit.BoneName) && Component->Bounds.BoxExtent.Z >= 25.0f)
		{
			return false;
		}
	}

	return true;
}

bool AMouseRatAIController::UpdateThreatDetection(AMouseRatCharacter* Rat)
{
	const FVector RatLocation = Rat->GetActorLocation();
	const float DetectRadius = Rat->GetThreatDetectionRadius();
	const float LoseRadius = FMath::Max(Rat->GetLoseThreatRadius(), DetectRadius + 1.0f);
	AMouseMouseCharacter* ClosestThreat = nullptr;
	double ClosestDistanceSquared = TNumericLimits<double>::Max();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Controller = It->Get();
		AMouseMouseCharacter* Player = Controller ? Cast<AMouseMouseCharacter>(Controller->GetPawn()) : nullptr;
		if (!IsValid(Player))
		{
			continue;
		}

		const float Radius = Player == CurrentThreat ? LoseRadius : DetectRadius;
		const double DistanceSquared = FVector::DistSquared(RatLocation, Player->GetActorLocation());
		if (DistanceSquared <= FMath::Square(Radius) && DistanceSquared < ClosestDistanceSquared &&
			HasThreatLineOfSight(RatLocation, *Player))
		{
			ClosestThreat = Player;
			ClosestDistanceSquared = DistanceSquared;
		}
	}

	if (ClosestThreat)
	{
		if (CurrentThreat != ClosestThreat)
		{
			UE_LOG(LogMouseMouse, Verbose, TEXT("Rat '%s' sees threat '%s'."),
				*GetNameSafe(Rat), *GetNameSafe(ClosestThreat));
		}

		CurrentThreat = ClosestThreat;
		ThreatSafeStartTime = -1.0f;
		return true;
	}

	if (FoodBehaviorState != ERatFoodBehaviorState::Fleeing)
	{
		return false;
	}

	const float Now = GetWorldTimeSeconds();
	if (ThreatSafeStartTime < 0.0f)
	{
		ThreatSafeStartTime = Now;
	}

	if (Now - ThreatSafeStartTime < Rat->GetSafeTimeBeforeResume())
	{
		return true;
	}

	UE_LOG(LogMouseMouse, Verbose, TEXT("Rat '%s' remained out of sight or range long enough to resume."),
		*GetNameSafe(Rat));
	CurrentThreat = nullptr;
	ThreatSafeStartTime = -1.0f;
	return false;
}

void AMouseRatAIController::SetFoodBehaviorState(ERatFoodBehaviorState NewState)
{
	if (FoodBehaviorState != NewState)
	{
		UE_LOG(LogMouseMouse, Verbose, TEXT("Rat '%s': %s -> %s."),
			*GetNameSafe(GetPawn()), *UEnum::GetValueAsString(FoodBehaviorState), *UEnum::GetValueAsString(NewState));
		FoodBehaviorState = NewState;
	}
}

AMouseFoodActor*
AMouseRatAIController::FindClosestAvailableFood() const
{
	const AMouseRatCharacter* ControlledPawn = Cast<AMouseRatCharacter>(GetPawn());

	if (!ControlledPawn)
	{
		return nullptr;
	}

	UWorld* World = GetWorld();

	if (!World)
	{
		return nullptr;
	}

	TArray<AActor*> FoodActors;

	// TODO: Replace this global scan with a spatial registry when rat/food counts grow.
	UGameplayStatics::GetAllActorsOfClass(
		World,
		AMouseFoodActor::StaticClass(),
		FoodActors
	);

	AMouseFoodActor* ClosestFood = nullptr;

	float ClosestDistanceSquared = ControlledPawn->FoodSearchRadius > 0.0f
		? FMath::Square(ControlledPawn->FoodSearchRadius) : TNumericLimits<float>::Max();

	for (AActor* Actor : FoodActors)
	{
		AMouseFoodActor* Food =
			Cast<AMouseFoodActor>(Actor);

		if (!Food ||
			!Food->IsAvailableForRat())
		{
			continue;
		}

		const float DistanceSquared =
			FVector::DistSquared(
				ControlledPawn->GetActorLocation(),
				Food->GetActorLocation()
			);

		if (DistanceSquared <
			ClosestDistanceSquared)
		{
			ClosestDistanceSquared =
				DistanceSquared;

			ClosestFood = Food;
		}
	}

	return ClosestFood;
}


AMouseRatNest*
AMouseRatAIController::FindClosestRatNest() const
{
	const APawn* ControlledPawn = GetPawn();

	if (!ControlledPawn)
	{
		return nullptr;
	}

	UWorld* World = GetWorld();

	if (!World)
	{
		return nullptr;
	}

	TArray<AActor*> NestActors;

	// TODO: Replace this global scan with a spatial registry when rat/nest counts grow.
	UGameplayStatics::GetAllActorsOfClass(
		World,
		AMouseRatNest::StaticClass(),
		NestActors
	);

	AMouseRatNest* ClosestNest = nullptr;

	float ClosestDistanceSquared =
		TNumericLimits<float>::Max();

	for (AActor* Actor : NestActors)
	{
		AMouseRatNest* Nest =
			Cast<AMouseRatNest>(Actor);

		if (!IsValid(Nest) || !Nest->AllowsAutomaticAssignment())
		{
			continue;
		}

		const float DistanceSquared =
			FVector::DistSquared(
				ControlledPawn->GetActorLocation(),
				Nest->GetDepositLocation()
			);

		if (DistanceSquared <
			ClosestDistanceSquared)
		{
			ClosestDistanceSquared =
				DistanceSquared;

			ClosestNest = Nest;
		}
	}

	return ClosestNest;
}


AMouseRatNest* AMouseRatAIController::ResolveHomeNest(
	AMouseRatCharacter* Rat
)
{
	if (!IsValid(Rat))
	{
		return nullptr;
	}

	AMouseRatNest* ExistingHomeNest =
		Rat->GetHomeNest();

	if (IsValid(ExistingHomeNest))
	{
		bHasLoggedMissingHome = false;

		return ExistingHomeNest;
	}

	if (ExistingHomeNest)
	{
		Rat->SetHomeNest(nullptr);
	}

	const float CurrentTime = GetWorldTimeSeconds();

	if (CurrentTime < NextHomeNestSearchTime)
	{
		return nullptr;
	}

	AMouseRatNest* ClosestNest = FindClosestRatNest();

	if (!IsValid(ClosestNest))
	{
		NextHomeNestSearchTime =
			CurrentTime + HomeNestSearchRetryInterval;

		if (IsValid(Rat->GetCarriedFood()) && !bHasLoggedMissingHome)
		{
			UE_LOG(
				LogMouseMouse,
				Warning,
				TEXT("Rat '%s' could not find a home nest; it will keep its food and retry."),
				*GetNameSafe(Rat)
			);

			bHasLoggedMissingHome = true;
		}

		return nullptr;
	}

	Rat->SetHomeNest(ClosestNest);

	NextHomeNestSearchTime = 0.0f;
	NextHomeMoveRetryTime = 0.0f;
	bHasLoggedMissingHome = false;

	UE_LOG(
		LogMouseMouse,
		Log,
		TEXT("Rat '%s' assigned nearest home nest '%s'."),
		*GetNameSafe(Rat),
		*GetNameSafe(ClosestNest)
	);

	return ClosestNest;
}


bool AMouseRatAIController::RequestMoveToFood(
	AMouseFoodActor* Food
)
{
	if (!IsValid(Food))
	{
		return false;
	}

	// Keep navigation's 2D reach test conservative. Adding overlap radii can
	// report arrival before the 3D capsule-to-food gameplay reach is valid.
	const EPathFollowingRequestResult::Type MoveResult =
		MoveToActor(
			Food,
			AMouseRatCharacter::PickupReach,
			false,
			true,
			true
		);

	if (MoveResult == EPathFollowingRequestResult::Failed)
	{
		if (!bHasLoggedFoodMoveFailure)
		{
			UE_LOG(
				LogMouseMouse,
				Warning,
				TEXT("Rat '%s' failed to move to food '%s'."),
				*GetNameSafe(GetPawn()),
				*GetNameSafe(Food)
			);

			bHasLoggedFoodMoveFailure = true;
		}

		return false;
	}

	bHasLoggedFoodMoveFailure = false;

	return true;
}


bool AMouseRatAIController::SetFoodTarget(
	AMouseFoodActor* NewTarget
)
{
	CurrentFoodTarget = NewTarget;

	if (!IsValid(CurrentFoodTarget) ||
		!CurrentFoodTarget->IsAvailableForRat())
	{
		CurrentFoodTarget = nullptr;
		return false;
	}

	if (!RequestMoveToFood(CurrentFoodTarget))
	{
		CurrentFoodTarget = nullptr;
		return false;
	}

	UE_LOG(
		LogMouseMouse,
		Log,
		TEXT("Rat '%s' selected food '%s'."),
		*GetNameSafe(GetPawn()),
		*GetNameSafe(CurrentFoodTarget)
	);

	NextFoodMoveRetryTime =
		GetWorldTimeSeconds() + MoveRetryInterval;

	return true;
}


void AMouseRatAIController::EnterFleeing()
{
	CurrentFoodTarget = nullptr;
	CurrentHomeMoveTarget = nullptr;
	PlannedHomeSecondLeg.Reset();
	bWanderMoveActive = false;
	CurrentFleePoint = FVector::ZeroVector;
	bHasCurrentFleePoint = false;
	NextFleeMoveRetryTime = 0.0f;
	NextFleeThreatRedirectTime = 0.0f;

	StopMovement();

	SetFoodBehaviorState(
		ERatFoodBehaviorState::Fleeing
	);

	UE_LOG(
		LogMouseMouse,
		Log,
		TEXT("Rat '%s' entered Fleeing."),
		*GetNameSafe(GetPawn())
	);
}


FNavPathSharedPtr AMouseRatAIController::FindFleePath(const AMouseRatCharacter& Rat, FVector& OutFleePoint) const
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const FVector Start = Rat.GetNavAgentLocation();
	const ANavigationData* NavData = Nav ? Nav->GetNavDataForProps(Rat.GetNavAgentPropertiesRef(), Start) : nullptr;
	if (!NavData || !IsValid(CurrentThreat) || Rat.GetFleeDistance() <= 0.0f)
	{
		return nullptr;
	}

	const FVector ThreatLocation = CurrentThreat->GetActorLocation();
	FVector Away = (Start - ThreatLocation).GetSafeNormal2D();
	if (Away.IsNearlyZero())
	{
		Away = Rat.GetActorForwardVector().GetSafeNormal2D();
	}
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Away);
	const FVector Directions[] = {Away, (Away + Side).GetSafeNormal2D(), (Away - Side).GetSafeNormal2D()};

	FNavPathSharedPtr BestPath;
	double BestDistanceSquared = FVector::DistSquared2D(Start, ThreatLocation);
	for (const FVector& Direction : Directions)
	{
		FNavLocation Goal;
		if (!Nav->ProjectPointToNavigation(Start + Direction * Rat.GetFleeDistance(), Goal,
			FVector(FleeProjectionExtentXY, FleeProjectionExtentXY, FleeProjectionExtentZ), NavData) ||
			FVector::DistSquared2D(Start, Goal.Location) <= FMath::Square(FleePointReachedDistance))
		{
			continue;
		}

		const double ThreatDistanceSquared = FVector::DistSquared2D(Goal.Location, ThreatLocation);
		if (ThreatDistanceSquared <= BestDistanceSquared)
		{
			continue;
		}

		FNavPathSharedPtr Path = FindCompletePath(Start, Goal.Location);
		if (Path && Path->GetPathPoints().Num() > 1)
		{
			const FVector FirstDirection = (Path->GetPathPoints()[1].Location - Start).GetSafeNormal2D();
			if (FVector::DotProduct(FirstDirection, Away) >= -0.1)
			{
				BestPath = MoveTemp(Path);
				OutFleePoint = Goal.Location;
				BestDistanceSquared = ThreatDistanceSquared;
			}
		}
	}
	return BestPath;
}

bool AMouseRatAIController::DoesCurrentFleePointLeadAwayFromThreat(
	const AMouseRatCharacter* Rat
) const
{
	if (!IsValid(Rat) ||
		!IsValid(CurrentThreat) ||
		!bHasCurrentFleePoint)
	{
		return false;
	}

	FVector AwayDirection =
		Rat->GetActorLocation() -
		CurrentThreat->GetActorLocation();
	AwayDirection.Z = 0.0f;
	AwayDirection = AwayDirection.GetSafeNormal();

	if (AwayDirection.IsNearlyZero())
	{
		AwayDirection = Rat->GetActorForwardVector().GetSafeNormal2D();
	}

	const FVector FleePointDirection =
		(CurrentFleePoint - Rat->GetActorLocation()).GetSafeNormal2D();

	if (AwayDirection.IsNearlyZero() ||
		FleePointDirection.IsNearlyZero())
	{
		return false;
	}

	return FVector::DotProduct(
		AwayDirection,
		FleePointDirection
	) > FleePointAwayDotThreshold;
}


bool AMouseRatAIController::SelectAndMoveToFleePoint(AMouseRatCharacter* Rat)
{
	FVector Goal;
	const FNavPathSharedPtr Path = FindFleePath(*Rat, Goal);
	if (!Path || !RequestCheckedMove(Goal, FleePointAcceptanceRadius, Path))
	{
		// An old route pointing back toward the visible threat should no
		// longer drive movement, even when every new candidate fails.
		if (bHasCurrentFleePoint && !DoesCurrentFleePointLeadAwayFromThreat(Rat))
		{
			StopMovement();
			bHasCurrentFleePoint = false;
		}
		if (!bHasLoggedFleeMoveFailure)
		{
			UE_LOG(LogMouseMouse, Verbose, TEXT("Rat '%s' has no reachable flee destination."),
				*GetNameSafe(Rat));
			bHasLoggedFleeMoveFailure = true;
		}
		return false;
	}

	CurrentFleePoint = Goal;
	bHasCurrentFleePoint = true;
	bHasLoggedFleeMoveFailure = false;
	UE_LOG(LogMouseMouse, Verbose, TEXT("Rat '%s' flees toward %s."), *GetNameSafe(Rat), *Goal.ToCompactString());
	return true;
}

void AMouseRatAIController::UpdateFleeing(
	AMouseRatCharacter* Rat
)
{
	if (!IsValid(Rat) ||
		!IsValid(CurrentThreat) || ThreatSafeStartTime >= 0.0f)
	{
		return;
	}

	const float CurrentTime = GetWorldTimeSeconds();
	const bool bReachedCurrentFleePoint =
		bHasCurrentFleePoint &&
		FVector::DistSquared2D(
			Rat->GetActorLocation(),
			CurrentFleePoint
		) <= FMath::Square(FleePointReachedDistance);

	const bool bFleeMoveIsIdle =
		GetMoveStatus() == EPathFollowingStatus::Idle;

	const bool bNeedsThreatRedirect =
		bHasCurrentFleePoint &&
		!DoesCurrentFleePointLeadAwayFromThreat(Rat);

	if (!bHasCurrentFleePoint ||
		bReachedCurrentFleePoint ||
		bFleeMoveIsIdle ||
		bNeedsThreatRedirect)
	{
		if (bNeedsThreatRedirect)
		{
			if (CurrentTime < NextFleeThreatRedirectTime)
			{
				return;
			}

			NextFleeThreatRedirectTime =
				CurrentTime + FleeThreatRedirectInterval;
		}
		else if (CurrentTime < NextFleeMoveRetryTime)
		{
			return;
		}

		SelectAndMoveToFleePoint(Rat);

		NextFleeMoveRetryTime =
			CurrentTime + MoveRetryInterval;
	}
}


void AMouseRatAIController::ResumeFromFleeing(AMouseRatCharacter* Rat)
{
	bHasCurrentFleePoint = false;
	bHasLoggedFleeMoveFailure = false;
	if (IsValid(Rat->GetCarriedFood()))
	{
		StartReturningHome();
	}
	else
	{
		StartWandering();
		NextFoodSearchTime = 0.0f;
	}
}

void AMouseRatAIController::StartReturningHome()
{
	StopMovement();
	CurrentFoodTarget = nullptr;
	CurrentHomeMoveTarget = nullptr;
	PlannedHomeSecondLeg.Reset();
	NextHomeMoveRetryTime = 0.0f;
	bHasLoggedHomeMoveFailure = false;
	SetFoodBehaviorState(ERatFoodBehaviorState::WaitingForSafeRoute);
}

void AMouseRatAIController::UpdateSeekingFood(AMouseRatCharacter* Rat)
{
	const float Now = GetWorldTimeSeconds();
	if (Now >= NextFoodSearchTime)
	{
		NextFoodSearchTime = Now + FoodSearchRetryInterval;
		if (AMouseFoodActor* Food = FindClosestAvailableFood())
		{
			const ERatFoodBehaviorState PreviousState = FoodBehaviorState;
			if (SetFoodTarget(Food))
			{
				bWanderMoveActive = false;
				if (PreviousState == ERatFoodBehaviorState::Wandering)
				{
					SetFoodBehaviorState(ERatFoodBehaviorState::SeekingFood);
				}
				SetFoodBehaviorState(ERatFoodBehaviorState::MovingToFood);
				return;
			}
		}
	}

	if (FoodBehaviorState != ERatFoodBehaviorState::Wandering)
	{
		StartWandering();
	}
	UpdateWandering(Rat);
}

void AMouseRatAIController::UpdateMovingToFood(
	AMouseRatCharacter* Rat
)
{
	if (!IsValid(Rat))
	{
		return;
	}

	if (!IsValid(CurrentFoodTarget) ||
		!CurrentFoodTarget->IsAvailableForRat())
	{
		CurrentFoodTarget = nullptr;
		StopMovement();
		NextFoodSearchTime = GetWorldTimeSeconds();

		SetFoodBehaviorState(
			ERatFoodBehaviorState::SeekingFood
		);

		return;
	}

	if (Rat->IsFoodWithinPickupRange(CurrentFoodTarget))
	{
		AMouseFoodActor* FoodToPickup =
			CurrentFoodTarget;

		CurrentFoodTarget = nullptr;

		StopMovement();

		if (Rat->TryPickupFood(FoodToPickup))
		{
			StartReturningHome();
		}
		else
		{
			NextFoodSearchTime = GetWorldTimeSeconds();

			SetFoodBehaviorState(
				ERatFoodBehaviorState::SeekingFood
			);
		}

		return;
	}

	const float CurrentTime = GetWorldTimeSeconds();

	// A completed/failed asynchronous request can leave the controller idle
	// while still outside pickup range. Retry at a low frequency instead of locking.
	if (GetMoveStatus() == EPathFollowingStatus::Idle &&
		CurrentTime >= NextFoodMoveRetryTime)
	{
		if (RequestMoveToFood(CurrentFoodTarget))
		{
			NextFoodMoveRetryTime =
				CurrentTime + MoveRetryInterval;
		}
		else
		{
			CurrentFoodTarget = nullptr;
			StopMovement();
			NextFoodSearchTime =
				CurrentTime + FoodSearchRetryInterval;

			SetFoodBehaviorState(
				ERatFoodBehaviorState::SeekingFood
			);
		}
	}
}


void AMouseRatAIController::StartWandering()
{
	StopMovement();
	bWanderMoveActive = false;
	NextWanderMoveTime = 0.0f;
	SetFoodBehaviorState(ERatFoodBehaviorState::Wandering);
}

void AMouseRatAIController::UpdateWandering(AMouseRatCharacter* Rat)
{
	const float Now = GetWorldTimeSeconds();
	const FVector Start = Rat->GetNavAgentLocation();
	if (bWanderMoveActive)
	{
		if (GetMoveStatus() != EPathFollowingStatus::Idle)
		{
			return;
		}

		bWanderMoveActive = false;
		const bool bArrived = FVector::DistSquared2D(Start, CurrentWanderGoal) <=
			FMath::Square(Rat->WanderAcceptanceRadius + 5.0f);
		const float Pause = FMath::FRandRange(Rat->WanderPauseMin,
			FMath::Max(Rat->WanderPauseMin, Rat->WanderPauseMax));
		NextWanderMoveTime = Now + (bArrived ? Pause : Rat->WanderRetryInterval);
		return;
	}

	if (Now < NextWanderMoveTime || Rat->WanderRadius <= 0.0f)
	{
		return;
	}

	NextWanderMoveTime = Now + Rat->WanderRetryInterval;
	const AMouseRatNest* Nest = ResolveHomeNest(Rat);
	const FVector Anchor = Nest ? Nest->GetDepositLocation() : Rat->SpawnLocation;
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	ANavigationData* NavData = Nav ? Nav->GetNavDataForProps(Rat->GetNavAgentPropertiesRef(), Start) : nullptr;
	FNavLocation NavAnchor;
	if (!NavData || !Nav->ProjectPointToNavigation(Anchor, NavAnchor, INVALID_NAVEXTENT, NavData))
	{
		return;
	}

	const double RadiusSquared = FMath::Square(Rat->WanderRadius);
	// Rejoining the activity area can require a detour around level geometry.
	// Once inside, keep both the destination and the entire path in bounds.
	const bool bAlreadyInsideWanderArea = FVector::DistSquared2D(Anchor, Start) <= RadiusSquared;
	for (int32 Attempt = 0; Attempt < 6; ++Attempt)
	{
		FNavLocation Candidate;
		if (!Nav->GetRandomReachablePointInRadius(NavAnchor.Location, Rat->WanderRadius, Candidate, NavData) ||
			FVector::DistSquared2D(Anchor, Candidate.Location) > RadiusSquared ||
			FVector::DistSquared2D(Start, Candidate.Location) <= FMath::Square(2.0f * Rat->WanderAcceptanceRadius))
		{
			continue;
		}

		const FNavPathSharedPtr Path = FindCompletePath(Start, Candidate.Location);
		if (!Path || (bAlreadyInsideWanderArea && Path->GetPathPoints().ContainsByPredicate([&](const FNavPathPoint& Point)
			{
				return FVector::DistSquared2D(Anchor, Point.Location) > RadiusSquared + 1.0;
			})))
		{
			continue;
		}

		if (RequestCheckedMove(Candidate.Location, Rat->WanderAcceptanceRadius, Path))
		{
			CurrentWanderGoal = Candidate.Location;
			bWanderMoveActive = true;
			UE_LOG(LogMouseMouse, Verbose, TEXT("Rat '%s' wanders toward %s."),
				*GetNameSafe(Rat), *Candidate.Location.ToCompactString());
			return;
		}
	}
}

FNavPathSharedPtr AMouseRatAIController::FindCompletePath(const FVector& Start, const FVector& Goal) const
{
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const FNavAgentProperties& AgentProperties = GetNavAgentPropertiesRef();
	const ANavigationData* NavData = Nav ? Nav->GetNavDataForProps(AgentProperties, Start) : nullptr;
	if (!NavData)
	{
		return nullptr;
	}

	FPathFindingQuery Query(this, *NavData, Start, Goal);
	Query.SetAllowPartialPaths(false);
	const FPathFindingResult Result = Nav->FindPathSync(Query);
	if (!Result.IsSuccessful() || !Result.Path || Result.Path->IsPartial())
	{
		return nullptr;
	}

	// Replanning after an invalidation goes through our safety checks again.
	Result.Path->EnableRecalculationOnInvalidation(false);
	return Result.Path;
}

bool AMouseRatAIController::RequestCheckedMove(const FVector& Goal, float AcceptanceRadius,
	const FNavPathSharedPtr& Path)
{
	FAIMoveRequest Move(Goal);
	Move.SetAcceptanceRadius(AcceptanceRadius);
	Move.SetReachTestIncludesAgentRadius(false);
	Move.SetAllowPartialPath(false);
	return RequestMove(Move, Path).IsValid();
}

bool AMouseRatAIController::IsHomeSegmentSafe(const FVector& Start, const FVector& End,
	const AMouseRatCharacter& Rat) const
{
	const FVector EyeOffset = Rat.GetActorLocation() - Rat.GetNavAgentLocation();
	const FVector EyeStart = Start + EyeOffset;
	const FVector EyeEnd = End + EyeOffset;
	const FVector Segment = EyeEnd - EyeStart;
	const double Length = Segment.Size();
	const FVector Direction = Segment.GetSafeNormal();
	const double RadiusSquared = FMath::Square(Rat.GetThreatDetectionRadius() + 50.0f);

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Controller = It->Get();
		const AMouseMouseCharacter* Player = Controller ? Cast<AMouseMouseCharacter>(Controller->GetPawn()) : nullptr;
		if (!IsValid(Player))
		{
			continue;
		}

		const FVector FromStart = Player->GetActorLocation() - EyeStart;
		const double Along = FVector::DotProduct(FromStart, Direction);
		const FVector Closest = EyeStart + FMath::Clamp(Along, 0.0, Length) * Direction;
		if (FVector::DistSquared(Player->GetActorLocation(), Closest) > RadiusSquared)
		{
			continue;
		}

		if (HasThreatLineOfSight(Closest, *Player))
		{
			return false;
		}

		// The closest point can be behind a wall while another part of the
		// segment is exposed. Sample only the portion inside the threat sphere.
		const double HalfSpan = FMath::Sqrt(FMath::Max(0.0,
			RadiusSquared - (FromStart - Along * Direction).SizeSquared()));
		const double First = FMath::Clamp(Along - HalfSpan, 0.0, Length);
		const double Last = FMath::Clamp(Along + HalfSpan, 0.0, Length);
		const int32 Steps = FMath::Max(1, FMath::CeilToInt((Last - First) / 150.0));
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			const FVector Sample = EyeStart + FMath::Lerp(First, Last, double(Step) / Steps) * Direction;
			if (HasThreatLineOfSight(Sample, *Player))
			{
				return false;
			}
		}
	}

	return true;
}

bool AMouseRatAIController::IsHomePathSafe(const FNavPathSharedPtr& Path, int32 NextPoint,
	const FVector& Start, const AMouseRatCharacter& Rat) const
{
	if (!Path || !Path->IsValid())
	{
		return false;
	}

	FVector SegmentStart = Start;
	const TArray<FNavPathPoint>& Points = Path->GetPathPoints();
	for (int32 Index = NextPoint; Index < Points.Num(); ++Index)
	{
		const FVector SegmentEnd = Points[Index].Location;
		if (!IsHomeSegmentSafe(SegmentStart, SegmentEnd, Rat))
		{
			return false;
		}
		SegmentStart = SegmentEnd;
	}
	return true;
}

FNavPathSharedPtr AMouseRatAIController::FindSafeHomePath(const AMouseRatCharacter& Rat,
	const FVector& Goal, FVector& OutMoveGoal, FNavPathSharedPtr& OutSecondLeg) const
{
	const FVector Start = Rat.GetNavAgentLocation();
	FNavPathSharedPtr Direct = FindCompletePath(Start, Goal);
	if (IsHomePathSafe(Direct, 1, Start, Rat))
	{
		OutMoveGoal = Goal;
		return Direct;
	}
	if (Direct && Direct->IsValid() && !bHasLoggedHomeMoveFailure)
	{
		UE_LOG(LogMouseMouse, Verbose, TEXT("Rat '%s' found a player guarding the direct return path."),
			*GetNameSafe(&Rat));
	}

	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* NavData = Nav ? Nav->GetNavDataForProps(Rat.GetNavAgentPropertiesRef(), Start) : nullptr;
	if (!NavData || Rat.ReturnApproachRadius <= 0.0f)
	{
		return nullptr;
	}

	FNavPathSharedPtr BestPath;
	double BestLength = TNumericLimits<double>::Max();
	for (int32 Index = 0; Index < 8; ++Index)
	{
		const double Angle = Index * UE_DOUBLE_PI / 4.0;
		const FVector Offset = Rat.ReturnApproachRadius * FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
		FNavLocation Approach;
		if (!Nav->ProjectPointToNavigation(Goal + Offset, Approach, FVector(150.0, 150.0, 200.0), NavData) ||
			FVector::DistSquared2D(Start, Approach.Location) <= FMath::Square(2.0f * HomeAcceptanceRadius))
		{
			continue;
		}

		FNavPathSharedPtr FirstLeg = FindCompletePath(Start, Approach.Location);
		if (!IsHomePathSafe(FirstLeg, 1, Start, Rat))
		{
			continue;
		}

		FNavPathSharedPtr SecondLeg = FindCompletePath(Approach.Location, Goal);
		if (!IsHomePathSafe(SecondLeg, 1, Approach.Location, Rat))
		{
			continue;
		}

		const double Length = FirstLeg->GetLength() + SecondLeg->GetLength();
		if (Length < BestLength)
		{
			BestPath = MoveTemp(FirstLeg);
			OutSecondLeg = MoveTemp(SecondLeg);
			OutMoveGoal = Approach.Location;
			BestLength = Length;
		}
	}
	return BestPath;
}

void AMouseRatAIController::WaitForSafeRoute(const AMouseRatCharacter& Rat, const TCHAR* Reason)
{
	if (FoodBehaviorState != ERatFoodBehaviorState::WaitingForSafeRoute)
	{
		StopMovement();
		CurrentHomeMoveTarget = nullptr;
		PlannedHomeSecondLeg.Reset();
		SetFoodBehaviorState(ERatFoodBehaviorState::WaitingForSafeRoute);
	}

	NextHomeMoveRetryTime = GetWorldTimeSeconds() + Rat.SafeRouteRetryInterval;
	if (!bHasLoggedHomeMoveFailure)
	{
		UE_LOG(LogMouseMouse, Verbose, TEXT("Rat '%s' waits for a safe return route: %s."),
			*GetNameSafe(&Rat), Reason);
		bHasLoggedHomeMoveFailure = true;
	}
}

bool AMouseRatAIController::TryDepositAtHome(AMouseRatCharacter& Rat)
{
	if (!Rat.IsWithinReachOfPoint(HomeDepositLocation, AMouseRatNest::DepositDistance))
	{
		return false;
	}

	const FVector Feet = Rat.GetNavAgentLocation();
	const FVector DepositAtFeet(HomeDepositLocation.X, HomeDepositLocation.Y, Feet.Z);
	if (!IsHomeSegmentSafe(Feet, DepositAtFeet, Rat) || !Rat.TryDepositCarriedFood())
	{
		return false;
	}

	CurrentHomeMoveTarget = nullptr;
	PlannedHomeSecondLeg.Reset();
	StartWandering();
	NextFoodSearchTime = 0.0f;
	return true;
}

void AMouseRatAIController::UpdateWaitingForSafeRoute(AMouseRatCharacter* Rat)
{
	if (GetWorldTimeSeconds() < NextHomeMoveRetryTime)
	{
		return;
	}

	AMouseRatNest* HomeNest = ResolveHomeNest(Rat);
	if (!HomeNest)
	{
		WaitForSafeRoute(*Rat, TEXT("no home nest"));
		return;
	}

	HomeDepositLocation = HomeNest->GetDepositLocation();
	if (TryDepositAtHome(*Rat))
	{
		return;
	}

	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* NavData = Nav ? Nav->GetNavDataForProps(Rat->GetNavAgentPropertiesRef(),
		Rat->GetNavAgentLocation()) : nullptr;
	FNavLocation Deposit;
	if (!NavData || !Nav->ProjectPointToNavigation(HomeDepositLocation, Deposit,
		FVector(AMouseRatNest::DepositDistance, AMouseRatNest::DepositDistance, 200.0f), NavData))
	{
		WaitForSafeRoute(*Rat, TEXT("DepositPoint is off the NavMesh"));
		return;
	}

	FVector MoveGoal = Deposit.Location;
	FNavPathSharedPtr SecondLeg;
	const FNavPathSharedPtr Path = FindSafeHomePath(*Rat, Deposit.Location, MoveGoal, SecondLeg);
	if (!Path || !RequestCheckedMove(MoveGoal, HomeAcceptanceRadius, Path))
	{
		WaitForSafeRoute(*Rat, TEXT("no complete safe path to the nest"));
		return;
	}

	CurrentHomeMoveTarget = HomeNest;
	PlannedHomeSecondLeg = MoveTemp(SecondLeg);
	NextHomeSafetyCheckTime = GetWorldTimeSeconds() + HomeSafetyCheckInterval;
	bHasLoggedHomeMoveFailure = false;
	SetFoodBehaviorState(ERatFoodBehaviorState::ReturningHome);
	UE_LOG(LogMouseMouse, Verbose, TEXT("Rat '%s' starts returning to '%s' via %s."),
		*GetNameSafe(Rat), *GetNameSafe(HomeNest), PlannedHomeSecondLeg ? TEXT("an alternate approach") : TEXT("a direct path"));
}

void AMouseRatAIController::UpdateReturningHome(AMouseRatCharacter* Rat)
{
	if (!IsValid(CurrentHomeMoveTarget) || CurrentHomeMoveTarget.Get() != Rat->GetHomeNest() ||
		!CurrentHomeMoveTarget->GetDepositLocation().Equals(HomeDepositLocation, HomeAcceptanceRadius))
	{
		WaitForSafeRoute(*Rat, TEXT("home or DepositPoint changed"));
		return;
	}

	if (TryDepositAtHome(*Rat))
	{
		return;
	}

	const UPathFollowingComponent* Following = GetPathFollowingComponent();
	const FVector Start = Rat->GetNavAgentLocation();
	if (GetMoveStatus() == EPathFollowingStatus::Idle)
	{
		if (PlannedHomeSecondLeg && PlannedHomeSecondLeg->IsValid())
		{
			const FVector Approach = PlannedHomeSecondLeg->GetStartLocation();
			const FVector Goal = PlannedHomeSecondLeg->GetEndLocation();
			if (FVector::DistSquared2D(Start, Approach) <= FMath::Square(HomeAcceptanceRadius + 5.0f) &&
				IsHomeSegmentSafe(Start, Approach, *Rat) &&
				IsHomePathSafe(PlannedHomeSecondLeg, 1, Approach, *Rat) &&
				RequestCheckedMove(Goal, HomeAcceptanceRadius, PlannedHomeSecondLeg))
			{
				PlannedHomeSecondLeg.Reset();
				return;
			}
		}
		WaitForSafeRoute(*Rat, TEXT("movement ended before deposit or the approach is no longer safe"));
		return;
	}

	const float Now = GetWorldTimeSeconds();
	if (Now >= NextHomeSafetyCheckTime)
	{
		NextHomeSafetyCheckTime = Now + HomeSafetyCheckInterval;
		const bool bSafeApproach = !PlannedHomeSecondLeg ||
			IsHomePathSafe(PlannedHomeSecondLeg, 1, PlannedHomeSecondLeg->GetStartLocation(), *Rat);
		if (!IsHomePathSafe(Following->GetPath(), Following->GetNextPathIndex(), Start, *Rat) || !bSafeApproach)
		{
			WaitForSafeRoute(*Rat, TEXT("remaining path is obstructed or exposed to a player"));
		}
	}
}

void AMouseRatAIController::InterruptForExternalMovement()
{
	StopMovement();
	ResetBehavior();
}

void AMouseRatAIController::UpdateFoodBehavior()
{
	AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(GetPawn());
	if (!HasAuthority() || !IsValid(Rat) || Rat->IsExternalMovementActive())
	{
		return;
	}

	const bool bThreatened = UpdateThreatDetection(Rat);
	if (IsValid(Rat->GetCarriedTool()))
	{
		UpdateEscapeWithTool(*Rat, bThreatened);
		return;
	}
	if (FoodBehaviorState == ERatFoodBehaviorState::EscapingWithTool)
	{
		StartWandering();
	}
	if (Rat->IsVolleyRat() && !Rat->GetCarriedFood() && UpdateVolleyBehavior(*Rat))
	{
		return;
	}

	if (bThreatened)
	{
		if (FoodBehaviorState != ERatFoodBehaviorState::Fleeing)
		{
			CancelToolTheft();
			EnterFleeing();
			// StopMovement has cancelled the old route. Only the common rat
			// hesitates for three decision intervals (0.75 s at the current rate).
			const URatDefinition* Definition = Rat->GetRatDefinition();
			static const FName NormalId(TEXT("Rat.Normal"));
			NoticeUpdatesLeft = Definition && Definition->RatId == NormalId
				&& !Definition->ToolTheft.bEnabled && !Definition->Volley.bEnabled ? 3 : 0;
		}
		else if (NoticeUpdatesLeft > 0)
		{
			--NoticeUpdatesLeft;
		}
		if (!GetVisibleThreat()) NoticeUpdatesLeft = 0;
		if (IsNoticingPlayer()) return;
		UpdateFleeing(Rat);
		return;
	}

	if (FoodBehaviorState == ERatFoodBehaviorState::Fleeing)
	{
		NoticeUpdatesLeft = 0;
		ResumeFromFleeing(Rat);
	}

	if (IsValid(Rat->GetCarriedFood()))
	{
		CancelToolTheft();
		if (FoodBehaviorState == ERatFoodBehaviorState::ReturningHome)
		{
			UpdateReturningHome(Rat);
		}
		else
		{
			if (FoodBehaviorState != ERatFoodBehaviorState::WaitingForSafeRoute)
			{
				StartReturningHome();
			}
			UpdateWaitingForSafeRoute(Rat);
		}
		return;
	}

	if (FoodBehaviorState == ERatFoodBehaviorState::ReturningHome ||
		FoodBehaviorState == ERatFoodBehaviorState::WaitingForSafeRoute)
	{
		CurrentHomeMoveTarget = nullptr;
		PlannedHomeSecondLeg.Reset();
		StartWandering();
		NextFoodSearchTime = 0.0f;
	}

	if (FoodBehaviorState == ERatFoodBehaviorState::ApproachingTool || FoodBehaviorState == ERatFoodBehaviorState::StealingTool)
	{
		UpdateToolTheft(*Rat);
		return;
	}

	if (SeekStealableTool(*Rat))
	{
		return;
	}

	if (FoodBehaviorState == ERatFoodBehaviorState::MovingToFood)
	{
		UpdateMovingToFood(Rat);
	}
	else
	{
		UpdateSeekingFood(Rat);
	}
}
