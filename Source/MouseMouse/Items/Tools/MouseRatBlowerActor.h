#pragma once

#include "CoreMinimal.h"
#include "Items/MousePickupActor.h"
#include "MouseRatBlowerActor.generated.h"

class AMouseMouseCharacter;
class UAudioComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class USoundBase;
class UStaticMeshComponent;

UCLASS()
class MOUSEMOUSE_API AMouseRatBlowerActor : public AMousePickupActor
{
	GENERATED_BODY()

public:
	AMouseRatBlowerActor();

	virtual void PrimaryUseStarted() override;
	virtual void PrimaryUseCompleted() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Blower")
	bool IsBlowing() const { return bBlowing; }

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnHolderChanged(ACharacter* OldHolder, ACharacter* NewHolder) override;
	virtual FVector GetPlayerHoldOffset() const override { return FVector(16.0, 34.0, -16.0); }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Handle;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Nozzle;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> NozzleRim;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> Airflow;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UAudioComponent> WindAudio;

	UPROPERTY(EditDefaultsOnly, Category = "Blower|Presentation")
	TObjectPtr<UMaterialInterface> BodyMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Blower|Presentation")
	TObjectPtr<UMaterialInterface> TrimMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Blower|Presentation")
	TObjectPtr<UMaterialInterface> AirflowMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Blower|Presentation")
	TObjectPtr<USoundBase> WindLoopSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Wind", meta = (ClampMin = "1.0", Units = "cm"))
	float WindRange = 1000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Wind", meta = (ClampMin = "1.0", ClampMax = "80.0", Units = "deg"))
	float WindHalfAngle = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Wind", meta = (ClampMin = "0.05", ClampMax = "0.25", Units = "s"))
	float WindInterval = 0.10f;

	/** Horizontal acceleration at the inlet, before distance falloff. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Wind", meta = (ClampMin = "0.0"))
	float RatAcceleration = 6200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Wind", meta = (ClampMin = "1.0"))
	float MaxRatSpeed = 700.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Wind", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float EdgeStrength = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Wind", meta = (ClampMin = "0.1", Units = "s"))
	float RatRecoveryTime = 0.40f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Props", meta = (ClampMin = "0.0"))
	float PropAcceleration = 2800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Props", meta = (ClampMin = "1.0"))
	float MaxPropSpeed = 510.0f;

	UFUNCTION(BlueprintImplementableEvent, Category = "Blower")
	void BP_OnBlowingChanged(bool bIsBlowing);

private:
	UFUNCTION(Server, Reliable)
	void ServerSetBlowing(bool bWantsWind);

	UFUNCTION()
	void OnRep_Blowing();

	const AMouseMouseCharacter* GetValidHolder() const;
	void ApplyPresentationAssets();
	void StopBlowing();
	void ApplyWind();
	void UpdateAirflow(const AMouseMouseCharacter* Holder) const;

	UPROPERTY(ReplicatedUsing = OnRep_Blowing)
	bool bBlowing = false;

	UPROPERTY(Replicated)
	FVector_NetQuantizeNormal WindDirection = FVector::ForwardVector;

	FTimerHandle WindTimer;
	float ActiveWindInterval = 0.10f;
	static constexpr int32 AirflowStreakCount = 16;
};
