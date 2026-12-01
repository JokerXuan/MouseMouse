#pragma once

#include "Capture/RatCaptureTypes.h"
#include "Items/MousePickupActor.h"
#include "Items/RatBody/CapturedRatBodyData.h"
#include "MouseCapturedRatActor.generated.h"

class AMouseMouseGameState;
class AMouseRatPressActor;

UENUM(BlueprintType)
enum class ERatBodyProcessingState : uint8
{
	Available,
	Processing,
	Consumed
};

UCLASS()
class MOUSEMOUSE_API AMouseCapturedRatActor : public AMousePickupActor
{
	GENERATED_BODY()

public:
	AMouseCapturedRatActor();

	virtual bool CanBePickedUp() const override;
	virtual void PrimaryUseStarted() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Rat Body")
	FCapturedRatBodyData GetBodyData() const { return BodyData; }

	UFUNCTION(BlueprintPure, Category = "Rat Body")
	ERatCapturedLifeState GetLifeState() const { return LifeState; }

	UFUNCTION(BlueprintPure, Category = "Rat Body")
	ERatBodyProcessingState GetProcessingState() const { return ProcessingState; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "Rat Body|Throw", meta = (ClampMin = "0"))
	float ThrowVelocity = 650.0f;

	UFUNCTION(BlueprintImplementableEvent, Category = "Rat Body")
	void BP_OnLifeStateChanged(ERatCapturedLifeState NewLifeState);

private:
	friend class AMouseRatCharacter;
	friend class AMouseRatPressActor;
	friend class AMouseMouseGameState;

	bool InitializeCaptureBody(const FCapturedRatBodyData& Data, ERatCapturedLifeState InLifeState);
	bool TryBeginProcessing(AMouseRatPressActor& Press);
	void CancelProcessing(const AMouseRatPressActor& Press);
	bool MarkConsumed(const AMouseRatPressActor& Press);

	UFUNCTION(Server, Reliable)
	void ServerThrow();

	UFUNCTION()
	void OnRep_BodyState();

	UFUNCTION()
	void OnRep_LifeState();

	UPROPERTY(ReplicatedUsing = OnRep_BodyState)
	FCapturedRatBodyData BodyData;

	UPROPERTY(ReplicatedUsing = OnRep_LifeState)
	ERatCapturedLifeState LifeState = ERatCapturedLifeState::Alive;

	UPROPERTY(ReplicatedUsing = OnRep_BodyState)
	ERatBodyProcessingState ProcessingState = ERatBodyProcessingState::Available;

	TWeakObjectPtr<AMouseRatPressActor> ProcessingPress;
};
