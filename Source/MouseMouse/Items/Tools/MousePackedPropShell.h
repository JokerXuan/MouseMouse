#pragma once

#include "GameFramework/Actor.h"
#include "MousePackedPropShell.generated.h"

class UMouseBubbleVisualComponent;

/** A timed visual attachment that leaves the original physics object in place. */
UCLASS()
class AMousePackedPropShell : public AActor
{
	GENERATED_BODY()

public:
	AMousePackedPropShell();
	static void TryPack(UPrimitiveComponent& Prop, float MaxMass);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void ApplyShellSize();

	UFUNCTION()
	void OnTargetDestroyed(AActor* DestroyedActor);

	UPROPERTY()
	TObjectPtr<UMouseBubbleVisualComponent> Visual;

	UPROPERTY(ReplicatedUsing = ApplyShellSize)
	float ShellRadius = 26.0f;

	TWeakObjectPtr<AActor> Target;
};
