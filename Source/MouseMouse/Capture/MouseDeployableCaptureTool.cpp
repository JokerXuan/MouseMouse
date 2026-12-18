// Fill out your copyright notice in the Description page of Project Settings.

#include "Capture/MouseDeployableCaptureTool.h"

#include "Capture/RatCaptureAreaComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "MouseMouseCharacter.h"
#include "Net/UnrealNetwork.h"
#include "Rat/MouseRatCharacter.h"

AMouseDeployableCaptureTool::AMouseDeployableCaptureTool()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	CaptureArea = CreateDefaultSubobject<URatCaptureAreaComponent>(
		TEXT("Capture Area")
	);

	CaptureArea->SetupAttachment(GetRootComponent());

	// RatCaptureAreaComponent remains enabled by default for existing uses.
	// This tool always begins disabled and is enabled only by Armed on the server.
	CaptureArea->SetGenerateOverlapEvents(false);
	CaptureArea->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	CaptureArea->OnRatCaptured.AddDynamic(
		this,
		&AMouseDeployableCaptureTool::HandleRatCaptured
	);
}

bool AMouseDeployableCaptureTool::CanSlideFromWind() const
{
	return HasAuthority() && bAllowWindSlide && WindSlideResponse > 0.0f && !GetHolder() &&
		CanBePickedUp() && Mesh && Mesh->GetMobility() == EComponentMobility::Movable &&
		(ToolState == ECaptureToolState::Arming || ToolState == ECaptureToolState::Armed ||
		 ToolState == ECaptureToolState::Triggered);
}

void AMouseDeployableCaptureTool::ApplyWindSlide(const FVector& VelocityChange, float MaxSpeed)
{
	if (!CanSlideFromWind() || MaxSpeed <= 0.0f || VelocityChange.IsNearlyZero())
	{
		return;
	}
	const FVector HorizontalChange(VelocityChange.X, VelocityChange.Y, 0.0f);
	WindSlideVelocity = (WindSlideVelocity + HorizontalChange * WindSlideResponse).GetClampedToMaxSize(MaxSpeed);
	SetActorTickEnabled(true);
}

void AMouseDeployableCaptureTool::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!CanSlideFromWind() || WindSlideVelocity.IsNearlyZero())
	{
		StopWindSlide();
		return;
	}

	const FVector Start = GetActorLocation();
	const FVector Destination = Start + WindSlideVelocity * FMath::Min(DeltaSeconds, 0.05f);
	const float GroundOffset = GetPlacementGroundOffset();
	FCollisionObjectQueryParams GroundTypes;
	GroundTypes.AddObjectTypesToQuery(ECC_WorldStatic);
	GroundTypes.AddObjectTypesToQuery(ECC_WorldDynamic);
	const FCollisionQueryParams FloorQuery(SCENE_QUERY_STAT(WindToolFloor), false, this);
	FHitResult Floor;
	const FVector ExpectedFloor = Destination - FVector::UpVector * GroundOffset;
	if (!GetWorld()->LineTraceSingleByObjectType(Floor, ExpectedFloor + FVector(0, 0, 18),
		ExpectedFloor - FVector(0, 0, 28), GroundTypes, FloorQuery) ||
		Floor.ImpactNormal.Z < FMath::Cos(FMath::DegreesToRadians(MaxGroundSlopeAngle)))
	{
		StopWindSlide();
		return;
	}

	FHitResult Hit;
	SetActorLocation(FVector(Destination.X, Destination.Y, Floor.ImpactPoint.Z + GroundOffset), true, &Hit);
	if (Hit.IsValidBlockingHit() || !CanSlideFromWind())
	{
		StopWindSlide();
		return;
	}

	WindSlideVelocity = WindSlideVelocity.GetSafeNormal() *
		FMath::Max(0.0, WindSlideVelocity.Size() - FMath::Max(1.0f, WindSlideBraking) * DeltaSeconds);
}

void AMouseDeployableCaptureTool::StopWindSlide()
{
	WindSlideVelocity = FVector::ZeroVector;
	SetActorTickEnabled(false);
}

void AMouseDeployableCaptureTool::BeginPlay()
{
	Super::BeginPlay();

	if (!HasAuthority())
	{
		ApplyToolState();

		return;
	}

	if (IsValid(GetHolder()))
	{
		SetToolState(ECaptureToolState::Held);

		return;
	}

	// A world pickup is inert until a player explicitly deploys it.
	SetToolState(ECaptureToolState::Inactive);
}

void AMouseDeployableCaptureTool::EndPlay(
	const EEndPlayReason::Type EndPlayReason
)
{
	ClearArmingTimer();
	EndLocalPrimaryUse();

	Super::EndPlay(EndPlayReason);
}

void AMouseDeployableCaptureTool::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps
) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(
		AMouseDeployableCaptureTool,
		ToolState
	);
}

void AMouseDeployableCaptureTool::OnHolderChanged(
	ACharacter* OldHolder,
	ACharacter* NewHolder
)
{
	if (!HasAuthority())
	{
		return;
	}

	if (IsValid(NewHolder))
	{
		ClearArmingTimer();
		SetToolState(ECaptureToolState::Held);

		return;
	}

	if (OldHolder &&
		NewHolder == nullptr)
	{
		ClearArmingTimer();
		SetToolState(ECaptureToolState::Inactive);
	}
}

bool AMouseDeployableCaptureTool::ShouldSimulatePhysicsWhenUnheld() const
{
	return ToolState == ECaptureToolState::Inactive;
}

void AMouseDeployableCaptureTool::SetToolState(
	ECaptureToolState NewState
)
{
	if (!HasAuthority())
	{
		return;
	}

	if (ToolState != NewState)
	{
		++StateRevision;
		ToolState = NewState;
		if (!CanSlideFromWind())
		{
			StopWindSlide();
		}
	}

	// OnRep normally runs on clients, so the server applies it manually.
	ApplyToolState();

	ForceNetUpdate();
}

bool AMouseDeployableCaptureTool::IsStealableByRat() const
{
	return HasAuthority() && !IsActorBeingDestroyed() && IsArmed() && !GetHolder() && !GetOwner() &&
		CanBePickedUp() && CaptureArea->IsCaptureEnabled() &&
		CaptureArea->CaptureContext.LifeState == ERatCapturedLifeState::Dead &&
		CaptureArea->CaptureContext.CaptureMethod.MatchesTagExact(
			FGameplayTag::RequestGameplayTag(FName(TEXT("Capture.Method.Trap"))));
}

bool AMouseDeployableCaptureTool::CanRatOperateAt(const AMouseRatCharacter& Rat, const FVector& CapsuleCenter) const
{
	const FVector Local = CaptureArea->GetComponentQuat().UnrotateVector(CapsuleCenter - CaptureArea->GetComponentLocation());
	const FVector Extent = CaptureArea->GetScaledBoxExtent();
	const float Radius = Rat.GetCapsuleComponent()->GetScaledCapsuleRadius();
	constexpr float SafetyClearance = 6.0f;
	if (FMath::Abs(Local.Y) <= Extent.Y + Radius + SafetyClearance &&
		Local.X >= -Extent.X - Radius - SafetyClearance)
	{
		return false;
	}

	const FBox Bounds = Mesh->Bounds.GetBox();
	const FVector Closest = Bounds.GetClosestPointTo(CapsuleCenter);
	// Leave room for the path follower's stopping tolerance at diagonal positions.
	constexpr float OperateReach = 85.0f;
	const float HalfHeight = Rat.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (FVector::DistSquared2D(Closest, CapsuleCenter) > FMath::Square(Radius + OperateReach) ||
		FMath::Abs(Closest.Z - CapsuleCenter.Z) > HalfHeight + 25.0f)
	{
		return false;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(RatDismantleReach), false, this);
	Params.AddIgnoredActor(&Rat);
	return !GetWorld()->LineTraceTestByChannel(CapsuleCenter, Closest, ECC_Visibility, Params);
}

void AMouseDeployableCaptureTool::OnPlaced(AMouseMouseCharacter& Deployer)
{
	StartArming();
}

void AMouseDeployableCaptureTool::StartArming()
{
	if (!HasAuthority())
	{
		return;
	}

	ClearArmingTimer();

	if (IsValid(GetHolder()))
	{
		SetToolState(ECaptureToolState::Held);

		return;
	}

	if (ArmDelay <= 0.0f)
	{
		SetToolState(ECaptureToolState::Armed);

		return;
	}

	SetToolState(ECaptureToolState::Arming);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			ArmingTimerHandle,
			this,
			&AMouseDeployableCaptureTool::FinishArming,
			ArmDelay,
			false
		);
	}
}

void AMouseDeployableCaptureTool::FinishArming()
{
	if (!HasAuthority() ||
		ToolState != ECaptureToolState::Arming ||
		IsValid(GetHolder()))
	{
		return;
	}

	ClearArmingTimer();
	SetToolState(ECaptureToolState::Armed);
}

void AMouseDeployableCaptureTool::ApplyToolState()
{
	if (CaptureArea)
	{
		if (HasAuthority())
		{
			CaptureArea->SetCaptureEnabled(
				ToolState == ECaptureToolState::Armed
			);
		}
		else
		{
			// Clients only receive the replicated state and presentation. They do
			// not perform capture overlap queries or influence server gameplay.
			CaptureArea->SetGenerateOverlapEvents(false);
			CaptureArea->SetCollisionEnabled(
				ECollisionEnabled::NoCollision
			);
		}
	}

	// HolderCharacter and ToolState replicate independently. Reapplying the
	// holder state here makes either RepNotify order converge on the same
	// physics and collision result.
	ApplyHolderState();

	if (ToolState != ECaptureToolState::Held)
	{
		EndLocalPrimaryUse();
	}

	BP_OnToolStateChanged(ToolState);
}

void AMouseDeployableCaptureTool::OnRep_ToolState()
{
	ApplyToolState();
}

void AMouseDeployableCaptureTool::HandleRatCaptured()
{
	if (!HasAuthority() ||
		ToolState != ECaptureToolState::Armed)
	{
		return;
	}

	SetToolState(ECaptureToolState::Triggered);
}

void AMouseDeployableCaptureTool::ClearArmingTimer()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ArmingTimerHandle);
	}
}
