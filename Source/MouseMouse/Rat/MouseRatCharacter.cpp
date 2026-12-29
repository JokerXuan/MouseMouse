#include "Rat/MouseRatCharacter.h"

#include "AIController.h"
#include "Capture/MouseDeployableCaptureTool.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Core/MouseMouseGameState.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Items/Food/MouseFoodActor.h"
#include "Items/RatBody/MouseCapturedRatActor.h"
#include "Items/RatCard/MouseRatCardActor.h"
#include "Items/Tools/MouseBubbleVisualComponent.h"
#include "MouseMouse.h"
#include "MouseMouseGameMode.h"
#include "Net/UnrealNetwork.h"
#include "Rat/MouseRatAIController.h"
#include "Rat/MouseRatMovementComponent.h"
#include "Rat/MouseRatVisual.h"
#include "Rat/RatDefinition.h"
#include "Rat/MouseRatNest.h"
#include "TimerManager.h"
#include "UI/MouseWorldStatusComponent.h"
#include "UObject/ConstructorHelpers.h"


namespace
{
float GetSquaredDistanceFromPointToBounds(
	const FVector& Point,
	const FVector& BoundsMin,
	const FVector& BoundsMax
)
{
	const FVector ClosestPoint(
		FMath::Clamp(Point.X, BoundsMin.X, BoundsMax.X),
		FMath::Clamp(Point.Y, BoundsMin.Y, BoundsMax.Y),
		FMath::Clamp(Point.Z, BoundsMin.Z, BoundsMax.Z)
	);

	return FVector::DistSquared(Point, ClosestPoint);
}


float GetSquaredDistanceFromSegmentToBounds(
	const FVector& SegmentStart,
	const FVector& SegmentEnd,
	const FVector& BoundsMin,
	const FVector& BoundsMax
)
{
	const FVector Direction = SegmentEnd - SegmentStart;

	// The closest point on an axis-aligned box changes only where the segment
	// crosses one of its planes. Within each resulting interval, the squared
	// distance is a simple quadratic with at most one interior minimum.
	TArray<float, TInlineAllocator<8>> IntervalBounds;
	IntervalBounds.Reserve(8);
	IntervalBounds.Add(0.0f);
	IntervalBounds.Add(1.0f);

	for (int32 AxisIndex = 0; AxisIndex < 3; ++AxisIndex)
	{
		const float DirectionComponent = Direction[AxisIndex];

		if (FMath::IsNearlyZero(DirectionComponent))
		{
			continue;
		}

		const float MinPlaneTime =
			(BoundsMin[AxisIndex] - SegmentStart[AxisIndex]) /
			DirectionComponent;

		const float MaxPlaneTime =
			(BoundsMax[AxisIndex] - SegmentStart[AxisIndex]) /
			DirectionComponent;

		if (MinPlaneTime > 0.0f &&
			MinPlaneTime < 1.0f)
		{
			IntervalBounds.Add(MinPlaneTime);
		}

		if (MaxPlaneTime > 0.0f &&
			MaxPlaneTime < 1.0f)
		{
			IntervalBounds.Add(MaxPlaneTime);
		}
	}

	IntervalBounds.Sort();

	float SquaredDistance = TNumericLimits<float>::Max();

	for (const float Time : IntervalBounds)
	{
		SquaredDistance = FMath::Min(
			SquaredDistance,
			GetSquaredDistanceFromPointToBounds(
				SegmentStart + Direction * Time,
				BoundsMin,
				BoundsMax
			)
		);
	}

	for (int32 IntervalIndex = 0;
		IntervalIndex < IntervalBounds.Num() - 1;
		++IntervalIndex)
	{
		const float IntervalStart = IntervalBounds[IntervalIndex];
		const float IntervalEnd = IntervalBounds[IntervalIndex + 1];

		if (FMath::IsNearlyEqual(IntervalStart, IntervalEnd))
		{
			continue;
		}

		const FVector MidPoint = SegmentStart +
			Direction * ((IntervalStart + IntervalEnd) * 0.5f);

		float QuadraticLinearTerm = 0.0f;
		float QuadraticSquaredTerm = 0.0f;

		for (int32 AxisIndex = 0; AxisIndex < 3; ++AxisIndex)
		{
			float NearestBound = 0.0f;

			if (MidPoint[AxisIndex] < BoundsMin[AxisIndex])
			{
				NearestBound = BoundsMin[AxisIndex];
			}
			else if (MidPoint[AxisIndex] > BoundsMax[AxisIndex])
			{
				NearestBound = BoundsMax[AxisIndex];
			}
			else
			{
				continue;
			}

			const float DirectionComponent = Direction[AxisIndex];
			const float Offset =
				SegmentStart[AxisIndex] - NearestBound;

			QuadraticLinearTerm += DirectionComponent * Offset;
			QuadraticSquaredTerm +=
				DirectionComponent * DirectionComponent;
		}

		if (QuadraticSquaredTerm <= SMALL_NUMBER)
		{
			continue;
		}

		const float NearestTime = FMath::Clamp(
			-QuadraticLinearTerm / QuadraticSquaredTerm,
			IntervalStart,
			IntervalEnd
		);

		SquaredDistance = FMath::Min(
			SquaredDistance,
			GetSquaredDistanceFromPointToBounds(
				SegmentStart + Direction * NearestTime,
				BoundsMin,
				BoundsMax
			)
		);
	}

	return SquaredDistance;
}
}


AMouseRatCharacter::AMouseRatCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UMouseRatMovementComponent>(CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = false;

	bReplicates = true;
	bUseControllerRotationYaw = false;

	CarryPoint = CreateDefaultSubobject<USceneComponent>(
		TEXT("Carry Point")
	);

	// The visual mesh remains aligned to the rat body when its capsule is
	// resized in Blueprint, unlike the capsule-center root component.
	CarryPoint->SetupAttachment(GetMesh());
	RatVisual = CreateDefaultSubobject<UMouseRatVisual>(TEXT("RatVisual"));
	RatVisual->SetupAttachment(GetMesh());

	CarryPoint->SetRelativeLocation(
		FVector(15.0f, 0.0f, 0.0f)
	);

	DismantleIndicator = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Dismantle Indicator"));
	DismantleIndicator->SetupAttachment(GetRootComponent());
	DismantleIndicator->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DismantleIndicator->SetGenerateOverlapEvents(false);
	DismantleIndicator->SetCanEverAffectNavigation(false);
	DismantleIndicator->SetCastShadow(false);
	DismantleIndicator->SetHiddenInGame(true);

	VolleyBadge = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Volley Badge"));
	VolleyBadge->SetupAttachment(GetRootComponent());
	VolleyBadge->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VolleyBadge->SetCanEverAffectNavigation(false);
	VolleyBadge->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BadgeMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	DismantleIndicator->SetStaticMesh(BadgeMesh.Object);
	static ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> BadgeMaterial(
		TEXT("/Game/MouseGame/Maps/P3A3/M_P3A3_MainRoute.M_P3A3_MainRoute"));
	VolleyBadge->SetStaticMesh(BadgeMesh.Object);
	VolleyBadge->SetMaterial(0, BadgeMaterial.Get());
	VolleyBadge->SetRelativeScale3D(FVector(0.50, 0.34, 0.22));
	VolleyBadge->SetRelativeLocation(FVector(17, 0, 57));
	VolleyBadge->SetVisibility(false);

	BubbleVisual = CreateDefaultSubobject<UMouseBubbleVisualComponent>(TEXT("Bubble Shell"));
	BubbleVisual->SetupAttachment(GetRootComponent());
	BubbleVisual->SetVisibility(false);
	HealthBar = CreateDefaultSubobject<UMouseWorldStatusComponent>(TEXT("Rat Health"));
	HealthBar->SetupAttachment(GetRootComponent());

	AIControllerClass =
		AMouseRatAIController::StaticClass();

	AutoPossessAI =
		EAutoPossessAI::PlacedInWorldOrSpawned;

	UCharacterMovementComponent* MovementComponent =
		GetCharacterMovement();

	MovementComponent->bOrientRotationToMovement = true;
	MovementComponent->bUseControllerDesiredRotation = false;
	MovementComponent->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
	MovementComponent->MaxWalkSpeed = 250.0f;
}


void AMouseRatCharacter::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps
) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(
		AMouseRatCharacter,
		CarriedFood
	);

	DOREPLIFETIME(
		AMouseRatCharacter,
		HomeNest
	);
	DOREPLIFETIME(AMouseRatCharacter, CarriedTool);
	DOREPLIFETIME(AMouseRatCharacter, bDismantlingTool);
	DOREPLIFETIME_CONDITION(AMouseRatCharacter, MaxHealth, COND_InitialOnly);
	DOREPLIFETIME(AMouseRatCharacter, Health);
	DOREPLIFETIME(AMouseRatCharacter, bBubbleWrapped);
	DOREPLIFETIME(AMouseRatCharacter, bBubbleCarried);
	DOREPLIFETIME(AMouseRatCharacter, bVolleyPreparing);
	DOREPLIFETIME(AMouseRatCharacter, LastBubbleDefender);
	DOREPLIFETIME(AMouseRatCharacter, LastBubbleTarget);
}


void AMouseRatCharacter::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RatVisual->Configure(RatDefinition ? RatDefinition->VisualProfile.Get() : nullptr);
}

void AMouseRatCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	RatVisual->Configure(RatDefinition ? RatDefinition->VisualProfile.Get() : nullptr);
	SpawnLocation = GetActorLocation();
}


void AMouseRatCharacter::SetHomeNest(
	AMouseRatNest* NewHomeNest
)
{
	if (!HasAuthority())
	{
		return;
	}

	if (HomeNest == NewHomeNest)
	{
		return;
	}

	HomeNest = NewHomeNest;

	ForceNetUpdate();
}


bool AMouseRatCharacter::IsWithinReachOfPoint(
	const FVector& Point,
	float ExtraReach
) const
{
	return IsWithinReachOfBounds(
		Point,
		FVector::ZeroVector,
		ExtraReach
	);
}


bool AMouseRatCharacter::IsFoodWithinPickupRange(
	const AMouseFoodActor* Food
) const
{
	if (!IsValid(Food))
	{
		return false;
	}

	FVector FoodBoundsOrigin;
	FVector FoodBoundsExtent;

	Food->GetActorBounds(
		true,
		FoodBoundsOrigin,
		FoodBoundsExtent,
		false
	);

	// Food meshes may be configured without collision. Their visual bounds are
	// still the best available representation of the food's physical extent.
	if (FoodBoundsExtent.IsNearlyZero())
	{
		Food->GetActorBounds(
			false,
			FoodBoundsOrigin,
			FoodBoundsExtent,
			false
		);
	}

	return IsWithinReachOfBounds(
		FoodBoundsOrigin,
		FoodBoundsExtent,
		PickupReach
	);
}


bool AMouseRatCharacter::IsWithinReachOfBounds(
	const FVector& BoundsOrigin,
	const FVector& BoundsExtent,
	float ExtraReach
) const
{
	const UCapsuleComponent* Capsule = GetCapsuleComponent();

	const FVector CapsuleCenter = Capsule
		? Capsule->GetComponentLocation()
		: GetActorLocation();

	const FVector CapsuleAxis = Capsule
		? Capsule->GetUpVector()
		: FVector::UpVector;

	const float CapsuleRadius = Capsule
		? Capsule->GetScaledCapsuleRadius()
		: 0.0f;

	const float CapsuleHalfHeight = Capsule
		? Capsule->GetScaledCapsuleHalfHeight()
		: 0.0f;

	const float CapsuleSegmentHalfLength = FMath::Max(
		0.0f,
		CapsuleHalfHeight - CapsuleRadius
	);

	const FVector SafeBoundsExtent(
		FMath::Max(0.0f, BoundsExtent.X),
		FMath::Max(0.0f, BoundsExtent.Y),
		FMath::Max(0.0f, BoundsExtent.Z)
	);

	const FVector BoundsMin = BoundsOrigin - SafeBoundsExtent;
	const FVector BoundsMax = BoundsOrigin + SafeBoundsExtent;
	const float TotalReach =
		CapsuleRadius + FMath::Max(0.0f, ExtraReach);

	return GetSquaredDistanceFromSegmentToBounds(
		CapsuleCenter - CapsuleAxis * CapsuleSegmentHalfLength,
		CapsuleCenter + CapsuleAxis * CapsuleSegmentHalfLength,
		BoundsMin,
		BoundsMax
	) <= FMath::Square(TotalReach);
}


bool AMouseRatCharacter::TryPickupFood(
	AMouseFoodActor* Food
)
{
	if (!HasAuthority())
	{
		return false;
	}

	if (!IsValid(Food))
	{
		return false;
	}

	if (bCaptureInProgress || IsValid(CarriedFood) || IsValid(CarriedTool))
	{
		return false;
	}

	if (!CarryPoint)
	{
		return false;
	}

	if (!Food->IsAvailableForRat())
	{
		return false;
	}

	if (!IsFoodWithinPickupRange(Food))
	{
		return false;
	}

	CarriedFood = Food;
	if (!Food->TryClaim(*this))
	{
		CarriedFood = nullptr;
		return false;
	}

	ForceNetUpdate();
	Food->ForceNetUpdate();

	UE_LOG(
		LogMouseMouse,
		Log,
		TEXT("Rat '%s' picked up food '%s'."),
		*GetNameSafe(this),
		*GetNameSafe(Food)
	);

	return true;
}

bool AMouseRatCharacter::TryStealTool(AMouseDeployableCaptureTool& Tool, uint32 ExpectedRevision)
{
	if (!HasAuthority() || bCaptureInProgress || !bDismantlingTool || IsExternalMovementActive() ||
		!RatDefinition || !RatDefinition->ToolTheft.bEnabled || GetWorld()->GetTimeSeconds() < ToolTheftCooldownEnd ||
		IsValid(CarriedFood) || IsValid(CarriedTool) || !CarryPoint || Tool.GetWorld() != GetWorld() ||
		Tool.GetStateRevision() != ExpectedRevision || !Tool.IsStealableByRat() || !Tool.CanRatOperateAt(*this, GetActorLocation()))
	{
		return false;
	}

	CarriedTool = &Tool;
	if (!Tool.TryClaim(*this))
	{
		CarriedTool = nullptr;
		return false;
	}
	SetDismantlingTool(false);
	ForceNetUpdate();
	UE_LOG(LogMouseMouse, Log, TEXT("Rat '%s' stole trap '%s'."), *GetNameSafe(this), *GetNameSafe(&Tool));
	return true;
}

void AMouseRatCharacter::SetDismantlingTool(bool bDismantling)
{
	if (HasAuthority() && bDismantlingTool != bDismantling)
	{
		bDismantlingTool = bDismantling;
		OnRep_DismantlingTool();
		ForceNetUpdate();
	}
}

void AMouseRatCharacter::OnRep_DismantlingTool()
{
	DismantleIndicator->SetHiddenInGame(!bDismantlingTool);
}

void AMouseRatCharacter::DropCarriedTool()
{
	if (IsValid(CarriedTool))
	{
		CarriedTool->TryRelease(*this);
	}
}

void AMouseRatCharacter::DropCarriedPickups()
{
	DropCarriedTool();
	if (IsValid(CarriedFood))
	{
		CarriedFood->TryRelease(*this);
	}
}

void AMouseRatCharacter::ForgetCarriedPickup(const AMousePickupActor* Pickup)
{
	if (CarriedTool == Pickup)
	{
		CarriedTool = nullptr;
		const float Cooldown = RatDefinition ? RatDefinition->ToolTheft.Cooldown : 0.0f;
		ToolTheftCooldownEnd = GetWorld()->GetTimeSeconds() + Cooldown;
		ForceNetUpdate();
	}
	else if (CarriedFood == Pickup)
	{
		CarriedFood = nullptr;
		ForceNetUpdate();
	}
}

void AMouseRatCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(BubbleExpiryTimer);
	GetWorldTimerManager().ClearTimer(BubbleDefeatTimer);
	if (HasAuthority() && (EndPlayReason == EEndPlayReason::Destroyed || EndPlayReason == EEndPlayReason::RemovedFromWorld))
	{
		DropCarriedPickups();
	}
	Super::EndPlay(EndPlayReason);
}


bool AMouseRatCharacter::TryDepositCarriedFood()
{
	if (!HasAuthority())
	{
		return false;
	}

	AMouseFoodActor* FoodToDeposit = CarriedFood;

	if (!IsValid(FoodToDeposit))
	{
		if (CarriedFood)
		{
			CarriedFood = nullptr;
			ForceNetUpdate();
		}

		return false;
	}

	// A stale carry reference must not let this rat deposit somebody else's food.
	if (FoodToDeposit->GetHolder() != this)
	{
		CarriedFood = nullptr;
		ForceNetUpdate();

		UE_LOG(
			LogMouseMouse,
			Warning,
			TEXT("Rat '%s' cleared an invalid carried-food reference '%s'."),
			*GetNameSafe(this),
			*GetNameSafe(FoodToDeposit)
		);

		return false;
	}

	if (!IsValid(HomeNest))
	{
		return false;
	}

	if (!IsWithinReachOfPoint(
		HomeNest->GetDepositLocation(),
		AMouseRatNest::DepositDistance
	))
	{
		return false;
	}

	if (!HomeNest->TryStoreFood(this, FoodToDeposit))
	{
		return false;
	}

	CarriedFood = nullptr;

	ForceNetUpdate();

	return true;
}


bool AMouseRatCharacter::ApplyExternalHorizontalVelocityChange(const FVector& VelocityChange,
	float MaxSpeed, float RecoverySeconds)
{
	const FVector HorizontalChange(VelocityChange.X, VelocityChange.Y, 0.0);
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!HasAuthority() || bCaptureInProgress || Health <= 0.0f || IsActorBeingDestroyed() || HorizontalChange.ContainsNaN() ||
		HorizontalChange.IsNearlyZero() || !FMath::IsFinite(MaxSpeed) || MaxSpeed <= 0.0f ||
		!FMath::IsFinite(RecoverySeconds) || RecoverySeconds <= 0.0f || !Movement->IsActive() ||
		Movement->MovementMode == MOVE_None)
	{
		return false;
	}

	const bool bWasExternallyControlled = IsExternalMovementActive();
	ExternalMovementEndTime = FMath::Max(ExternalMovementEndTime, GetWorld()->GetTimeSeconds() + RecoverySeconds);
	if (!bWasExternallyControlled)
	{
		DropCarriedTool();
		if (AMouseRatAIController* AI = Cast<AMouseRatAIController>(GetController()))
		{
			AI->InterruptForExternalMovement();
		}
	}

	const FVector HorizontalVelocity(Movement->Velocity.X, Movement->Velocity.Y, 0.0);
	const FVector Result = (HorizontalVelocity + HorizontalChange).GetClampedToMaxSize(MaxSpeed);
	Movement->Velocity = FVector(Result.X, Result.Y, Movement->Velocity.Z);
	return true;
}

bool AMouseRatCharacter::IsExternalMovementActive() const
{
	return bBubbleWrapped || bImpactFlight || PendingBubbleDefeat.IsSet() || GetWorld()->GetTimeSeconds() < ExternalMovementEndTime;
}

bool AMouseRatCharacter::TryCapture()
{
	return TryCapture(FRatCaptureContext());
}

bool AMouseRatCharacter::TryCapture(const FRatCaptureContext& Context)
{
	return Health > 0.0f && !PendingBubbleDefeat.IsSet() && CommitCapture(Context);
}

bool AMouseRatCharacter::CommitCapture(const FRatCaptureContext& Context, int32 LockedImpactRoundId)
{
	const auto CanCommitLifeState = [this, &Context]()
	{
		return Context.LifeState != ERatCapturedLifeState::Alive || MeetsLiveCaptureHealthRequirement();
	};
	if (!HasAuthority() ||
		bCaptureInProgress ||
		IsActorBeingDestroyed() ||
		!CanCommitLifeState())
	{
		return false;
	}
	if (!IsValid(RatCardClass.Get()) || RatCardClass->HasAnyClassFlags(CLASS_Abstract) ||
		!IsValid(RatDefinition))
	{
		UE_LOG(LogMouseMouse, Warning, TEXT("Capture rejected for '%s': invalid RatCardClass or RatDefinition."),
			*GetNameSafe(this));
		return false;
	}
	if (!IsValid(CapturedRatClass.Get()) || CapturedRatClass->HasAnyClassFlags(CLASS_Abstract) || !Context.IsValid())
	{
		UE_LOG(LogMouseMouse, Warning, TEXT("Capture rejected for '%s': invalid body class or capture context."),
			*GetNameSafe(this));
		return false;
	}
	if (RatDefinition->RatId.IsNone())
	{
		UE_LOG(LogMouseMouse, Warning, TEXT("Capture rejected for '%s': RatDefinition has an empty RatId."),
			*GetNameSafe(this));
		return false;
	}

	UWorld* World = GetWorld();

	if (!World)
	{
		return false;
	}

	AMouseMouseGameState* MouseGameState = World->GetGameState<AMouseMouseGameState>();
	const auto CanCommitInRound = [MouseGameState, LockedImpactRoundId]()
	{
		if (!IsValid(MouseGameState))
		{
			return false;
		}
		const FMouseRoundState Round = MouseGameState->GetRoundState();
		// A lethal contact was accepted before the last card ended the round.
		if (LockedImpactRoundId != INDEX_NONE)
		{
			return Round.RoundId == LockedImpactRoundId &&
				(Round.Phase == ERoundPhase::InProgress || Round.Phase == ERoundPhase::Succeeded);
		}
		return Round.Phase == ERoundPhase::InProgress;
	};
	if (!IsValid(World->GetAuthGameMode<AMouseMouseGameMode>()) || !CanCommitInRound())
	{
		return false;
	}
	const int32 CaptureRoundId = MouseGameState->GetRoundState().RoundId;

	bCaptureInProgress = true;

	const FRotator Rotation = GetActorRotation();
	const FTransform CardTransform(Rotation, GetActorLocation() + Rotation.RotateVector(CapturedCardOffset));
	const FTransform BodyTransform(Rotation, GetActorLocation() + Rotation.RotateVector(CapturedBodyOffset));
	FActorSpawnParameters Spawn;
	Spawn.bDeferConstruction = true;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Spawn.TransformScaleMethod = ESpawnActorScaleMethod::MultiplyWithRoot;
	Spawn.CustomPreSpawnInitalization = [](AActor* Actor)
	{
		AMousePickupActor* Pickup = CastChecked<AMousePickupActor>(Actor);
		Pickup->bCapturePending = true;
		Pickup->SetActorEnableCollision(false);
	};
	AMouseRatCardActor* RatCard = World->SpawnActor<AMouseRatCardActor>(RatCardClass, CardTransform, Spawn);
	AMouseCapturedRatActor* Body = World->SpawnActor<AMouseCapturedRatActor>(CapturedRatClass, BodyTransform, Spawn);
	const auto Abort = [this, RatCard, Body]()
	{
		if (IsValid(RatCard)) { RatCard->Destroy(); }
		if (IsValid(Body)) { Body->Destroy(); }
		bCaptureInProgress = false;
		return false;
	};

	if (!IsValid(RatCard) || !IsValid(Body) || !RatCard->InitializeWildCapture(RatDefinition, CaptureRoundId))
	{
		return Abort();
	}
	const FRatCardInstance CardInstance = RatCard->GetCardInstance();
	FCapturedRatBodyData BodyData;
	BodyData.SourceCardInstanceId = CardInstance.InstanceId;
	BodyData.RatId = CardInstance.RatId;
	BodyData.VariationSeed = CardInstance.VariationSeed;
	BodyData.CaptureMethod = Context.CaptureMethod;
	BodyData.DefeatMethod = Context.DefeatMethod;
	BodyData.RewardMultiplier = Context.RewardMultiplier;
	BodyData.BodyMassKg = RatDefinition->DefaultBodyMassKg;
	BodyData.TraitTags = RatDefinition->DefaultBodyTraitTags;
	if (!Body->InitializeCaptureBody(BodyData, Context.LifeState))
	{
		return Abort();
	}

	RatCard->FinishSpawning(CardTransform, false, nullptr, Spawn.TransformScaleMethod);
	if (!IsValid(RatCard) || !IsValid(Body))
	{
		return Abort();
	}
	Body->RatVisual->Configure(RatVisual->Profile);
	Body->FinishSpawning(BodyTransform, false, nullptr, Spawn.TransformScaleMethod);
	if (!IsValid(RatCard) || !IsValid(Body) || !CanCommitInRound() || !CanCommitLifeState() ||
		MouseGameState->GetRoundState().RoundId != CaptureRoundId)
	{
		return Abort();
	}

	// Commit both gates before refreshing collision, which can generate overlap callbacks.
	RatCard->bCapturePending = false;
	Body->bCapturePending = false;
	RatCard->ApplyHolderState();
	Body->ApplyHolderState();
	RatCard->ForceNetUpdate();
	Body->ForceNetUpdate();

	ClearBubble();
	FinishImpactFlight();
	if (Context.HasBubbleResidue())
	{
		Body->ShowBubbleResidue();
	}
	DropCarriedPickups();

	if (AAIController* AIController =
		Cast<AAIController>(GetController()))
	{
		AIController->StopMovement();
	}

	Destroy();

	return true;
}
