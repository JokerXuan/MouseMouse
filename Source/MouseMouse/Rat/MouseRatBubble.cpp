#include "Rat/MouseRatCharacter.h"

#include "Capture/RatCaptureAreaComponent.h"
#include "Components/CapsuleComponent.h"
#include "Core/MouseMouseGameState.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interaction/MouseInteractionComponent.h"
#include "Items/Tools/MouseBubbleVisualComponent.h"
#include "MouseMouse.h"
#include "MouseMouseCharacter.h"
#include "Rat/MouseRatAIController.h"
#include "TimerManager.h"
#include "UI/MouseWorldStatusComponent.h"

#define LOCTEXT_NAMESPACE "MouseRatBubble"

void AMouseRatCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		MaxHealth = FMath::Max(1.0f, MaxHealth);
		Health = MaxHealth;
	}
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	UnwrappedVisibility = Capsule->GetCollisionResponseToChannel(ECC_Visibility);
	const float CapsuleSize = FMath::Max(Capsule->GetScaledCapsuleHalfHeight(), Capsule->GetScaledCapsuleRadius());
	BubbleVisual->Resize(CapsuleSize * 1.28f);
	const double HeightOffset = 26.0 / FMath::Max(0.05, FMath::Abs(GetActorScale3D().Z));
	HealthBar->SetRelativeLocation(FVector(0.0, 0.0, Capsule->GetUnscaledCapsuleHalfHeight() + HeightOffset));
	HealthBar->SetDrawSize(FVector2D(258.0, 90.0));
	OnRep_BubbleWrapped();
}

bool AMouseRatCharacter::CanBeginBubbleCapture() const
{
	if (!HasAuthority() || bCaptureInProgress || Health <= 0.0f || IsActorBeingDestroyed() || !GetWorld())
	{
		return false;
	}
	const AMouseMouseGameState* State = GetWorld()->GetGameState<AMouseMouseGameState>();
	return State && State->GetRoundState().Phase == ERoundPhase::InProgress;
}

bool AMouseRatCharacter::TryWrapInBubble()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!bCanBeBubbleWrapped || bBubbleWrapped || !CanBeginBubbleCapture() ||
		!Movement->IsActive() || Movement->MovementMode == MOVE_None)
	{
		return false;
	}

	bBubbleWrapped = true;
	ResetBubbleHeight();
	DropCarriedTool();
	if (AMouseRatAIController* AI = Cast<AMouseRatAIController>(GetController()))
	{
		AI->InterruptForExternalMovement();
	}
	Movement->StopMovementImmediately();
	Movement->SetMovementMode(MOVE_Falling);
	Movement->Velocity.Z = FMath::Max(0.0f, BubbleLiftSpeed);
	GetWorldTimerManager().SetTimer(BubbleExpiryTimer, this, &ThisClass::ExpireBubble, FMath::Max(0.25f, BubbleDuration));
	OnRep_BubbleWrapped();
	ForceNetUpdate();
	return true;
}

void AMouseRatCharacter::Interact_Implementation(AActor* Interactor)
{
	const AMouseMouseCharacter* Player = Cast<AMouseMouseCharacter>(Interactor);
	if (!Player || !Player->GetController() || Player->GetWorld() != GetWorld() ||
		!bBubbleWrapped || !CanBeginBubbleCapture())
	{
		return;
	}

	const FVector View = Player->GetPawnViewLocation();
	const UMouseInteractionComponent* Interaction = Player->GetInteractionComponent();
	if (!Interaction || !IsWithinReachOfPoint(View, Interaction->GetInteractionDistance()))
	{
		return;
	}

	FCollisionQueryParams Query(SCENE_QUERY_STAT(BubbleCatch), false, Player);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, View, GetActorLocation(), ECC_Visibility, Query) &&
		Hit.GetActor() == this)
	{
		TryCapture(FRatCaptureContext::BubbleCatch());
	}
}

bool AMouseRatCharacter::ApplyBubbleWind(const FVector& VelocityChange)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!bBubbleWrapped || !CanBeginBubbleCapture() || VelocityChange.ContainsNaN() ||
		!Movement->IsActive() || Movement->MovementMode == MOVE_None)
	{
		return false;
	}

	FVector Result = (Movement->Velocity + VelocityChange * BubbleWindResponse).GetClampedToMaxSize(BubbleMaxWindSpeed);
	if (Movement->IsMovingOnGround())
	{
		if (Result.Z > 0.0)
		{
			ResetBubbleHeight();
			Movement->SetMovementMode(MOVE_Falling);
		}
		else
		{
			Result.Z = 0.0;
		}
	}
	Movement->Velocity = Result;
	return true;
}

void AMouseRatCharacter::RecordBubbleImpact(const FHitResult& Hit, const FVector& IncomingVelocity, bool bLanding)
{
	if (!bBubbleWrapped || !CanBeginBubbleCapture() || !Hit.IsValidBlockingHit())
	{
		return;
	}
	const UPrimitiveComponent* Surface = Hit.GetComponent();
	if (!Surface || Surface->IsSimulatingPhysics() ||
		(Surface->GetCollisionObjectType() != ECC_WorldStatic && Surface->GetMobility() == EComponentMobility::Movable))
	{
		return;
	}

	const float FallHeight = FMath::Max(0.0, BubblePeakZ - GetActorLocation().Z);
	const FRatBubbleImpact Impact = BubbleImpactSettings.Evaluate(IncomingVelocity, Hit.ImpactNormal, bLanding, FallHeight);
	if (Impact.Damage <= 0.0f)
	{
		return;
	}

	const float Previous = Health;
	Health = FMath::Max(0.0f, Health - Impact.Damage);
	if (Health <= 0.0f)
	{
		// Lock the result now and spawn the paired pickups after the movement step.
		PendingBubbleDefeat = FRatCaptureContext::BubbleImpact(Impact.Method, Impact.RewardMultiplier);
		PendingBubbleDefeatRoundId = GetWorld()->GetGameState<AMouseMouseGameState>()->GetRoundState().RoundId;
		BubbleDefeatTimer = GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::ResolveBubbleDefeat);
	}
	else if (Previous > LiveCaptureHealthLimit && MeetsLiveCaptureHealthRequirement())
	{
		// Refresh the cage after CharacterMovement has finished updating overlaps.
		GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::RetryOverlappingLiveCaptureAreas);
	}
	ExternalMovementEndTime = GetWorld()->GetTimeSeconds() + BubbleStaggerSeconds;
	ClearBubble();
	OnRep_Health(Previous);
	ForceNetUpdate();

	UE_LOG(LogMouseMouse, Verbose, TEXT("Bubble impact on '%s': %s damage %.1f HP %.1f height %.1f"),
		*GetNameSafe(this), *UEnum::GetValueAsString(Impact.Method), Impact.Damage, Health, FallHeight);
}

void AMouseRatCharacter::RetryOverlappingLiveCaptureAreas()
{
	if (!HasAuthority() || IsActorBeingDestroyed() || !MeetsLiveCaptureHealthRequirement())
	{
		return;
	}

	TArray<UPrimitiveComponent*> Overlaps;
	GetOverlappingComponents(Overlaps);
	for (UPrimitiveComponent* Component : Overlaps)
	{
		if (URatCaptureAreaComponent* Area = Cast<URatCaptureAreaComponent>(Component); IsValid(Area))
		{
			Area->RetryLiveCapture(*this);
			if (IsActorBeingDestroyed())
			{
				return;
			}
		}
	}
}

void AMouseRatCharacter::ResolveBubbleDefeat()
{
	if (PendingBubbleDefeat.IsSet())
	{
		CommitCapture(PendingBubbleDefeat.GetValue(), PendingBubbleDefeatRoundId);
	}
}

void AMouseRatCharacter::TrackBubbleHeight(double LocationZ)
{
	BubblePeakZ = FMath::Max(BubblePeakZ, LocationZ);
}

void AMouseRatCharacter::ResetBubbleHeight()
{
	BubblePeakZ = GetActorLocation().Z;
}

void AMouseRatCharacter::ExpireBubble()
{
	ClearBubble();
}

void AMouseRatCharacter::ClearBubble()
{
	if (bBubbleWrapped)
	{
		bBubbleWrapped = false;
		GetWorldTimerManager().ClearTimer(BubbleExpiryTimer);
		OnRep_BubbleWrapped();
		ForceNetUpdate();
	}
}

void AMouseRatCharacter::OnRep_BubbleWrapped()
{
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, bBubbleWrapped ? ECR_Block : UnwrappedVisibility);
	BubbleVisual->SetVisibility(bBubbleWrapped);
}

void AMouseRatCharacter::OnRep_Health(float PreviousHealth)
{
	if (Health < PreviousHealth)
	{
		ShowHealthBar(1.6f);
	}
}

void AMouseRatCharacter::ShowHealthBar(float Seconds)
{
	FText Label = FText::Format(LOCTEXT("Health", "{0} HP"), FText::AsNumber(FMath::CeilToInt(Health)));
	if (bBubbleWrapped && Health > 0.0f)
	{
		const FText Prompt = MeetsLiveCaptureHealthRequirement() ? LOCTEXT("CatchPrompt", "E 活捉") :
			FText::Format(LOCTEXT("CatchHealthRequirement", "活捉需要 {0} HP 或以下"), FText::AsNumber(LiveCaptureHealthLimit));
		Label = FText::Format(LOCTEXT("HealthWithCatchPrompt", "{0}\n{1}"), Label, Prompt);
	}
	HealthBar->ShowStatus(Label, Health / FMath::Max(MaxHealth, 1.0f), Seconds);
}

#undef LOCTEXT_NAMESPACE
