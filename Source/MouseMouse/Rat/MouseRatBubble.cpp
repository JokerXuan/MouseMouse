#include "Rat/MouseRatCharacter.h"

#include "Capture/RatCaptureAreaComponent.h"
#include "Components/CapsuleComponent.h"
#include "Core/MouseMouseGameState.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interaction/MouseInteractionComponent.h"
#include "Items/Tools/MouseBubbleVisualComponent.h"
#include "Items/Tools/MouseDeflectableFlight.h"
#include "Items/Tools/MousePackedPropShell.h"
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
	ResetVolleyBadge();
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

bool AMouseRatCharacter::TryWrapInBubble(APawn* Source)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!bCanBeBubbleWrapped || IsVolleyRat() || bBubbleWrapped || !CanBeginBubbleCapture() ||
		!Movement->IsActive() || Movement->MovementMode == MOVE_None)
	{
		return false;
	}

	const float Duration = FMath::Max(0.25f, BubbleDuration);
	BubbleCarrier = AMousePackedPropShell::WrapRat(*this, Duration);
	if (!BubbleCarrier.IsValid())
	{
		return false;
	}
	bBubbleWrapped = true;
	FinishImpactFlight();
	SetInstigator(Source);
	DropCarriedTool();
	if (AMouseRatAIController* AI = Cast<AMouseRatAIController>(GetController()))
	{
		AI->InterruptForExternalMovement();
	}
	Movement->StopMovementImmediately();
	Movement->SetMovementMode(MOVE_Flying);
	GetWorldTimerManager().SetTimer(BubbleExpiryTimer, this, &ThisClass::ExpireBubble, Duration);
	OnRep_BubbleWrapped();
	ForceNetUpdate();
	return true;
}

void AMouseRatCharacter::Interact_Implementation(AActor* Interactor)
{
	AMouseMouseCharacter* Player = Cast<AMouseMouseCharacter>(Interactor);
	if (!Player || !Player->GetController() || Player->GetWorld() != GetWorld() ||
		!bBubbleWrapped || bBubbleCarried || !BubbleCarrier.IsValid() || !CanBeginBubbleCapture())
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
		Player->TryPickupActor(BubbleCarrier.Get());
	}
}

bool AMouseRatCharacter::CanReceiveExternalLaunch() const
{
	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	return CanBeginBubbleCapture() && !bBubbleCarried && Movement->IsActive() && Movement->MovementMode != MOVE_None;
}

bool AMouseRatCharacter::ApplyExternalLaunch(const FVector& Velocity, APawn* Deployer)
{
	if (!CanReceiveExternalLaunch() || Velocity.ContainsNaN() || Velocity.IsNearlyZero())
	{
		return false;
	}
	DropCarriedTool();
	if (AMouseRatAIController* AI = Cast<AMouseRatAIController>(GetController()))
	{
		AI->InterruptForExternalMovement();
	}
	// A pad takes attribution, but an airborne return to the plate is still the same flight.
	ClearFlightContact();
	SetInstigator(Deployer);
	StartImpactFlight(Velocity, ERatFlightSource::LaunchPad);
	ForceNetUpdate();
	return true;
}

bool AMouseRatCharacter::ApplyBubbleWind(const FVector& VelocityChange, APawn* Source)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!bBubbleWrapped || !CanReceiveExternalLaunch() || VelocityChange.ContainsNaN() || VelocityChange.IsNearlyZero())
	{
		return false;
	}

	FVector Result = (Movement->Velocity + VelocityChange * BubbleWindResponse).GetClampedToMaxSize(BubbleMaxWindSpeed);
	if (!bImpactFlight && FMath::Abs(VelocityChange.Z) < 1.0 && !Result.IsNearlyZero())
	{
		Result.Z = FMath::Max(Result.Z, 125.0);
	}
	if (!bImpactFlight)
	{
		SetInstigator(Source);
	}
	StartImpactFlight(Result, ERatFlightSource::Wind);
	return true;
}

bool AMouseRatCharacter::ApplyVolleyWind(const FVector& VelocityChange, APawn* Source)
{
	if ((!IsVolleyRat() && !bImpactFlight) || !CanReceiveExternalLaunch() || VelocityChange.ContainsNaN() || VelocityChange.IsNearlyZero())
	{
		return false;
	}
	if (!bImpactFlight)
	{
		SetInstigator(Source);
		DropCarriedTool();
		if (AMouseRatAIController* AI = Cast<AMouseRatAIController>(GetController()))
		{
			AI->InterruptForExternalMovement();
		}
	}
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	FVector Result = (Movement->Velocity + VelocityChange).GetClampedToMaxSize(BubbleMaxWindSpeed);
	if (Movement->IsMovingOnGround())
	{
		Result.Z = FMath::Max(Result.Z, 110.0);
	}
	ExternalMovementEndTime = FMath::Max(ExternalMovementEndTime, GetWorld()->GetTimeSeconds() + 0.45);
	StartImpactFlight(Result, ERatFlightSource::Wind);
	return true;
}

void AMouseRatCharacter::SetBubbleCarried(bool bCarried)
{
	bBubbleCarried = bCarried;
	FinishImpactFlight();
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->SetMovementMode(bCarried ? MOVE_None : MOVE_Falling);
	OnRep_BubbleWrapped();
	ForceNetUpdate();
}

void AMouseRatCharacter::ReleaseBubbleCarry(const FVector& Velocity, APawn* Source)
{
	SetBubbleCarried(false);
	FHitResult Floor;
	if (!Velocity.IsNearlyZero() || !FindBubbleSupport(Floor))
	{
		// A held shell may already have expired. Begin at the actual release point,
		// even when the only acceleration from here on will be gravity.
		if (Source)
		{
			SetInstigator(Source);
		}
		StartImpactFlight(Velocity, ERatFlightSource::Bubble);
	}
	else if (bBubbleWrapped)
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	}
}

void AMouseRatCharacter::StartImpactFlight(const FVector& Velocity, ERatFlightSource Source)
{
	// A wind pulse or volley on an existing flight changes only its velocity.
	if (!bImpactFlight || Source == ERatFlightSource::LaunchPad)
	{
		FlightSource = Source;
	}
	if (!bImpactFlight)
	{
		bImpactFlight = true;
		bFlightHadBubble = bBubbleWrapped || Source == ERatFlightSource::Bubble;
		ResetBubbleHeight();
	}
	DeferredBubbleRedirect.Reset();
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	GetCharacterMovement()->Velocity = Velocity;
}

void AMouseRatCharacter::FinishImpactFlight()
{
	if (!bImpactFlight)
	{
		return;
	}
	bImpactFlight = false;
	bImpactDamageConsumed = false;
	FlightSource = ERatFlightSource::Bubble;
	SetInstigator(nullptr);
	bFlightHadBubble = false;
	ClearFlightContact();
	ResetBubbleHeight();
}

void AMouseRatCharacter::ClearFlightContact()
{
	LastBubbleDefender = nullptr;
	LastBubbleTarget = nullptr;
	if (AActor* Contact = IgnoredFlightContact.Get())
	{
		GetCapsuleComponent()->IgnoreActorWhenMoving(Contact, false);
	}
	IgnoredFlightContact.Reset();
	DeferredBubbleRedirect.Reset();
}

bool AMouseRatCharacter::FindBubbleSupport(FHitResult& Floor) const
{
	const FVector Location = GetActorLocation();
	const double Reach = GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 140.0;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BubbleRatSupport), false, this);
	Query.AddIgnoredActor(BubbleCarrier.Get());
	return GetWorld()->LineTraceSingleByChannel(Floor, Location, Location - FVector::UpVector * Reach,
		ECC_Pawn, Query) && !Cast<APawn>(Floor.GetActor()) && GetCharacterMovement()->IsWalkable(Floor);
}

void AMouseRatCharacter::UpdateGentleBubble(const FVector& Push, float DeltaSeconds)
{
	if (!bBubbleWrapped || bBubbleCarried || bImpactFlight)
	{
		return;
	}
	const FVector Location = GetActorLocation();
	const double HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FHitResult Floor;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!FindBubbleSupport(Floor))
	{
		StartImpactFlight(Movement->Velocity, ERatFlightSource::Bubble);
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextBubbleDriftTime)
	{
		BubbleDrift = FMath::VRand().GetSafeNormal2D() * BubbleDriftSpeed;
		NextBubbleDriftTime = Now + FMath::FRandRange(0.9, 1.8);
	}
	const double TargetZ = Floor.ImpactPoint.Z + HalfHeight + BubbleFloatHeight;
	FVector Desired = BubbleDrift + Push;
	Desired.Z = FMath::Clamp((TargetZ - Location.Z) * 2.4, -60.0, 60.0);
	Movement->SetMovementMode(MOVE_Flying);
	Movement->Velocity = FMath::VInterpTo(Movement->Velocity, Desired, DeltaSeconds, 5.0f);
}

void AMouseRatCharacter::RedirectBubbleFlight(const FVector& Velocity, AMouseRatCharacter* Defender, AMouseMouseCharacter* Target)
{
	if (AActor* Previous = IgnoredFlightContact.Get())
	{
		GetCapsuleComponent()->IgnoreActorWhenMoving(Previous, false);
	}
	LastBubbleDefender = Defender;
	LastBubbleTarget = Target;
	IgnoredFlightContact = Defender;
	IgnoreFlightContactUntil = GetWorld()->GetTimeSeconds() + 0.09;
	GetCapsuleComponent()->IgnoreActorWhenMoving(Defender, true);
	StartImpactFlight(Velocity, ERatFlightSource::Bubble);
	ForceNetUpdate();
}

bool AMouseRatCharacter::HandleBubbleFlightContact(const FHitResult& Hit, const FVector& Velocity)
{
	if (!HasAuthority() || !bImpactFlight || bBubbleCarried || !GetCharacterMovement()->IsFalling())
	{
		return false;
	}
	if (AMouseRatCharacter* Defender = Cast<AMouseRatCharacter>(Hit.GetActor()))
	{
		if (IgnoredFlightContact.Get() == Defender)
		{
			return true;
		}
		FMouseVolleyResult Result;
		if (Defender->TryVolleyFlight(*this, Velocity, Hit, Result))
		{
			RedirectBubbleFlight(Result.Velocity, Defender, Result.Target);
			DeferredBubbleRedirect = Result.Velocity;
			return true;
		}
	}
	else if (AMouseMouseCharacter* Player = Cast<AMouseMouseCharacter>(Hit.GetActor()); Player && LastBubbleDefender)
	{
		Player->ApplyVolleyKnockback(Velocity);
		LastBubbleDefender = nullptr;
		LastBubbleTarget = nullptr;
	}
	return false;
}

void AMouseRatCharacter::UpdateBubbleFlightContact()
{
	if (DeferredBubbleRedirect)
	{
		GetCharacterMovement()->Velocity = DeferredBubbleRedirect.GetValue();
		DeferredBubbleRedirect.Reset();
	}
	if (AActor* Contact = IgnoredFlightContact.Get(); Contact && GetWorld()->GetTimeSeconds() >= IgnoreFlightContactUntil &&
		!GetCapsuleComponent()->Bounds.GetBox().Intersect(Contact->GetComponentsBoundingBox()))
	{
		GetCapsuleComponent()->IgnoreActorWhenMoving(Contact, false);
		IgnoredFlightContact.Reset();
	}
}

void AMouseRatCharacter::RecordBubbleImpact(const FHitResult& Hit, const FVector& IncomingVelocity, bool bLanding)
{
	if (!bImpactFlight || bImpactDamageConsumed || bBubbleCarried || !CanBeginBubbleCapture() || !Hit.IsValidBlockingHit())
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

	// Consume only positive damage, before any shell/health callbacks can re-enter.
	bImpactDamageConsumed = true;
	const float Previous = Health;
	Health = FMath::Max(0.0f, Health - Impact.Damage);
	if (Health <= 0.0f)
	{
		// Lock the result now and spawn the paired pickups after the movement step.
		switch (FlightSource)
		{
		case ERatFlightSource::LaunchPad:
			PendingBubbleDefeat = FRatCaptureContext::LaunchPadImpact(Impact.Method, Impact.RewardMultiplier);
			break;
		case ERatFlightSource::Wind:
			PendingBubbleDefeat = FRatCaptureContext::WindImpact(Impact.Method, Impact.RewardMultiplier);
			break;
		case ERatFlightSource::Bubble:
			PendingBubbleDefeat = FRatCaptureContext::BubbleImpact(Impact.Method, Impact.RewardMultiplier);
			break;
		}
		PendingBubbleDefeat->bHadBubble = bFlightHadBubble;
		PendingBubbleDefeatRoundId = GetWorld()->GetGameState<AMouseMouseGameState>()->GetRoundState().RoundId;
		BubbleDefeatTimer = GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::ResolveBubbleDefeat);
	}
	else if (Previous > LiveCaptureHealthLimit && MeetsLiveCaptureHealthRequirement())
	{
		// Refresh the cage after CharacterMovement has finished updating overlaps.
		GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::RetryOverlappingLiveCaptureAreas);
	}
	ExternalMovementEndTime = GetWorld()->GetTimeSeconds() + BubbleStaggerSeconds;
	// ProcessLanded ends surviving flights after giving a defender first refusal.
	if (Health <= 0.0f)
	{
		FinishImpactFlight();
	}
	ClearBubble();
	OnRep_Health(Previous);
	ForceNetUpdate();

	UE_LOG(LogMouseMouse, Verbose, TEXT("Rat flight impact on '%s': %s damage %.1f HP %.1f height %.1f"),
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
		AMousePackedPropShell* Carrier = BubbleCarrier.Get();
		BubbleCarrier.Reset();
		if (IsValid(Carrier))
		{
			Carrier->Destroy();
		}
		if (GetCharacterMovement()->MovementMode == MOVE_Flying)
		{
			GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		}
		OnRep_BubbleWrapped();
		ForceNetUpdate();
	}
}

void AMouseRatCharacter::OnRep_BubbleWrapped()
{
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, bBubbleWrapped ? ECR_Block : UnwrappedVisibility);
	SetActorEnableCollision(!bBubbleCarried);
	BubbleVisual->SetVisibility(bBubbleWrapped);
}

void AMouseRatCharacter::RefreshBubbleVisibility(bool bVisible)
{
	BubbleVisual->SetVisibility(bBubbleWrapped && bVisible);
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
		const FText Prompt = bBubbleCarried ?
			(MeetsLiveCaptureHealthRequirement() ? LOCTEXT("CatchPrompt", "左键活捉") :
			LOCTEXT("CatchHealthRequirement", "活捉需要 10 HP 或以下")) : LOCTEXT("PickUpBubble", "E 拾取泡泡");
		Label = FText::Format(LOCTEXT("HealthWithCatchPrompt", "{0}\n{1}"), Label, Prompt);
	}
	HealthBar->ShowStatus(Label, Health / FMath::Max(MaxHealth, 1.0f), Seconds);
}

#undef LOCTEXT_NAMESPACE
