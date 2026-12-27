#pragma once

#include "Items/MousePickupActor.h"
#include "MouseHouseholdProp.generated.h"

class USoundBase;

/** Loose scenery. Uses the normal item slot and has no capture, damage or reward interface. */
UCLASS()
class MOUSEMOUSE_API AMouseHouseholdProp : public AMousePickupActor
{
	GENERATED_BODY()

public:
	AMouseHouseholdProp();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PrimaryUseStarted() override;

	UPROPERTY(EditAnywhere, Category="Prop", meta=(ClampMin="0.05", ClampMax="5"))
	float MassKg = .35f;

	UPROPERTY(EditAnywhere, Category="Prop", meta=(ClampMin="100", ClampMax="1800"))
	float ThrowSpeed = 950.f;

	UPROPERTY(EditAnywhere, Category="Prop")
	TObjectPtr<USoundBase> ImpactSound;

protected:
	virtual void BeginPlay() override;
	virtual void OnHolderChanged(ACharacter* OldHolder, ACharacter* NewHolder) override;

private:
	UFUNCTION(Server, Reliable)
	void ServerThrow();

	UFUNCTION()
	void OnPropHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent,
		FVector NormalImpulse, const FHitResult& Hit);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastClatter();

	double NextSoundTime = 0;
};
