// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/MouseInteractable.h"
#include "MousePickupActor.generated.h"

class UStaticMeshComponent;
class ACharacter;
class AMousePackedPropShell;

UCLASS()
class MOUSEMOUSE_API AMousePickupActor
	: public AActor,
	public IMouseInteractable
{
	GENERATED_BODY()

public:
	AMousePickupActor();

	virtual void Interact_Implementation(
		AActor* Interactor
	) override;

	ACharacter* GetHolder() const
	{
		return HolderCharacter;
	}

	/** Availability check shared by pickup requests and replicated presentation. */
	virtual bool CanBePickedUp() const;
	void SetPackedShell(AMousePackedPropShell* Shell);

	/**
	 * Local input extension points for an item held by a player. Subclasses own
	 * any gameplay requests they need to make to the server.
	 */
	virtual void PrimaryUseStarted();
	virtual void PrimaryUseTriggered();
	virtual void PrimaryUseCompleted();
	virtual void SecondaryUseStarted();
	virtual void SecondaryUseCompleted();

	virtual void GetLifetimeReplicatedProps(
		TArray<FLifetimeProperty>& OutLifetimeProps
	) const override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(
		VisibleAnywhere,
		BlueprintReadOnly,
		Category = "Components"
	)
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Character currently holding this item */
	UPROPERTY(ReplicatedUsing = OnRep_HolderCharacter)
	TObjectPtr<ACharacter> HolderCharacter;

	UFUNCTION()
	void OnRep_HolderCharacter();

	/**
	 * Applies physics, collision and attachment
	 * based on HolderCharacter.
	 */
	void ApplyHolderState();

	/**
	 * Allows specialized pickups to keep an unheld world state kinematic.
	 * Generic pickups continue to simulate physics after a normal drop.
	 */
	virtual bool ShouldSimulatePhysicsWhenUnheld() const;

	/** Offset within the player's existing Hold Point for tools with a local presentation pose. */
	virtual FVector GetPlayerHoldOffset() const { return FVector::ZeroVector; }

	/**
	 * Server-only extension point for pickup subclasses that need to react to
	 * their holder changing. The base pickup behavior remains unchanged.
	 */
	virtual void OnHolderChanged(
		ACharacter* OldHolder,
		ACharacter* NewHolder
	);

private:
	friend class AMouseRatCharacter;
	friend class AMouseMouseCharacter;

	bool TryClaim(ACharacter& NewHolder);
	bool TryRelease(const ACharacter& ExpectedHolder);
	void ClearHolder();

	UFUNCTION()
	void OnRep_CapturePending();

	/** Capture conversion sets this before either deferred product is exposed. */
	UPROPERTY(ReplicatedUsing = OnRep_CapturePending)
	bool bCapturePending = false;

	UPROPERTY(Replicated)
	TObjectPtr<AMousePackedPropShell> PackedShell;
};
