#pragma once

#include "Items/MousePickupActor.h"
#include "MousePackedPropShell.generated.h"

class AMouseMouseCharacter;
class AMouseRatCharacter;
class UMouseBubbleVisualComponent;
class UMouseWorldStatusComponent;

/** Owns the inventory slot and wrap lifetime. Free payloads keep their movement driver. */
UCLASS()
class MOUSEMOUSE_API AMousePackedPropShell : public AMousePickupActor
{
	GENERATED_BODY()

public:
	AMousePackedPropShell();
	static void TryPack(UPrimitiveComponent& Prop, float MaxMass, float Duration, APawn* Source);
	static AMousePackedPropShell* WrapRat(AMouseRatCharacter& Rat, float Seconds);
	static AMousePackedPropShell* FindForActor(const AActor& Actor);

	virtual void Tick(float DeltaSeconds) override;
	virtual void PrimaryUseStarted() override;
	virtual bool CanBePickedUp() const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	AActor* GetPayload() const { return Payload; }
	bool IsFreeForVolley() const;
	bool LaunchFromPad(const FVector& Velocity, APawn* Deployer);
	bool VolleyFrom(AMouseRatCharacter& Rat);
	void ApplyPropWind(const FVector& VelocityChange, APawn* Source);
	void StartReleaseCharge(AMouseMouseCharacter& Player);
	void FinishReleaseCharge(AMouseMouseCharacter& Player, bool bCanceled);
	void ShowLocalCharge(float Fraction);
	float GetFullChargeTime() const { return FullChargeSeconds; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;
	virtual void OnHolderChanged(ACharacter* OldHolder, ACharacter* NewHolder) override;
	virtual bool ShouldSimulatePhysicsWhenUnheld() const override { return false; }
	virtual FVector GetPlayerHoldOffset() const override { return FVector(28, 0, 12); }

	UPROPERTY(EditDefaultsOnly, Category = "Bubble|Throw", meta = (ClampMin = "0"))
	float ShortPressSeconds = 0.20f;
	UPROPERTY(EditDefaultsOnly, Category = "Bubble|Throw", meta = (ClampMin = "0.21"))
	float FullChargeSeconds = 1.20f;
	UPROPERTY(EditDefaultsOnly, Category = "Bubble|Throw", meta = (ClampMin = "0"))
	float MinimumThrowSpeed = 350.0f;
	UPROPERTY(EditDefaultsOnly, Category = "Bubble|Throw", meta = (ClampMin = "0"))
	float MaximumThrowSpeed = 1100.0f;
	UPROPERTY(EditDefaultsOnly, Category = "Bubble|Float")
	float FloatHeight = 25.0f;
	UPROPERTY(EditDefaultsOnly, Category = "Bubble|Float")
	float DriftSpeed = 15.0f;

private:
	static AMousePackedPropShell* Create(AActor& Target, FVector Center, float Radius, float Seconds);
	void FollowPayload();
	void AttachCarriedPayload();
	void SyncClientAttachment(bool bEnding);
	void ReleasePayloadAt(const FVector& Location, const FVector& Velocity, APawn* Source, bool bKeepWrapped);
	bool FindGentleRelease(const ACharacter& Holder, FVector& Location) const;
	bool FindThrowRelease(const ACharacter& Holder, const FVector& Direction, FVector& Location) const;
	void UpdatePropFloat(float DeltaSeconds);
	FVector SamplePush(const FVector& Center, float DeltaSeconds);

	UFUNCTION(Server, Reliable)
	void ServerCatchHeldRat();
	UFUNCTION()
	void OnRep_Payload();
	UFUNCTION()
	void OnTargetDestroyed(AActor* DestroyedActor);

	UPROPERTY()
	TObjectPtr<UMouseBubbleVisualComponent> Visual;
	UPROPERTY()
	TObjectPtr<UMouseWorldStatusComponent> ChargeStatus;
	UPROPERTY(ReplicatedUsing = OnRep_Payload)
	TObjectPtr<AActor> Payload;
	UPROPERTY(ReplicatedUsing = OnRep_Payload)
	float ShellRadius = 26.0f;
	UPROPERTY(Replicated)
	double ExpireTime = 0.0;

	UPROPERTY(Replicated)
	FVector PayloadOffset = FVector::ZeroVector;
	FVector LastFreeLocation = FVector::ZeroVector;
	FVector ReleaseVelocity = FVector::ZeroVector;
	FVector PropDrift = FVector::ZeroVector;
	FVector GentlePushVelocity = FVector::ZeroVector;
	TOptional<FVector> RequestedRelease;
	double ChargeStartTime = -1.0;
	double NextPushTime = 0.0;
	double NextDriftChange = 0.0;
	double PropStrongUntil = 0.0;
	bool bPropGravity = true;
	bool bAwaitingFreeTransform = false;
	UPROPERTY(Replicated)
	bool bPropActorCollision = true;
};
