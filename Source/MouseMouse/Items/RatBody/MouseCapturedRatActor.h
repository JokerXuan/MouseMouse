#pragma once

#include "Capture/RatCaptureTypes.h"
#include "Items/MousePickupActor.h"
#include "Items/RatBody/CapturedRatBodyData.h"
#include "MouseCapturedRatActor.generated.h"

class AMouseMouseGameState;
class AMouseRatPressActor;
class UMouseBubbleVisualComponent;
class UMouseWorldStatusComponent;
class UMouseRatVisual;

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

	UFUNCTION(BlueprintPure, Category = "Rat Body")
	FText GetDefeatLabel() const;

	void ShowDefeatStatus(float Seconds);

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

	UPROPERTY(VisibleAnywhere, Category="Rat Body")
	TObjectPtr<UMouseRatVisual> RatVisual;

	bool InitializeCaptureBody(const FCapturedRatBodyData& Data, ERatCapturedLifeState InLifeState);
	bool TryBeginProcessing(AMouseRatPressActor& Press);
	void CancelProcessing(const AMouseRatPressActor& Press);
	bool MarkConsumed(const AMouseRatPressActor& Press);
	void ShowBubbleResidue();
	void ClearBubbleResidue();

	UFUNCTION()
	void OnRep_BubbleResidue();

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

	UPROPERTY(VisibleAnywhere, Category = "Rat Body")
	TObjectPtr<UMouseBubbleVisualComponent> BubbleResidue;

	UPROPERTY(VisibleAnywhere, Category = "Rat Body")
	TObjectPtr<UMouseWorldStatusComponent> DefeatStatus;

	UPROPERTY(ReplicatedUsing = OnRep_BubbleResidue)
	bool bBubbleResidue = false;

	FTimerHandle BubbleResidueTimer;
	TWeakObjectPtr<AMouseRatPressActor> ProcessingPress;
};
