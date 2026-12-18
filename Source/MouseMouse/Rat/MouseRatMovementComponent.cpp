#include "Rat/MouseRatMovementComponent.h"

#include "Rat/MouseRatCharacter.h"
#include "Items/Tools/MouseDeflectableFlight.h"

void UMouseRatMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	if (AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(CharacterOwner); Rat && Rat->HasAuthority())
	{
		Rat->UpdateBubbleFlightContact();
		if (Rat->IsVolleyRat() && Rat->GetHealth() > 0.f)
		{
			UMouseDeflectableFlight::CheckIncomingPhysics(*Rat, DeltaTime);
		}
	}
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

void UMouseRatMovementComponent::ApplyVelocityBraking(float DeltaTime, float Friction, float BrakingDeceleration)
{
	const AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(CharacterOwner);
	if (Rat && (Rat->IsBubbleWrapped() || Rat->bImpactFlight) && IsFalling())
	{
		// PhysFalling calculates lateral velocity separately from gravity.
		Friction = FMath::Max(Friction, BubbleAirBrakingFriction);
	}
	else if (Rat && Rat->IsExternalMovementActive())
	{
		// Lower braking while external pulses control movement so the rat
		// keeps moving between pulses and slows when the wind stops.
		Friction = FMath::Min(Friction, 2.5f);
		BrakingDeceleration = FMath::Min(BrakingDeceleration, 650.0f);
	}
	Super::ApplyVelocityBraking(DeltaTime, Friction, BrakingDeceleration);
}

bool UMouseRatMovementComponent::MoveUpdatedComponentImpl(const FVector& Delta, const FQuat& NewRotation,
	bool bSweep, FHitResult* OutHit, ETeleportType Teleport)
{
	AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(CharacterOwner);
	const bool bTrackFlight = Rat && Rat->HasAuthority() && Rat->bImpactFlight && IsFalling() && UpdatedComponent &&
		Teleport == ETeleportType::None;
	if (bTrackFlight)
	{
		Rat->TrackBubbleHeight(UpdatedComponent->GetComponentLocation().Z);
	}
	const bool bMoved = Super::MoveUpdatedComponentImpl(Delta, NewRotation, bSweep, OutHit, Teleport);
	if (bTrackFlight && IsValid(Rat) && UpdatedComponent && Teleport == ETeleportType::None)
	{
		Rat->TrackBubbleHeight(UpdatedComponent->GetComponentLocation().Z);
	}
	return bMoved;
}

void UMouseRatMovementComponent::HandleImpact(const FHitResult& Hit, float TimeSlice, const FVector& MoveDelta)
{
	if (AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(CharacterOwner))
	{
		if (Rat->HandleBubbleFlightContact(Hit, Velocity))
		{
			return;
		}
		Rat->RecordBubbleImpact(Hit, Velocity, false);
	}
	Super::HandleImpact(Hit, TimeSlice, MoveDelta);
}

void UMouseRatMovementComponent::ProcessLanded(const FHitResult& Hit, float RemainingTime, int32 Iterations)
{
	if (AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(CharacterOwner); Rat && Rat->HasAuthority() && Rat->bImpactFlight)
	{
		// PhysFalling may accept the top of another capsule as a landing before HandleImpact.
		if (Rat->HandleBubbleFlightContact(Hit, Velocity))
		{
			return;
		}
		Rat->RecordBubbleImpact(Hit, Velocity, true);
		Rat->FinishImpactFlight();
	}
	if (AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(CharacterOwner))
	{
		Rat->bAwaitingImpactLanding = false;
	}
	Super::ProcessLanded(Hit, RemainingTime, Iterations);
}
