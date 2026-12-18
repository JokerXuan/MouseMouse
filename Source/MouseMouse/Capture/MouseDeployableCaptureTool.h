// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Items/MousePlaceablePickup.h"
#include "TimerManager.h"
#include "MouseDeployableCaptureTool.generated.h"

class URatCaptureAreaComponent;
class AMouseMouseCharacter;
class AMouseRatCharacter;

UENUM(BlueprintType)
enum class ECaptureToolState : uint8
{
	Inactive,
	Held,
	Arming,
	Armed,
	Triggered
};

/**
 * A reusable pickup that arms its server-authoritative capture area only
 * after it has been placed in the world for its configured delay.
 */
UCLASS()
class MOUSEMOUSE_API AMouseDeployableCaptureTool : public AMousePlaceablePickup
{
	GENERATED_BODY()

public:
	AMouseDeployableCaptureTool();

	UFUNCTION(BlueprintPure, Category = "Capture")
	ECaptureToolState GetToolState() const
	{
		return ToolState;
	}

	UFUNCTION(BlueprintPure, Category = "Capture")
	bool IsArmed() const
	{
		return ToolState == ECaptureToolState::Armed;
	}

	bool IsStealableByRat() const;
	bool CanSlideFromWind() const;
	void ApplyWindSlide(const FVector& VelocityChange, float MaxSpeed);
	uint32 GetStateRevision() const { return StateRevision; }
	const URatCaptureAreaComponent* GetCaptureArea() const { return CaptureArea; }
	bool CanRatOperateAt(const AMouseRatCharacter& Rat, const FVector& CapsuleCenter) const;

	virtual void GetLifetimeReplicatedProps(
		TArray<FLifetimeProperty>& OutLifetimeProps
	) const override;

protected:
	virtual bool IsHeldForPlacement() const override { return ToolState == ECaptureToolState::Held; }
	virtual void OnPlaced(AMouseMouseCharacter& Deployer) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	virtual void EndPlay(
		const EEndPlayReason::Type EndPlayReason
	) override;

	virtual void OnHolderChanged(
		ACharacter* OldHolder,
		ACharacter* NewHolder
	) override;
	virtual bool ShouldSimulatePhysicsWhenUnheld() const override;

	/** The server-owned overlap area that asks rats to capture themselves. */
	UPROPERTY(
		VisibleAnywhere,
		BlueprintReadOnly,
		Category = "Components"
	)
	TObjectPtr<URatCaptureAreaComponent> CaptureArea;

	/** Seconds a newly placed tool waits before it can capture a rat. */
	UPROPERTY(
		EditAnywhere,
		BlueprintReadOnly,
		Category = "Capture",
		meta = (ClampMin = "0.0", UIMin = "0.0")
	)
	float ArmDelay = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capture|Wind")
	bool bAllowWindSlide = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capture|Wind", meta = (ClampMin = "0.0"))
	float WindSlideResponse = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Capture|Wind", meta = (ClampMin = "1.0"))
	float WindSlideBraking = 525.0f;

	/** Replicated server-authoritative state for this deployment. */
	UPROPERTY(
		ReplicatedUsing = OnRep_ToolState,
		VisibleInstanceOnly,
		BlueprintReadOnly,
		Category = "Capture"
	)
	ECaptureToolState ToolState = ECaptureToolState::Held;

	/** Server-only state setter. It also applies the state locally. */
	void SetToolState(ECaptureToolState NewState);

	/** Server-only transition from a dropped tool into its arm delay. */
	void StartArming();

	/** Server-only timer callback that activates an unheld arming tool. */
	void FinishArming();

	/** Applies capture, physics, and optional Blueprint presentation state. */
	void ApplyToolState();

	UFUNCTION(BlueprintImplementableEvent, Category = "Capture")
	void BP_OnToolStateChanged(ECaptureToolState NewState);

	UFUNCTION()
	void OnRep_ToolState();

private:
	UFUNCTION()
	void HandleRatCaptured();

	void ClearArmingTimer();
	void StopWindSlide();

	FTimerHandle ArmingTimerHandle;
	FVector WindSlideVelocity = FVector::ZeroVector;
	uint32 StateRevision = 0;
};
