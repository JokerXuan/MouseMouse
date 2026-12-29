// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "MouseMouseCharacter.generated.h"

class UInputComponent;
class USkeletalMeshComponent;
class UCameraComponent;
class UInputAction;
class UMouseInteractionComponent;
class AMousePickupActor;
struct FInputActionValue;
class USceneComponent;
class UMouseBubbleVisualComponent;
class AMousePackedPropShell;
class UMouseCrewMesh;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A basic first person character
 */
UCLASS(abstract)
class AMouseMouseCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Pawn mesh: first person view (arms; seen only by self) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* FirstPersonMesh;

	/** First person camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FirstPersonCameraComponent;

	/** Point where a held item is attached */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	USceneComponent* HoldPoint;

	/** Actor currently being held by this character */
	UPROPERTY(Replicated, VisibleInstanceOnly, BlueprintReadOnly, Category = "Interaction", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<AActor> HeldActor;

	UPROPERTY(VisibleAnywhere, Category = "Bubble")
	TObjectPtr<UMouseBubbleVisualComponent> ControlBubbleVisual;

	UPROPERTY(ReplicatedUsing = OnRep_BubbleControlled)
	bool bBubbleControlled = false;

	UPROPERTY(EditDefaultsOnly, Category = "Bubble", meta = (ClampMin = "0.1"))
	float BubbleControlSeconds = 1.65f;

	UFUNCTION()
	void OnRep_BubbleControlled();

	void EndBubbleControl();
	FTimerHandle BubbleControlTimer;
	TOptional<float> NormalMaxAcceleration;

	friend class AMousePickupActor;
	void ForgetHeldPickup(const AMousePickupActor* Pickup);

	/** Handles player interaction detection and execution */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	UMouseInteractionComponent* InteractionComponent;

protected:

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* JumpAction;

	/** Interact Input Action */
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* InteractAction;

	/** Drop Input Action */
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* DropAction;

	/** Primary-use Input Action for the currently held pickup. */
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* PrimaryUseAction;

	/** Secondary-use Input Action for the currently held pickup. */
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* SecondaryUseAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category ="Input")
	class UInputAction* MouseLookAction;
	
public:
	AMouseMouseCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Appearance")
	TObjectPtr<UMouseCrewMesh> Crew;

	void RefreshAppearance();
	void CancelToolInput();

	UFUNCTION(Exec)
	void CrewPreset(int32 Index);

protected:

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;
	virtual void UnPossessed() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Called from Input Actions for movement input */
	void MoveInput(const FInputActionValue& Value);

	/** Called from Input Actions for looking input */
	void LookInput(const FInputActionValue& Value);

	/** Called when the player presses the interact input */
	void InteractInput();

	/** Called when the player presses the drop input */
	void DropInput();
	void DropCompletedInput();
	void DropCanceledInput();
	void EndLocalDropCharge(bool bCanceled);

	/** Forward primary-use input to the currently held pickup. */
	void PrimaryUseStartedInput();
	void PrimaryUseTriggeredInput();
	void PrimaryUseCompletedInput();
	void SecondaryUseStartedInput();
	void SecondaryUseCompletedInput();

	/** Sends an interaction request to the server */
	UFUNCTION(Server, Reliable)
	void ServerInteract(AActor* TargetActor);

	/** Validates and executes interaction on the server */
	void TryExecuteInteraction(AActor* TargetActor);

	/** Sends a drop request to the server */
	UFUNCTION(Server, Reliable)
	void ServerDropHeldActor();

	UFUNCTION(Server, Reliable)
	void ServerStartBubbleDrop(AMousePackedPropShell* Shell);
	UFUNCTION(Server, Reliable)
	void ServerFinishBubbleDrop(AMousePackedPropShell* Shell, bool bCanceled);

	TWeakObjectPtr<AMousePackedPropShell> LocalChargeShell;
	double LocalChargeStarted = 0.0;

	/** Drops the currently held actor on the server */
	bool TryDropHeldActor();

	/** Handles aim inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoAim(float Yaw, float Pitch);

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles jump start inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump end inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();
	virtual bool CanJumpInternal_Implementation() const override;

protected:

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;
	

public:

	/** Returns the first person mesh **/
	USkeletalMeshComponent* GetFirstPersonMesh() const { return FirstPersonMesh; }

	/** Returns first person camera component **/
	UCameraComponent* GetFirstPersonCameraComponent() const { return FirstPersonCameraComponent; }

	/** Returns interaction component **/
	UMouseInteractionComponent* GetInteractionComponent() const { return InteractionComponent; }

	/** Returns the point where held items are attached **/
	USceneComponent* GetHoldPoint() const { return HoldPoint; }

	/** Returns the actor currently held by this character **/
	AActor* GetHeldActor() const { return HeldActor; }

	UFUNCTION(BlueprintPure, Category = "Bubble")
	bool IsBubbleControlled() const { return bBubbleControlled; }

	bool CanReceiveVolleyEffect() const;
	void ApplyBubbleControl();
	void ApplyVolleyKnockback(const FVector& ImpactVelocity);
	void UpdateLocalThrowCharge();

	/**
	 * Attempts to pick up an actor.
	 * This Gameplay operation must be executed by the server.
	 **/
	bool TryPickupActor(AActor* ActorToPickup);

	/**
	 * Clears this character's authoritative held-pickup state without changing
	 * the pickup's final world placement. Server-only callers set that placement.
	 */
	bool ReleaseHeldPickup(AMousePickupActor* ExpectedPickup);

	/** Registers replicated properties for this character **/
	virtual void GetLifetimeReplicatedProps(
		TArray<FLifetimeProperty>& OutLifetimeProps
	) const override;
};

