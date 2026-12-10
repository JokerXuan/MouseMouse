#pragma once

#include "Capture/RatCaptureTypes.h"
#include "GameFramework/Actor.h"
#include "Items/RatBody/CapturedRatBodyData.h"
#include "MouseRatPressActor.generated.h"

class AMouseCapturedRatActor;
class UBoxComponent;
class UStaticMeshComponent;
class URatProcessingRules;
class USoundBase;

USTRUCT(BlueprintType)
struct MOUSEMOUSE_API FRatPressState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Rat Press")
	bool bProcessing = false;

	UPROPERTY(BlueprintReadOnly, Category = "Rat Press")
	double EndServerTime = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Rat Press")
	ERatCapturedLifeState AcceptedLifeState = ERatCapturedLifeState::Alive;

	UPROPERTY(BlueprintReadOnly, Category = "Rat Press")
	int32 CompletedBatches = 0;
};

UCLASS()
class MOUSEMOUSE_API AMouseRatPressActor : public AActor
{
	GENERATED_BODY()

public:
	AMouseRatPressActor();

	UFUNCTION(BlueprintPure, Category = "Rat Press")
	FRatPressState GetPressState() const { return PressState; }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rat Press")
	TObjectPtr<UStaticMeshComponent> MachineMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rat Press")
	TObjectPtr<UBoxComponent> Intake;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rat Press")
	TObjectPtr<USceneComponent> ProcessingPoint;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rat Press")
	TObjectPtr<UStaticMeshComponent> Platen;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rat Press")
	TObjectPtr<USceneComponent> OutputPoint;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rat Press")
	TObjectPtr<UStaticMeshComponent> OutputChip;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rat Press", meta = (ClampMin = "0.05"))
	float ProcessingDuration = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rat Press", meta = (ClampMin = "0"))
	float PlatenStroke = 32.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rat Press")
	TObjectPtr<URatProcessingRules> ProcessingRules;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rat Press|Audio")
	TObjectPtr<USoundBase> PressStartSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rat Press|Audio")
	TObjectPtr<USoundBase> ChipOutputSound;

	/** Replicated presentation hook. EndServerTime is in GameState's server clock. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Rat Press")
	void BP_OnPressStateChanged(const FRatPressState& NewState);

private:
	friend class AMouseMouseGameMode;

	UFUNCTION()
	void OnIntakeOverlap(UPrimitiveComponent* Component, AActor* OtherActor, UPrimitiveComponent* OtherComponent,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnActiveBodyDestroyed(AActor* DestroyedActor);

	UFUNCTION()
	void OnRep_PressState();

	void QueueIntakeScan();
	void ScanIntake();
	void FinishProcessing();
	void ClearBatch(bool bReleaseBody);
	void PublishPressState();

	UPROPERTY(ReplicatedUsing = OnRep_PressState)
	FRatPressState PressState;

	UPROPERTY(Transient)
	TObjectPtr<AMouseCapturedRatActor> ActiveBody;

	FCapturedRatBodyData AcceptedBodyData;
	int32 ExpectedYield = 0;
	FTimerHandle ScanTimer;
	FTimerHandle ProcessingTimer;
	FVector PlatenRestPosition = FVector::ZeroVector;
	bool bEndingPlay = false;
	bool bPresentationInitialized = false;
	bool bPresentedProcessing = false;
	int32 PresentedCompletedBatches = 0;
};
