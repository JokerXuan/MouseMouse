#pragma once

#include "Items/MousePickupActor.h"
#include "MousePlaceablePickup.generated.h"

class AMouseMouseCharacter;
class UMaterialInterface;

/** Local hold preview and authoritative placement shared by traps, cages and pads. */
UCLASS(Abstract)
class MOUSEMOUSE_API AMousePlaceablePickup : public AMousePickupActor
{
	GENERATED_BODY()

public:
	virtual void PrimaryUseStarted() override;
	virtual void PrimaryUseTriggered() override;
	virtual void PrimaryUseCompleted() override;
	void CancelPlacementPreview() { EndLocalPrimaryUse(); }

protected:
	virtual bool IsHeldForPlacement() const PURE_VIRTUAL(AMousePlaceablePickup::IsHeldForPlacement, return false;);
	virtual void OnPlaced(AMouseMouseCharacter& Deployer) PURE_VIRTUAL(AMousePlaceablePickup::OnPlaced, );
	virtual bool AcceptsSurface(const FHitResult& Hit) const { return true; }
	virtual void OnPreviewCreated(UStaticMeshComponent& Preview) {}
	float GetPlacementGroundOffset() const;
	void EndLocalPrimaryUse();

	/** Seconds the player must hold primary use before placement preview begins. */
	UPROPERTY(
		EditAnywhere,
		BlueprintReadOnly,
		Category = "Capture|Deploy",
		meta = (ClampMin = "0.0", UIMin = "0.0")
	)
	float HoldToDeployTime = 0.4f;

	/** Maximum camera-to-surface trace distance for a deployment. */
	UPROPERTY(
		EditAnywhere,
		BlueprintReadOnly,
		Category = "Capture|Deploy",
		meta = (ClampMin = "0.0", UIMin = "0.0")
	)
	float MaxDeployDistance = 500.0f;

	/** Steepest walkable surface angle on which this tool may be deployed. */
	UPROPERTY(
		EditAnywhere,
		BlueprintReadOnly,
		Category = "Capture|Deploy",
		meta = (ClampMin = "0.0", ClampMax = "89.0", UIMin = "0.0", UIMax = "89.0")
	)
	float MaxGroundSlopeAngle = 45.0f;

	/** Optional material for a locally valid placement preview. */
	UPROPERTY(
		EditDefaultsOnly,
		BlueprintReadOnly,
		Category = "Capture|Preview"
	)
	TObjectPtr<UMaterialInterface> ValidPreviewMaterial;

	/** Optional material for a locally invalid placement preview. */
	UPROPERTY(
		EditDefaultsOnly,
		BlueprintReadOnly,
		Category = "Capture|Preview"
	)
	TObjectPtr<UMaterialInterface> InvalidPreviewMaterial;

	/** Owning-client presentation hook for a local placement candidate. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Capture|Preview")
	void BP_OnPlacementPreviewUpdated(
		const FTransform& PreviewTransform,
		bool bIsValid
	);

	/** Owning-client presentation hook when a local placement preview ends. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Capture|Preview")
	void BP_OnPlacementPreviewEnded();

	/** Final one-shot client request; the server rebuilds and validates it. */
	UFUNCTION(Server, Reliable)
	void ServerRequestDeploy(FTransform CandidateTransform);

private:
	bool IsLocallyHeldByPlayer() const;
	bool GetLocalPlacementView(
		FVector& OutLocation,
		FVector& OutDirection
	) const;
	bool FindValidPlacementTransform(
		AMouseMouseCharacter* Holder,
		const FVector& ViewLocation,
		const FVector& ViewDirection,
		FTransform& OutTransform
	) const;
	bool IsPlacementAreaClear(
		const FTransform& PlacementTransform,
		AMouseMouseCharacter* Holder
	) const;
	FVector GetPlacementCollisionExtent() const;
	FVector GetPlacementCollisionCenter(
		const FTransform& PlacementTransform
	) const;

	void BeginLocalPrimaryUse();
	void UpdateLocalPlacementPreview(
		const FTransform& PreviewTransform,
		bool bIsValid
	);
	void CreatePlacementPreviewMesh();
	void DestroyPlacementPreviewMesh();

	void TryDeployOnServer(const FTransform& CandidateTransform);
	bool ValidateDeployRequest(
		AMouseMouseCharacter* Holder,
		const FTransform& CandidateTransform,
		FTransform& OutPlacementTransform
	) const;
	void MoveIntoDeployedWorldState(
		const FTransform& PlacementTransform
	);

	/** Runtime-only component created exclusively by the locally owning player. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> PlacementPreviewMesh;

	bool bPrimaryUseHeld = false;
	bool bPlacementMode = false;
	bool bHasValidPlacement = false;
	float PrimaryUseStartTime = 0.0f;
	FTransform LocalPlacementTransform;
};
