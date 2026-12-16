#pragma once

#include "GameFramework/ProjectileMovementComponent.h"
#include "Engine/NetSerialization.h"
#include "MouseDeflectableFlight.generated.h"

class AMouseMouseCharacter;
class AMouseRatCharacter;

/** The original instigator remains on the flying actor. These fields describe its last volley. */
USTRUCT(BlueprintType)
struct FMouseVolleyResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Volley")
	TObjectPtr<AMouseRatCharacter> Defender;

	UPROPERTY(BlueprintReadOnly, Category = "Volley")
	TObjectPtr<AMouseMouseCharacter> Target;

	UPROPERTY(BlueprintReadOnly, Category = "Volley")
	FVector_NetQuantize100 Velocity = FVector::ZeroVector;
};

/** Runs interception before ProjectileMovement dispatches its ordinary stop or bounce. */
UCLASS()
class MOUSEMOUSE_API UMouseDeflectableFlight : public UProjectileMovementComponent
{
	GENERATED_BODY()

public:
	UMouseDeflectableFlight();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

	const FMouseVolleyResult& GetLastVolley() const { return LastVolley; }
	bool IsPhysicalFlightActive() const { return bPhysicalFlight; }
	static void CheckIncomingPhysics(AMouseRatCharacter& Defender, float DeltaSeconds);
	static bool LaunchPhysicalActor(AActor& Actor, APawn* Source, const FVector& LaunchVelocity,
		const FMouseVolleyResult* InitialVolley = nullptr);
	void CancelPhysicalFlight();

	float MinimumLifetimeAfterVolley = 0.0f;

protected:
	virtual EHandleBlockingHitResult HandleBlockingHit(const FHitResult& Hit, float TimeTick,
		const FVector& MoveDelta, float& SubTickTimeRemaining) override;

private:
	static bool StartPhysicalFlight(AActor& Actor, APawn* Source, const FVector& LaunchVelocity,
		const FMouseVolleyResult* InitialVolley, bool bResumeChaos);

	UFUNCTION()
	void FinishPhysicalFlight(const FHitResult& Hit);

	UPROPERTY(Replicated)
	FMouseVolleyResult LastVolley;

	TMap<TWeakObjectPtr<AActor>, double> DeflectionIgnores;
	TWeakObjectPtr<UPrimitiveComponent> PhysicalBody;
	TWeakObjectPtr<APawn> LaunchSource;
	FVector LastImpactVelocity = FVector::ZeroVector;
	bool bPhysicalFlight = false;
};
