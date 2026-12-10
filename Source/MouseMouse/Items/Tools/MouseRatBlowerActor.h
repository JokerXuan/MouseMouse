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

UENUM(BlueprintType)
enum class ERatBlowerMode : uint8
{
	Idle,
	Blowing,
	Suction,
	OverloadWarning,
	Cooldown
};

UCLASS()
class MOUSEMOUSE_API AMouseRatBlowerActor : public AMousePickupActor
{
	GENERATED_BODY()

public:
	AMouseRatBlowerActor();

	virtual void PrimaryUseStarted() override;
	virtual void PrimaryUseCompleted() override;
	virtual void SecondaryUseStarted() override;
	virtual void SecondaryUseCompleted() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Blower")
	bool IsBlowing() const { return WindMode == ERatBlowerMode::Blowing; }

	UFUNCTION(BlueprintPure, Category = "Blower")
	ERatBlowerMode GetWindMode() const { return WindMode; }

	UFUNCTION(BlueprintPure, Category = "Blower|Upgrade")
	bool IsSuctionUnlocked() const;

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

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UAudioComponent> WarningAudio;

	UPROPERTY(EditDefaultsOnly, Category = "Blower|Presentation")
	TObjectPtr<UMaterialInterface> BodyMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Blower|Presentation")
	TObjectPtr<UMaterialInterface> TrimMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Blower|Presentation")
	TObjectPtr<UMaterialInterface> AirflowMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Blower|Presentation")
	TObjectPtr<USoundBase> WindLoopSound;

	UPROPERTY(EditAnywhere, Category = "Blower|Presentation")
	TObjectPtr<USoundBase> GurgleSound;

	UPROPERTY(EditAnywhere, Category = "Blower|Presentation")
	TObjectPtr<USoundBase> BackfireSound;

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

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Wind", meta = (ClampMin = "0"))
	float BubbleFlightAcceleration = 2600.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Players", meta = (ClampMin = "0.0"))
	float PlayerAcceleration = 1750.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Players", meta = (ClampMin = "0.0"))
	float MaxPlayerWindSpeed = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Wind", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float EdgeStrength = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Wind", meta = (ClampMin = "0.1", Units = "s"))
	float RatRecoveryTime = 0.40f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Props", meta = (ClampMin = "0.0"))
	float PropAcceleration = 2800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Props", meta = (ClampMin = "1.0"))
	float MaxPropSpeed = 510.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Capture Tools", meta = (ClampMin = "0.0"))
	float ToolSlideAcceleration = 2600.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Capture Tools", meta = (ClampMin = "0.0"))
	float MaxToolSlideSpeed = 380.0f;

	/** Enables the team upgrade for this tool placement. The team still needs a saved unlock. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Upgrade")
	bool bAllowSuctionUpgrade = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Upgrade", meta = (ClampMin = "1.0", Units = "cm"))
	float SuctionRange = 750.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Upgrade", meta = (ClampMin = "1.0", ClampMax = "80.0", Units = "deg"))
	float SuctionHalfAngle = 32.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Upgrade", meta = (ClampMin = "0.1"))
	float SuctionStrength = 0.72f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Upgrade", meta = (ClampMin = "0.2", Units = "s"))
	float OverloadTime = 2.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Upgrade", meta = (ClampMin = "0.05", Units = "s"))
	float OverloadWarningTime = 1.45f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Upgrade", meta = (ClampMin = "0.05", Units = "s"))
	float BackfireCooldown = 1.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Upgrade", meta = (ClampMin = "1.0", Units = "cm"))
	float BackfireRange = 1050.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Upgrade", meta = (ClampMin = "1.0", ClampMax = "80.0", Units = "deg"))
	float BackfireHalfAngle = 30.0f;

	/** Strength of the single backfire in seconds of full-strength wind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blower|Upgrade", meta = (ClampMin = "0.01", Units = "s"))
	float BackfireStrength = 0.30f;

	UFUNCTION(BlueprintImplementableEvent, Category = "Blower")
	void BP_OnBlowingChanged(bool bIsBlowing);

	UFUNCTION(BlueprintImplementableEvent, Category = "Blower")
	void BP_OnWindModeChanged(ERatBlowerMode Mode);

private:
	UFUNCTION(Server, Reliable)
	void ServerSetBlowing(bool bWantsWind);

	UFUNCTION(Server, Reliable)
	void ServerSetSuction(bool bPressed);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastBackfire(FVector_NetQuantize Location, FVector_NetQuantizeNormal Direction);

	UFUNCTION()
	void OnRep_WindMode(ERatBlowerMode Previous);

	const AMouseMouseCharacter* GetValidHolder() const;
	FVector GetSuctionOrigin(const AMouseMouseCharacter& Holder) const;
	bool IsSuctionActive() const;
	void ApplyPresentationAssets();
	void SetWindMode(ERatBlowerMode NewMode);
	void StartWindTimer();
	void ClearAirflowTimers();
	void StopWind();
	void BeginOverloadWarning();
	void TriggerBackfire();
	void FinishCooldown();
	void ApplyWind();
	void ApplyWindPulse(const AMouseMouseCharacter& Holder, const FVector& Origin, const FVector& Direction,
		float Range, float HalfAngle, float PulseSeconds, bool bPull);
	void UpdateAirflow(const AMouseMouseCharacter& Holder, bool bBurst);

	UPROPERTY(ReplicatedUsing = OnRep_WindMode)
	ERatBlowerMode WindMode = ERatBlowerMode::Idle;

	UPROPERTY(Replicated)
	FVector_NetQuantizeNormal WindDirection = FVector::ForwardVector;

	FTimerHandle WindTimer;
	FTimerHandle WarningTimer;
	FTimerHandle OverloadTimer;
	FTimerHandle CooldownTimer;
	FRotator NozzleRestRotation = FRotator(90, 0, 0);
	FVector BackfireVisualOrigin = FVector::ZeroVector;
	FVector BackfireVisualDirection = FVector::ForwardVector;
	double BackfireVisualEnd = 0.0;
	bool bSuctionInputDown = false;
	float ActiveWindInterval = 0.10f;
	static constexpr int32 AirflowStreakCount = 16;
};
