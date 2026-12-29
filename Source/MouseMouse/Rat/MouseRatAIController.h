#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "MouseRatAIController.generated.h"

class AMouseFoodActor;
class AMouseDeployableCaptureTool;
class AMouseMouseCharacter;
class AMouseRatCharacter;
class AMouseRatNest;
class AMousePackedPropShell;

/** Server-only decision state for a wild rat. */
UENUM(BlueprintType)
enum class ERatFoodBehaviorState : uint8
{
	SeekingFood,
	MovingToFood,
	ReturningHome,
	Fleeing,
	Wandering,
	WaitingForSafeRoute,
	ApproachingTool,
	StealingTool,
	EscapingWithTool,
	ApproachingBubble,
	PreparingVolley
};

UCLASS()
class MOUSEMOUSE_API AMouseRatAIController : public AAIController
{
	GENERATED_BODY()

public:
	AMouseRatAIController();
	void InterruptForExternalMovement();

	UFUNCTION(BlueprintPure, Category = "Rat|AI")
	ERatFoodBehaviorState GetFoodBehaviorState() const { return FoodBehaviorState; }

	bool IsEvadingWithTool() const { return FoodBehaviorState == ERatFoodBehaviorState::EscapingWithTool && CurrentThreat != nullptr; }

	/** One brief appraisal on entering Fleeing, never restarted by a target change. */
	bool IsNoticingPlayer() const { return NoticeUpdatesLeft > 0 && GetVisibleThreat() != nullptr; }

	/** The grace period remembers danger but must not track an occluded player. */
	AMouseMouseCharacter* GetVisibleThreat() const
	{
		return FoodBehaviorState == ERatFoodBehaviorState::Fleeing && ThreatSafeStartTime < 0.f
			? CurrentThreat.Get() : nullptr;
	}

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

private:
	void UpdateFoodBehavior();
	void ResetBehavior();
	bool UpdateVolleyBehavior(AMouseRatCharacter& Rat);
	void CancelActiveVolley();
	void SetFoodBehaviorState(ERatFoodBehaviorState NewState);

	bool UpdateThreatDetection(AMouseRatCharacter* Rat);
	bool HasThreatLineOfSight(const FVector& EyeLocation, const AMouseMouseCharacter& Player) const;
	void EnterFleeing();
	void UpdateFleeing(AMouseRatCharacter* Rat);
	void ResumeFromFleeing(AMouseRatCharacter* Rat);
	bool SelectAndMoveToFleePoint(AMouseRatCharacter* Rat);
	FNavPathSharedPtr FindFleePath(const AMouseRatCharacter& Rat, FVector& OutFleePoint) const;
	bool DoesCurrentFleePointLeadAwayFromThreat(const AMouseRatCharacter* Rat) const;

	void UpdateSeekingFood(AMouseRatCharacter* Rat);
	void UpdateMovingToFood(AMouseRatCharacter* Rat);
	void UpdateWandering(AMouseRatCharacter* Rat);
	void StartWandering();
	AMouseFoodActor* FindClosestAvailableFood() const;
	bool SetFoodTarget(AMouseFoodActor* NewTarget);
	bool RequestMoveToFood(AMouseFoodActor* Food);

	bool SeekStealableTool(AMouseRatCharacter& Rat);
	bool FindToolApproach(const AMouseRatCharacter& Rat, const AMouseDeployableCaptureTool& Tool,
		FVector& OutGoal, FNavPathSharedPtr& OutPath) const;
	void UpdateToolTheft(AMouseRatCharacter& Rat);
	void CancelToolTheft();
	void UpdateEscapeWithTool(AMouseRatCharacter& Rat, bool bThreatened);
	bool IsPlayerInterruptingTheft(const AMouseRatCharacter& Rat, const AMouseDeployableCaptureTool& Tool) const;

	void StartReturningHome();
	void WaitForSafeRoute(const AMouseRatCharacter& Rat, const TCHAR* Reason);
	void UpdateWaitingForSafeRoute(AMouseRatCharacter* Rat);
	void UpdateReturningHome(AMouseRatCharacter* Rat);
	AMouseRatNest* FindClosestRatNest() const;
	AMouseRatNest* ResolveHomeNest(AMouseRatCharacter* Rat);
	bool IsHomeSegmentSafe(const FVector& Start, const FVector& End, const AMouseRatCharacter& Rat) const;
	bool IsHomePathSafe(const FNavPathSharedPtr& Path, int32 NextPoint, const FVector& Start,
		const AMouseRatCharacter& Rat) const;
	FNavPathSharedPtr FindSafeHomePath(const AMouseRatCharacter& Rat, const FVector& Goal,
		FVector& OutMoveGoal, FNavPathSharedPtr& OutSecondLeg) const;
	bool TryDepositAtHome(AMouseRatCharacter& Rat);

	FNavPathSharedPtr FindCompletePath(const FVector& Start, const FVector& Goal) const;
	bool RequestCheckedMove(const FVector& Goal, float AcceptanceRadius, const FNavPathSharedPtr& Path);
	float GetWorldTimeSeconds() const;

	UPROPERTY(Transient)
	TObjectPtr<AMouseFoodActor> CurrentFoodTarget;

	UPROPERTY(Transient)
	TObjectPtr<AMouseRatNest> CurrentHomeMoveTarget;

	UPROPERTY(Transient)
	TObjectPtr<AMouseMouseCharacter> CurrentThreat;

	TWeakObjectPtr<AMouseDeployableCaptureTool> CurrentToolTarget;
	uint32 ToolTargetRevision = 0;
	FTransform ToolTargetTransform;
	FVector ToolApproachGoal = FVector::ZeroVector;
	FVector ToolEscapeGoal = FVector::ZeroVector;
	float NextToolSearchTime = 0.0f;
	float DismantleEndTime = 0.0f;
	float ToolCarryEndTime = 0.0f;
	float NextEscapeRetryTime = 0.0f;
	bool bHasToolEscapeGoal = false;

	TWeakObjectPtr<AMousePackedPropShell> VolleyBubble;
	double NextVolleySearch = 0.0;
	double NextVolleyMove = 0.0;
	double VolleyReadyTime = 0.0;

	ERatFoodBehaviorState FoodBehaviorState = ERatFoodBehaviorState::SeekingFood;
	FTimerHandle FoodBehaviorTimerHandle;
	FNavPathSharedPtr PlannedHomeSecondLeg;
	FVector HomeDepositLocation = FVector::ZeroVector;
	FVector CurrentWanderGoal = FVector::ZeroVector;
	FVector CurrentFleePoint = FVector::ZeroVector;
	float NextFoodSearchTime = 0.0f;
	float NextFoodMoveRetryTime = 0.0f;
	float NextWanderMoveTime = 0.0f;
	float NextHomeNestSearchTime = 0.0f;
	float NextHomeMoveRetryTime = 0.0f;
	float NextHomeSafetyCheckTime = 0.0f;
	float ThreatSafeStartTime = -1.0f;
	uint8 NoticeUpdatesLeft = 0;
	float NextFleeMoveRetryTime = 0.0f;
	float NextFleeThreatRedirectTime = 0.0f;
	bool bHasCurrentFleePoint = false;
	bool bWanderMoveActive = false;
	bool bHasLoggedMissingHome = false;
	bool bHasLoggedFoodMoveFailure = false;
	bool bHasLoggedHomeMoveFailure = false;
	bool bHasLoggedFleeMoveFailure = false;

	static constexpr float BehaviorUpdateInterval = 0.25f;
	static constexpr float FoodSearchRetryInterval = 1.0f;
	static constexpr float HomeNestSearchRetryInterval = 2.0f;
	static constexpr float MoveRetryInterval = 1.0f;
	static constexpr float HomeSafetyCheckInterval = 0.75f;
	static constexpr float HomeAcceptanceRadius = 30.0f;
	static constexpr float FleePointAcceptanceRadius = 75.0f;
	static constexpr float FleePointReachedDistance = 100.0f;
	static constexpr float FleeProjectionExtentXY = 300.0f;
	static constexpr float FleeProjectionExtentZ = 500.0f;
	static constexpr float FleeThreatRedirectInterval = 0.5f;
	static constexpr float FleePointAwayDotThreshold = 0.1f;
};
