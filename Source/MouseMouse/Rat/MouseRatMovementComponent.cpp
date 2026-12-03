#include "Rat/MouseRatMovementComponent.h"

#include "Rat/MouseRatCharacter.h"

void UMouseRatMovementComponent::ApplyVelocityBraking(float DeltaTime, float Friction, float BrakingDeceleration)
{
	const AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(CharacterOwner);
	if (Rat && Rat->IsExternalMovementActive())
	{
		// Lower braking while external pulses control movement so the rat
		// keeps moving between pulses and slows when the wind stops.
		Friction = FMath::Min(Friction, 2.5f);
		BrakingDeceleration = FMath::Min(BrakingDeceleration, 650.0f);
	}
	Super::ApplyVelocityBraking(DeltaTime, Friction, BrakingDeceleration);
}
