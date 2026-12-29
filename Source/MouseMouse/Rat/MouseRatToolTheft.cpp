#include "Rat/MouseRatAIController.h"

#include "Capture/MouseDeployableCaptureTool.h"
#include "Capture/RatCaptureAreaComponent.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "MouseMouseCharacter.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "Rat/MouseRatCharacter.h"
#include "Rat/MouseRatNest.h"
#include "Rat/MouseRatVisual.h"
#include "Rat/RatDefinition.h"

namespace
{
constexpr float ApproachAcceptanceRadius = 10.0f;
constexpr float EscapeAcceptanceRadius = 45.0f;

bool AvoidsCaptureBox(const FNavigationPath& Path, const URatCaptureAreaComponent& Area, float CapsuleRadius)
{
	const FQuat Rotation = Area.GetComponentQuat();
	const FVector Center = Area.GetComponentLocation();
	const FVector Extent = Area.GetScaledBoxExtent() + FVector(CapsuleRadius + 8.0f);
	const FBox ClearanceBox(-Extent, Extent);
	const auto ToPlane = [&](const FVector& Point)
	{
		const FVector Local = Rotation.UnrotateVector(Point - Center);
		return FVector(Local.X, Local.Y, 0.0);
	};
	const TArray<FNavPathPoint>& Points = Path.GetPathPoints();
	for (int32 Index = 1; Index < Points.Num(); ++Index)
	{
		const FVector Start = ToPlane(Points[Index - 1].Location);
		const FVector End = ToPlane(Points[Index].Location);
		if (FMath::LineBoxIntersection(ClearanceBox, Start, End, End - Start))
		{
			return false;
		}
	}
	return true;
}
}

bool AMouseRatAIController::SeekStealableTool(AMouseRatCharacter& Rat)
{
	const URatDefinition* Definition = Rat.GetRatDefinition();
	const float Now = GetWorldTimeSeconds();
	if (!Definition || !Definition->ToolTheft.bEnabled || Now < NextToolSearchTime || Now < Rat.ToolTheftCooldownEnd)
	{
		return false;
	}

	const FRatToolTheftSettings& Settings = Definition->ToolTheft;
	NextToolSearchTime = Now + FMath::Max(0.5f, Settings.SearchInterval);
	const FVector Start = Rat.GetActorLocation();
	TArray<AMouseDeployableCaptureTool*> Candidates;
	for (TActorIterator<AMouseDeployableCaptureTool> It(GetWorld()); It; ++It)
	{
		if (It->IsStealableByRat() && FVector::DistSquared(It->GetActorLocation(), Start) <= FMath::Square(Settings.SearchRadius) &&
			!IsPlayerInterruptingTheft(Rat, **It))
		{
			Candidates.Add(*It);
		}
	}
	Candidates.Sort([&](const AMouseDeployableCaptureTool& A, const AMouseDeployableCaptureTool& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), Start) < FVector::DistSquared(B.GetActorLocation(), Start);
	});

	for (AMouseDeployableCaptureTool* Tool : Candidates)
	{
		FVector Goal;
		FNavPathSharedPtr Path;
		if (!FindToolApproach(Rat, *Tool, Goal, Path))
		{
			continue;
		}
		const bool bAlreadyThere = FVector::DistSquared(Rat.GetNavAgentLocation(), Goal) <= FMath::Square(ApproachAcceptanceRadius);
		if (bAlreadyThere)
		{
			StopMovement();
		}
		else if (!RequestCheckedMove(Goal, ApproachAcceptanceRadius, Path))
		{
			continue;
		}

		CurrentToolTarget = Tool;
		ToolTargetRevision = Tool->GetStateRevision();
		ToolTargetTransform = Tool->GetActorTransform();
		ToolApproachGoal = Goal;
		CurrentFoodTarget = nullptr;
		bWanderMoveActive = false;
		SetFoodBehaviorState(ERatFoodBehaviorState::ApproachingTool);
		return true;
	}
	return false;
}

bool AMouseRatAIController::FindToolApproach(const AMouseRatCharacter& Rat, const AMouseDeployableCaptureTool& Tool,
	FVector& OutGoal, FNavPathSharedPtr& OutPath) const
{
	const FVector Start = Rat.GetNavAgentLocation();
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* NavData = Nav ? Nav->GetNavDataForProps(Rat.GetNavAgentPropertiesRef(), Start) : nullptr;
	if (!NavData)
	{
		return false;
	}

	const URatCaptureAreaComponent& Area = *Tool.GetCaptureArea();
	const float Radius = Rat.GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector Clearance = Area.GetScaledBoxExtent() + FVector(Radius + 24.0f);
	const FVector Offsets[] = {
		FVector(0, Clearance.Y, 0), FVector(0, -Clearance.Y, 0), FVector(-Clearance.X, 0, 0),
		FVector(-Clearance.X, Clearance.Y, 0), FVector(-Clearance.X, -Clearance.Y, 0),
		FVector(Clearance.X, Clearance.Y, 0), FVector(Clearance.X, -Clearance.Y, 0)
	};
	const FVector FeetToCenter = Rat.GetActorLocation() - Start;
	double ShortestLength = TNumericLimits<double>::Max();
	for (const FVector& Offset : Offsets)
	{
		const FVector Candidate = Area.GetComponentLocation() + Area.GetComponentQuat().RotateVector(Offset);
		FNavLocation Projected;
		if (!Nav->ProjectPointToNavigation(Candidate, Projected, FVector(15, 15, 100), NavData) ||
			!Tool.CanRatOperateAt(Rat, Projected.Location + FeetToCenter))
		{
			continue;
		}
		FNavPathSharedPtr Path = FindCompletePath(Start, Projected.Location);
		if (Path && Path->GetLength() < ShortestLength && AvoidsCaptureBox(*Path, Area, Radius))
		{
			ShortestLength = Path->GetLength();
			OutGoal = Projected.Location;
			OutPath = MoveTemp(Path);
		}
	}
	return OutPath.IsValid();
}

bool AMouseRatAIController::IsPlayerInterruptingTheft(const AMouseRatCharacter& Rat,
	const AMouseDeployableCaptureTool& Tool) const
{
	const float Radius = Rat.GetRatDefinition()->ToolTheft.PlayerInterruptRadius;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Controller = It->Get();
		const AMouseMouseCharacter* Player = Controller ? Cast<AMouseMouseCharacter>(Controller->GetPawn()) : nullptr;
		if (IsValid(Player) && (FVector::DistSquared(Player->GetActorLocation(), Rat.GetActorLocation()) <= FMath::Square(Radius) ||
			FVector::DistSquared(Player->GetActorLocation(), Tool.GetActorLocation()) <= FMath::Square(Radius)))
		{
			return true;
		}
	}
	return false;
}

void AMouseRatAIController::CancelToolTheft()
{
	if (AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(GetPawn()))
	{
		Rat->SetDismantlingTool(false);
	}
	CurrentToolTarget.Reset();
}

void AMouseRatAIController::UpdateToolTheft(AMouseRatCharacter& Rat)
{
	AMouseDeployableCaptureTool* Tool = CurrentToolTarget.Get();
	const float Now = GetWorldTimeSeconds();
	const bool bAtGoal = FVector::DistSquared(Rat.GetNavAgentLocation(), ToolApproachGoal) <= FMath::Square(16.0f);
	const bool bDismantling = FoodBehaviorState == ERatFoodBehaviorState::StealingTool;
	if (!Tool || !Tool->IsStealableByRat() || Tool->GetStateRevision() != ToolTargetRevision ||
		!Tool->GetActorTransform().Equals(ToolTargetTransform, 0.5f) || IsPlayerInterruptingTheft(Rat, *Tool) ||
		(bAtGoal && !Tool->CanRatOperateAt(Rat, Rat.GetActorLocation())) ||
		(!bAtGoal && (bDismantling || GetMoveStatus() == EPathFollowingStatus::Idle)))
	{
		CancelToolTheft();
		NextToolSearchTime = Now + Rat.GetRatDefinition()->ToolTheft.SearchInterval;
		StartWandering();
		return;
	}

	if (!bAtGoal)
	{
		return;
	}
	if (!bDismantling)
	{
		StopMovement();
		const FVector ToTool = Tool->GetActorLocation() - Rat.GetActorLocation();
		Rat.SetActorRotation(FRotator(0, ToTool.Rotation().Yaw, 0));
		Rat.SetDismantlingTool(true);
		DismantleEndTime = Now + FMath::Clamp(Rat.GetRatDefinition()->ToolTheft.DismantleSeconds, 0.5f, 1.0f);
		SetFoodBehaviorState(ERatFoodBehaviorState::StealingTool);
		return;
	}
	if (Now < DismantleEndTime)
	{
		return;
	}

	const bool bStolen = Rat.TryStealTool(*Tool, ToolTargetRevision);
	CancelToolTheft();
	if (bStolen)
	{
		ToolCarryEndTime = Now + Rat.GetRatDefinition()->ToolTheft.MaxCarrySeconds;
		bHasToolEscapeGoal = false;
		NextEscapeRetryTime = Now;
		SetFoodBehaviorState(ERatFoodBehaviorState::EscapingWithTool);
		UpdateEscapeWithTool(Rat, false);
		return;
	}
	StartWandering();
}

void AMouseRatAIController::UpdateEscapeWithTool(AMouseRatCharacter& Rat, bool bThreatened)
{
	const float Now = GetWorldTimeSeconds();
	const FVector Start = Rat.GetNavAgentLocation();
	const bool bReachedGoal = bHasToolEscapeGoal &&
		FVector::DistSquared2D(Start, ToolEscapeGoal) <= FMath::Square(EscapeAcceptanceRadius + 5.0f);
	if (Now >= ToolCarryEndTime || (bReachedGoal && !bThreatened))
	{
		Rat.DropCarriedTool();
		if (!Rat.GetCarriedTool())
		{
			Rat.RatVisual->OnToolDeposited();
		}
		StartWandering();
		return;
	}

	const bool bMoving = GetMoveStatus() != EPathFollowingStatus::Idle;
	const bool bGoalLeadsAway = IsValid(CurrentThreat) && FVector::DistSquared2D(ToolEscapeGoal, CurrentThreat->GetActorLocation()) >
		FVector::DistSquared2D(Start, CurrentThreat->GetActorLocation());
	if (Now < NextEscapeRetryTime || (bMoving && (!bThreatened || bGoalLeadsAway)))
	{
		return;
	}
	NextEscapeRetryTime = Now + MoveRetryInterval;
	bHasToolEscapeGoal = false;
	FVector Goal;
	FNavPathSharedPtr Path;
	if (bThreatened)
	{
		Path = FindFleePath(Rat, Goal);
	}
	else if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		const AMouseRatNest* Nest = ResolveHomeNest(&Rat);
		const FVector Anchor = Nest ? Nest->GetDepositLocation() : Rat.SpawnLocation;
		ANavigationData* NavData = Nav->GetNavDataForProps(Rat.GetNavAgentPropertiesRef(), Start);
		FNavLocation Refuge;
		if (NavData && Nav->ProjectPointToNavigation(Anchor, Refuge, FVector(100, 100, 150), NavData) &&
			FVector::DistSquared2D(Start, Refuge.Location) > FMath::Square(180.0f))
		{
			Goal = Refuge.Location;
			Path = FindCompletePath(Start, Goal);
		}
		if (!Path && NavData && Nav->GetRandomReachablePointInRadius(Start, 650.0f, Refuge, NavData) &&
			FVector::DistSquared2D(Start, Refuge.Location) > FMath::Square(180.0f))
		{
			Goal = Refuge.Location;
			Path = FindCompletePath(Start, Goal);
		}
	}
	if (Path && RequestCheckedMove(Goal, EscapeAcceptanceRadius, Path))
	{
		ToolEscapeGoal = Goal;
		bHasToolEscapeGoal = true;
	}
}
