// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Capture/RatCaptureTypes.h"
#include "GameFramework/Character.h"
#include "Engine/NetSerialization.h"
#include "Interaction/MouseInteractable.h"
#include "Rat/RatBubbleImpactSettings.h"
#include "MouseRatCharacter.generated.h"

class USceneComponent;
class AMouseFoodActor;
class AMouseRatCardActor;
class AMouseCapturedRatActor;
class AMouseRatNest;
class AMouseRatAIController;
class AMouseDeployableCaptureTool;
class AMousePickupActor;
class AMousePackedPropShell;
class AMouseMouseCharacter;
class UStaticMeshComponent;
struct FMouseVolleyResult;
class UMouseBubbleVisualComponent;
class UMouseWorldStatusComponent;
class URatDefinition;
class UMouseRatVisual;

enum class ERatFlightSource : uint8
{
	Bubble,
	Wind,
	LaunchPad
};

UCLASS()
class MOUSEMOUSE_API AMouseRatCharacter : public ACharacter, public IMouseInteractable
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	AMouseRatCharacter(const FObjectInitializer& ObjectInitializer);

	/**
	 * Extra distance allowed between this rat's capsule surface and a food
	 * actor's bounds when picking it up.
	 */
	static constexpr float PickupReach = 100.0f;

	USceneComponent* GetCarryPoint() const
	{
		return CarryPoint;
	}

	/** Returns the food currently carried by this rat */
	AMouseFoodActor* GetCarriedFood() const
	{
		return CarriedFood;
	}

	UFUNCTION(BlueprintPure, Category = "Rat|Carry")
	AMouseDeployableCaptureTool* GetCarriedTool() const { return CarriedTool; }

	UFUNCTION(BlueprintPure, Category = "Rat|Tool Theft")
	bool IsDismantlingTool() const { return bDismantlingTool; }

	/** Returns the persistent home nest assigned to this rat. */
	AMouseRatNest* GetHomeNest() const
	{
		return HomeNest;
	}

	/** Returns this rat's configured identity data. */
	URatDefinition* GetRatDefinition() const
	{
		return RatDefinition;
	}

	/** Radius within which a player first becomes a threat to this rat. */
	float GetThreatDetectionRadius() const
	{
		return ThreatDetectionRadius;
	}

	/** Radius a detected threat must leave before the rat can become safe. */
	float GetLoseThreatRadius() const
	{
		return LoseThreatRadius;
	}

	/** Time the rat must remain safe before it resumes its food behavior. */
	float GetSafeTimeBeforeResume() const
	{
		return SafeTimeBeforeResume;
	}

	/** Desired horizontal distance from the threat for each flee destination. */
	float GetFleeDistance() const
	{
		return FleeDistance;
	}

	/**
	 * Assigns this rat's home nest.
	 * Must be executed by the server when changed during play.
	 */
	void SetHomeNest(AMouseRatNest* NewHomeNest);

	/**
	 * Returns whether the rat's collision capsule is within ExtraReach of a
	 * world-space point. ExtraReach is measured from the capsule surface.
	 */
	bool IsWithinReachOfPoint(
		const FVector& Point,
		float ExtraReach
	) const;

	/**
	 * Returns whether the rat's collision capsule is within PickupReach of
	 * the food actor's collision bounds.
	 */
	bool IsFoodWithinPickupRange(
		const AMouseFoodActor* Food
	) const;

	/**
	 * Attempts to pick up a food actor.
	 * Must be executed by the server.
	 */
	bool TryPickupFood(AMouseFoodActor* Food);

	/**
	 * Attempts to deposit the currently carried food in this rat's home nest.
	 * Must be executed by the server.
	 */
	bool TryDepositCarriedFood();

	/** Applies a bounded, horizontal velocity change on the server and suspends AI for the recovery window. */
	bool ApplyExternalHorizontalVelocityChange(const FVector& VelocityChange, float MaxSpeed, float RecoverySeconds);
	bool IsExternalMovementActive() const;

	UFUNCTION(BlueprintPure, Category = "Rat|Health")
	float GetHealth() const { return Health; }

	bool MeetsLiveCaptureHealthRequirement() const
	{
		return Health > 0.0f && Health <= LiveCaptureHealthLimit;
	}

	UFUNCTION(BlueprintPure, Category = "Rat|Health")
	float GetMaxHealth() const { return MaxHealth; }

	UFUNCTION(BlueprintPure, Category = "Rat|Bubble")
	bool IsBubbleWrapped() const { return bBubbleWrapped; }

	bool TryWrapInBubble(APawn* Source = nullptr);
	bool ApplyBubbleWind(const FVector& VelocityChange, APawn* Source = nullptr);
	bool ApplyVolleyWind(const FVector& VelocityChange, APawn* Source = nullptr);
	bool CanReceiveExternalLaunch() const;
	bool ApplyExternalLaunch(const FVector& Velocity, APawn* Deployer);
	/** Server-side flight lifetime, including the descent after a damaging wall hit. */
	bool IsInImpactFlight() const { return bImpactFlight; }
	const AMouseRatCharacter* GetLastFlightDefender() const { return LastBubbleDefender; }
	void SetBubbleCarried(bool bCarried);
	void ReleaseBubbleCarry(const FVector& Velocity, APawn* Source);
	void RedirectBubbleFlight(const FVector& Velocity, AMouseRatCharacter* Defender, AMouseMouseCharacter* Target);
	void RefreshBubbleVisibility(bool bVisible);
	void UpdateGentleBubble(const FVector& Push, float DeltaSeconds);
	void ShowHealthBar(float Seconds);
	bool IsVolleyRat() const;
	bool TryVolleyFlight(AActor& FlyingActor, const FVector& IncomingVelocity, const FHitResult& Hit,
		FMouseVolleyResult& OutResult);

	UFUNCTION(BlueprintImplementableEvent, Category = "Rat|Volley")
	void BP_OnVolley(const FVector& Direction);
	virtual void Interact_Implementation(AActor* Interactor) override;

	/**
	 * Converts this rat into a body and a card on the authoritative server.
	 * This is a server-only, one-way gameplay operation.
	 */
	bool TryCapture();
	bool TryCapture(const FRatCaptureContext& Context);

	/** Registers replicated properties */
	virtual void GetLifetimeReplicatedProps(
		TArray<FLifetimeProperty>& OutLifetimeProps
	) const override;

protected:
	virtual void BeginPlay() override;
	virtual void PostInitializeComponents() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Rat|Appearance")
	TObjectPtr<UMouseRatVisual> RatVisual;

	/** Point where carried items are attached */
	UPROPERTY(
		VisibleAnywhere,
		BlueprintReadOnly,
		Category = "Components"
	)
	TObjectPtr<USceneComponent> CarryPoint;

	/**
	 * Persistent level-instance relationship for this rat's home.
	 * If empty, the server AI may assign the closest available nest.
	 */
	UPROPERTY(
		EditInstanceOnly,
		Replicated,
		BlueprintReadOnly,
		Category = "Rat|Home"
	)
	TObjectPtr<AMouseRatNest> HomeNest;

	/** Food currently carried by this rat */
	UPROPERTY(
		Replicated,
		VisibleInstanceOnly,
		BlueprintReadOnly,
		Category = "Rat|Carry"
	)
	TObjectPtr<AMouseFoodActor> CarriedFood;

	UPROPERTY(Replicated, VisibleInstanceOnly, BlueprintReadOnly, Category = "Rat|Carry")
	TObjectPtr<AMouseDeployableCaptureTool> CarriedTool;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> DismantleIndicator;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rat|Volley")
	TObjectPtr<UStaticMeshComponent> VolleyBadge;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UMouseBubbleVisualComponent> BubbleVisual;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UMouseWorldStatusComponent> HealthBar;

	UPROPERTY(EditAnywhere, Replicated, BlueprintReadOnly, Category = "Rat|Health", meta = (ClampMin = "1"))
	float MaxHealth = 100.0f;

	UPROPERTY(EditAnywhere, Category = "Rat|Bubble")
	bool bCanBeBubbleWrapped = true;

	UPROPERTY(EditAnywhere, Category = "Rat|Bubble", meta = (ClampMin = "0.25"))
	float BubbleDuration = 12.0f;

	UPROPERTY(EditAnywhere, Category = "Rat|Bubble", meta = (ClampMin = "0", ClampMax = "50"))
	float BubbleFloatHeight = 25.0f;

	UPROPERTY(EditAnywhere, Category = "Rat|Bubble", meta = (ClampMin = "0", ClampMax = "45"))
	float BubbleDriftSpeed = 15.0f;

	UPROPERTY(EditAnywhere, Category = "Rat|Bubble", meta = (ClampMin = "1"))
	float BubbleMaxWindSpeed = 1650.0f;

	UPROPERTY(EditAnywhere, Category = "Rat|Bubble", meta = (ClampMin = "0.0"))
	float BubbleWindResponse = 1.15f;

	UPROPERTY(EditAnywhere, Category = "Rat|Bubble", meta = (ClampMin = "0.0"))
	float BubbleStaggerSeconds = 0.75f;

	UPROPERTY(EditAnywhere, Category = "Rat|Bubble")
	FRatBubbleImpactSettings BubbleImpactSettings;

	/** Pickup class spawned at this rat's location after a successful capture. */
	UPROPERTY(
		EditDefaultsOnly,
		BlueprintReadOnly,
		Category = "Rat|Capture"
	)
	TSubclassOf<AMouseRatCardActor> RatCardClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rat|Capture")
	TSubclassOf<AMouseCapturedRatActor> CapturedRatClass;

	/** Spawn offsets in the rat's local space. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rat|Capture")
	FVector CapturedBodyOffset = FVector(0, -42, 12);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rat|Capture")
	FVector CapturedCardOffset = FVector(0, 42, 20);

	/** Identity data copied to the RatCard when this rat is captured. */
	UPROPERTY(
		EditDefaultsOnly,
		BlueprintReadOnly,
		Category = "Rat|Identity"
	)
	TObjectPtr<URatDefinition> RatDefinition;

	/** Local forage radius. Zero keeps the unrestricted food search. */
	UPROPERTY(EditAnywhere, Category = "Rat|Food", meta = (ClampMin = "0"))
	float FoodSearchRadius = 0.0f;

	/** Radius around the nest's DepositPoint, or this rat's spawn location. */
	UPROPERTY(EditDefaultsOnly, Category = "Rat|Wandering", meta = (ClampMin = "0.0"))
	float WanderRadius = 500.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Rat|Wandering", meta = (ClampMin = "0.0"))
	float WanderPauseMin = 1.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Rat|Wandering", meta = (ClampMin = "0.0"))
	float WanderPauseMax = 3.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Rat|Wandering", meta = (ClampMin = "1.0"))
	float WanderAcceptanceRadius = 40.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Rat|Wandering", meta = (ClampMin = "0.25"))
	float WanderRetryInterval = 1.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Rat|Home", meta = (ClampMin = "0.5"))
	float SafeRouteRetryInterval = 1.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Rat|Home", meta = (ClampMin = "0.0"))
	float ReturnApproachRadius = 650.0f;

	/** Radius within which the server first detects a player as a threat. */
	UPROPERTY(
		EditAnywhere,
		BlueprintReadOnly,
		Category = "Rat|Threat",
		meta = (ClampMin = "0.0", UIMin = "0.0")
	)
	float ThreatDetectionRadius = 800.0f;

	/**
	 * Radius a detected player must leave before the rat begins its safe timer.
	 * Configure this greater than ThreatDetectionRadius to avoid boundary churn.
	 */
	UPROPERTY(
		EditAnywhere,
		BlueprintReadOnly,
		Category = "Rat|Threat",
		meta = (ClampMin = "0.0", UIMin = "0.0")
	)
	float LoseThreatRadius = 1100.0f;

	/** Consecutive safe time required before leaving the Fleeing state. */
	UPROPERTY(
		EditAnywhere,
		BlueprintReadOnly,
		Category = "Rat|Threat",
		meta = (ClampMin = "0.0", UIMin = "0.0")
	)
	float SafeTimeBeforeResume = 2.0f;

	/** Distance used when generating navigable flee targets away from a threat. */
	UPROPERTY(
		EditAnywhere,
		BlueprintReadOnly,
		Category = "Rat|Threat",
		meta = (ClampMin = "0.0", UIMin = "0.0")
	)
	float FleeDistance = 800.0f;

private:
	friend class AMouseRatAIController;
	friend class AMousePickupActor;
	friend class UMouseRatMovementComponent;

	bool CanBeginBubbleCapture() const;
	void RetryOverlappingLiveCaptureAreas();
	bool CommitCapture(const FRatCaptureContext& Context, int32 LockedImpactRoundId = INDEX_NONE);
	void ResolveBubbleDefeat();
	void ExpireBubble();
	void ClearBubble();
	void RecordBubbleImpact(const FHitResult& Hit, const FVector& IncomingVelocity, bool bLanding);
	void TrackBubbleHeight(double LocationZ);
	void ResetBubbleHeight();
	void StartImpactFlight(const FVector& Velocity, ERatFlightSource Source);
	void ClearFlightContact();
	bool FindBubbleSupport(FHitResult& Floor) const;
	void FinishImpactFlight();
	bool HandleBubbleFlightContact(const FHitResult& Hit, const FVector& Velocity);
	void UpdateBubbleFlightContact();

	UFUNCTION()
	void OnRep_BubbleWrapped();

	UFUNCTION(NetMulticast, Unreliable)
	void ShowVolleyCue(FVector_NetQuantizeNormal Direction);

	UFUNCTION()
	void ResetVolleyBadge();
	void SetVolleyPreparing(bool bPreparing);
	FTimerHandle VolleyCueTimer;

	UPROPERTY(ReplicatedUsing = ResetVolleyBadge)
	bool bVolleyPreparing = false;

	UFUNCTION()
	void OnRep_Health(float PreviousHealth);

	UPROPERTY(ReplicatedUsing = OnRep_Health)
	float Health = 100.0f;

	static constexpr float LiveCaptureHealthLimit = 10.0f;

	UPROPERTY(ReplicatedUsing = OnRep_BubbleWrapped)
	bool bBubbleWrapped = false;

	UPROPERTY(ReplicatedUsing = OnRep_BubbleWrapped)
	bool bBubbleCarried = false;

	UPROPERTY(Replicated)
	TObjectPtr<AMouseRatCharacter> LastBubbleDefender;

	UPROPERTY(Replicated)
	TObjectPtr<AMouseMouseCharacter> LastBubbleTarget;

	ECollisionResponse UnwrappedVisibility = ECR_Ignore;
	TWeakObjectPtr<AMousePackedPropShell> BubbleCarrier;
	TWeakObjectPtr<AActor> IgnoredFlightContact;
	TOptional<FVector> DeferredBubbleRedirect;
	FVector BubbleDrift = FVector::ZeroVector;
	double NextBubbleDriftTime = 0.0;
	double IgnoreFlightContactUntil = 0.0;
	bool bImpactFlight = false;
	bool bImpactDamageConsumed = false;
	ERatFlightSource FlightSource = ERatFlightSource::Bubble;
	bool bFlightHadBubble = false;
	double BubblePeakZ = 0.0;
	FTimerHandle BubbleExpiryTimer;
	FTimerHandle BubbleDefeatTimer;
	TOptional<FRatCaptureContext> PendingBubbleDefeat;
	int32 PendingBubbleDefeatRoundId = INDEX_NONE;

	bool TryStealTool(AMouseDeployableCaptureTool& Tool, uint32 ExpectedRevision);
	void DropCarriedTool();
	void DropCarriedPickups();
	void ForgetCarriedPickup(const AMousePickupActor* Pickup);
	void SetDismantlingTool(bool bDismantling);

	UFUNCTION()
	void OnRep_DismantlingTool();

	UPROPERTY(ReplicatedUsing = OnRep_DismantlingTool)
	bool bDismantlingTool = false;

	double ToolTheftCooldownEnd = 0.0;
	FVector SpawnLocation = FVector::ZeroVector;
	double ExternalMovementEndTime = -1.0;

	/**
	 * Returns whether the rat capsule is within ExtraReach of the supplied
	 * axis-aligned world bounds.
	 */
	bool IsWithinReachOfBounds(
		const FVector& BoundsOrigin,
		const FVector& BoundsExtent,
		float ExtraReach
	) const;

	/** Prevents overlapping capture areas from converting one rat more than once. */
	bool bCaptureInProgress = false;
};
