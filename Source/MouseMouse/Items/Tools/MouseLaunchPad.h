#pragma once

#include "Items/MousePlaceablePickup.h"
#include "MouseLaunchPad.generated.h"

class USoundBase;

UENUM(BlueprintType)
enum class EMousePadState : uint8
{
	Inactive,
	Held,
	Arming,
	Ready,
	Recovering
};

UCLASS()
class MOUSEMOUSE_API AMouseLaunchPad : public AMousePlaceablePickup
{
	GENERATED_BODY()

public:
	AMouseLaunchPad();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Launch Pad")
	EMousePadState GetPadState() const { return PadState; }

	FVector GetLaunchVelocity() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type Reason) override;
	virtual void OnHolderChanged(ACharacter* OldHolder, ACharacter* NewHolder) override;
	virtual bool ShouldSimulatePhysicsWhenUnheld() const override { return PadState == EMousePadState::Inactive; }
	virtual FVector GetPlayerHoldOffset() const override { return FVector(20, 0, -28); }
	virtual bool IsHeldForPlacement() const override { return PadState == EMousePadState::Held; }
	virtual bool AcceptsSurface(const FHitResult& Hit) const override;
	virtual void OnPlaced(AMouseMouseCharacter& Deployer) override;
	virtual void OnPreviewCreated(UStaticMeshComponent& Preview) override;

	UPROPERTY(EditDefaultsOnly, Category = "Launch Pad", meta = (ClampMin = "100", ClampMax = "2600", Units = "cm/s"))
	float LaunchSpeed = 990.f;

	UPROPERTY(EditDefaultsOnly, Category = "Launch Pad", meta = (ClampMin = "5", ClampMax = "85", Units = "deg"))
	float LaunchAngle = 46.f;

	UPROPERTY(EditDefaultsOnly, Category = "Launch Pad", meta = (ClampMin = "0.05", Units = "s"))
	float ArmDelay = 0.55f;

	UPROPERTY(EditDefaultsOnly, Category = "Launch Pad", meta = (ClampMin = "0.1", Units = "s"))
	float RecoveryTime = 1.f;

	UPROPERTY(EditDefaultsOnly, Category = "Launch Pad", meta = (ClampMin = "10", Units = "cm"))
	float TriggerHeight = 78.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Launch Pad")
	TObjectPtr<UStaticMeshComponent> Deck;

	UFUNCTION(BlueprintImplementableEvent, Category = "Launch Pad")
	void BP_OnPadStateChanged(EMousePadState NewState);

	UFUNCTION(BlueprintCallable, Category = "Launch Pad")
	void SetPadAppearance(UMaterialInterface* Surface, UMaterialInterface* Arrow, float Lift, USoundBase* Sound);

private:
	UPROPERTY(ReplicatedUsing = OnRep_PadState)
	EMousePadState PadState = EMousePadState::Inactive;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> DirectionMarks;

	UFUNCTION()
	void OnRep_PadState();

	void SetPadState(EMousePadState Next);
	void BecomeReady();
	void ScanSurface();
	bool IsSurfaceBlocked(UPrimitiveComponent& Body, double SurfaceZ) const;
	bool CanLaunch(AActor& Target, AMousePackedPropShell* Shell) const;
	bool Launch(AActor& Target, AMousePackedPropShell* Shell);

	TWeakObjectPtr<AMouseMouseCharacter> LastDeployer;
	TSet<TWeakObjectPtr<AActor>> LaunchedHere;
	FTimerHandle TransitionTimer;
	FTimerHandle ScanTimer;
	FTimerHandle ReboundTimer;
};
