#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "MouseRatMovementComponent.generated.h"

/** Preserves external horizontal movement between gameplay pulses. */
UCLASS()
class MOUSEMOUSE_API UMouseRatMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

protected:
	virtual void ApplyVelocityBraking(float DeltaTime, float Friction, float BrakingDeceleration) override;
};
