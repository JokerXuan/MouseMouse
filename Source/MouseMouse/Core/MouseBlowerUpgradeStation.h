#pragma once

#include "Core/MouseMouseGameState.h"
#include "GameFramework/Actor.h"
#include "Interaction/MouseInteractable.h"
#include "MouseBlowerUpgradeStation.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;

UENUM(BlueprintType)
enum class EMouseBlowerPurchaseResult : uint8
{
	None,
	Unavailable,
	InsufficientChips,
	SaveFailed,
	Purchased
};

UCLASS()
class MOUSEMOUSE_API AMouseBlowerUpgradeStation : public AActor, public IMouseInteractable
{
	GENERATED_BODY()

public:
	AMouseBlowerUpgradeStation();
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	int32 GetUpgradePrice() const { return FMath::Max(1, UpgradePrice); }

	UFUNCTION(BlueprintPure, Category = "Blower|Upgrade")
	EMouseBlowerPurchaseResult GetLastResult() const { return LastResult; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
	void BindGameState(AGameStateBase* NewState);
	void UnbindGameState();

	UFUNCTION()
	void RefreshSign();

	UFUNCTION()
	void HandleRoundChanged(const FMouseRoundState& Previous, const FMouseRoundState& Current);

	UFUNCTION()
	void HandleBalanceChanged(int32 NewBalance);

	UPROPERTY(VisibleAnywhere, Category = "Blower|Upgrade")
	TObjectPtr<UStaticMeshComponent> Panel;

	UPROPERTY(VisibleAnywhere, Category = "Blower|Upgrade")
	TObjectPtr<UTextRenderComponent> Sign;

	UPROPERTY(EditAnywhere, Category = "Blower|Upgrade", meta = (ClampMin = "1"))
	int32 UpgradePrice = 2;

	UPROPERTY(ReplicatedUsing = RefreshSign)
	EMouseBlowerPurchaseResult LastResult = EMouseBlowerPurchaseResult::None;

	TWeakObjectPtr<AMouseMouseGameState> BoundGameState;
	FDelegateHandle GameStateSetHandle;
};
