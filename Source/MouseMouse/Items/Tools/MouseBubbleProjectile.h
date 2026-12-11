#pragma once

#include "GameFramework/Actor.h"
#include "MouseBubbleProjectile.generated.h"

class UMouseBubbleVisualComponent;
class UMouseDeflectableFlight;
class USphereComponent;

UCLASS()
class MOUSEMOUSE_API AMouseBubbleProjectile : public AActor
{
	GENERATED_BODY()

public:
	AMouseBubbleProjectile();
	void ConfigureShot(const FVector& Direction, float Speed, float Lifetime);
	void ApplyWind(const FVector& VelocityChange);

	static constexpr float CollisionRadius = 9.0f;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, Category = "Bubble|Props", meta = (ClampMin = "0"))
	float PackablePropMass = 35.0f;

	UPROPERTY(EditAnywhere, Category = "Bubble|Props", meta = (ClampMin = "0.25"))
	float PackedPropDuration = 12.0f;

private:
	UFUNCTION()
	void OnFlightStopped(const FHitResult& Hit);

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UMouseBubbleVisualComponent> Visual;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UMouseDeflectableFlight> Flight;

	float FlightLifetime = 1.3f;
	bool bResolved = false;
};
