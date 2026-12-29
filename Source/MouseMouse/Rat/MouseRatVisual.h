#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/DataAsset.h"
#include "Engine/NetSerialization.h"
#include "MouseRatVisual.generated.h"

class AMouseRatCharacter;
class UAnimSequence;
class APawn;

/** Local presentation inputs, copied before parallel pose evaluation. Angles in degrees. */
struct FMouseRatAttention
{
	float Weight = 0;
	float Yaw = 0;
	float Pitch = 0;
	float Ears = 0;
	float EarsOffset = 0;
	float Sniff = 0;
	FVector2D Iris = FVector2D::ZeroVector;
};

UCLASS(Transient, Blueprintable)
class MOUSEMOUSE_API UMouseRatAnim : public UAnimInstance
{
	GENERATED_BODY()
protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};

/** In-place actions and their authored contact distances, specific to one rig. */
UCLASS(BlueprintType)
class MOUSEMOUSE_API UMouseRatVisualProfile : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rig")
	TObjectPtr<USkeletalMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rig")
	TSubclassOf<UMouseRatAnim> AnimClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rig")
	TMap<FName, TObjectPtr<UAnimSequence>> Motions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gait")
	TMap<FName, float> StrideCm;

	/** Capsule half height at which this asset displays at its authored size. */
	UPROPERTY(EditAnywhere, Category="Fit", meta=(ClampMin="1"))
	float ReferenceHalfHeight = 36.96f;

	UPROPERTY(EditAnywhere, Category="Fit", meta=(ClampMin="0.1"))
	float VisualScale = 1;

	/** Horizontal reach of this rig, excluding the flexible tail. */
	UPROPERTY(EditAnywhere, Category="Fit", meta=(ClampMin="0"))
	float BodyReachCm = 28;

	/** Local adaptations for the standard rig. Leave neutral on unrelated skeletons. */
	UPROPERTY(EditAnywhere, Category="Fit", meta=(ClampMin="0.8", ClampMax="1.35"))
	float TrunkWidth = 1;

	UPROPERTY(EditAnywhere, Category="Fit", meta=(ClampMin="-2", ClampMax="3"))
	float ShortenLegsCm = 0;

	UPROPERTY(EditAnywhere, Category="Gait", meta=(ClampMin="0.7", ClampMax="1.25"))
	float StepLength = 1;

	UPROPERTY(EditAnywhere, Category="Fit", meta=(ClampMin="0.1"))
	float CapturedScale = .72f;

	/** Incisor contact in reference mesh space (cm). Zero disables the tool pose. */
	UPROPERTY(EditAnywhere, Category="Fit")
	FVector TrapBite = FVector::ZeroVector;
};

/** Only transitions are replicated. Animation never writes movement, AI or collision. */
UCLASS()
class MOUSEMOUSE_API UMouseRatVisual : public USkeletalMeshComponent
{
	GENERATED_BODY()
public:
	UMouseRatVisual();
	void Configure(UMouseRatVisualProfile* InProfile);
	const FMouseRatAttention& GetAttention() const { return Attention; }
	APawn* GetLookTarget() const { return LookTarget.Get(); }
	void RememberSurface(const FHitResult& Hit);
	void OnToolDeposited();
	virtual void FinalizeBoneTransform() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	virtual void TickComponent(float Delta, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

	UPROPERTY(Transient, ReplicatedUsing=ApplyProfile, BlueprintReadOnly, Category="Appearance")
	TObjectPtr<UMouseRatVisualProfile> Profile;

	UPROPERTY(Transient, Replicated, BlueprintReadOnly, Category="Appearance")
	FName Motion;

	UPROPERTY(Transient, Replicated)
	double StartedAt = 0;

	UPROPERTY(Transient, Replicated)
	FVector_NetQuantizeNormal SurfaceNormal = FVector::ZeroVector;

private:
	UFUNCTION()
	void ApplyProfile();
	void Sample(const AMouseRatCharacter& Rat);
	void UpdateAttention(float Delta);
	void UpdateLids(double Clock);
	void UpdateToolGrip(const AMouseRatCharacter& Rat);

	FVector BiteInJaw = FVector::ZeroVector;
	TOptional<FTransform> OriginalCarryPoint;
	double DepositUntil = 0;
	double CelebrateUntil = 0;
	bool bWasCarrying = false;

	// Only the selected pawn and onset change on the wire. Never send bone transforms.
	UPROPERTY(Transient, Replicated)
	TObjectPtr<APawn> LookTarget;

	UPROPERTY(Transient, Replicated)
	double NoticedAt = 0;

	FMouseRatAttention Attention;
	float LidClosure = 0;

	FVector ContactLocation = FVector::ZeroVector;

	float PreviousHealth = 0;
	double PreviousYaw = 0;
	double HitUntil = 0;
	double LandUntil = 0;
	double ChewUntil = 0;
	double AlarmUntil = 0;
	double TurnUntil = 0;
	bool bAirborne = false;
	bool bFleeing = false;
	bool bFood = false;
	bool bSampled = false;
};
