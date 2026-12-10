#pragma once

#include "Items/MousePickupActor.h"
#include "MouseBubbleGun.generated.h"

class AMouseBubbleProjectile;

UCLASS()
class MOUSEMOUSE_API AMouseBubbleGun : public AMousePickupActor
{
	GENERATED_BODY()

public:
	AMouseBubbleGun();
	virtual void PrimaryUseStarted() override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Bubble Gun")
	TSubclassOf<AMouseBubbleProjectile> ProjectileClass;

	UPROPERTY(EditAnywhere, Category = "Bubble Gun", meta = (ClampMin = "1", Units = "cm/s"))
	float ShotSpeed = 600.0f;

	UPROPERTY(EditAnywhere, Category = "Bubble Gun", meta = (ClampMin = "0.05", Units = "s"))
	float ShotLifetime = 1.3f;

	UPROPERTY(EditAnywhere, Category = "Bubble Gun", meta = (ClampMin = "0.1", Units = "s"))
	float ShotInterval = 0.85f;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Barrel;

	virtual FVector GetPlayerHoldOffset() const override { return FVector(8, 25, -14); }

private:
	UFUNCTION(Server, Reliable)
	void ServerFire();

	double NextShotTime = 0.0;
};
