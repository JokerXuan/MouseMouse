#pragma once

#include "GameFramework/Actor.h"
#include "Interaction/MouseInteractable.h"
#include "MouseRoundExit.generated.h"

class UStaticMeshComponent;
class UMouseMapTextComponent;

UENUM()
enum class EMouseRoundExitStatus : uint8
{
	Ready,
	WaitingForPress,
	Travelling,
	Failed
};

/** Optional level station. The host uses the normal interact input to replay the map. */
UCLASS()
class MOUSEMOUSE_API AMouseRoundExit : public AActor, public IMouseInteractable
{
	GENERATED_BODY()

public:
	AMouseRoundExit();
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	friend class AMouseMouseGameMode;

	void SetStatus(EMouseRoundExitStatus NewStatus);

	UFUNCTION()
	void OnRep_Status();

	UPROPERTY(VisibleAnywhere, Category = "Round")
	TObjectPtr<UStaticMeshComponent> Panel;

	UPROPERTY(VisibleAnywhere, Category = "Round")
	TObjectPtr<UMouseMapTextComponent> PanelLabel;

	UPROPERTY(ReplicatedUsing = OnRep_Status)
	EMouseRoundExitStatus Status = EMouseRoundExitStatus::Ready;
};
