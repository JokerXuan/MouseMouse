#pragma once

#include "Core/MouseMouseGameState.h"
#include "GameFramework/Actor.h"
#include "Interaction/MouseInteractable.h"
#include "MouseBlowerUpgradeStation.generated.h"

class UStaticMeshComponent;
class UMouseMapTextComponent;
class ATargetPoint;
class AMouseLaunchPad;

UENUM(BlueprintType)
enum class EMouseTeamUpgrade : uint8
{
	BelchBlower,
	LaunchPad
};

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

	bool SellsLaunchPad() const { return Upgrade == EMouseTeamUpgrade::LaunchPad; }
	int32 GetUpgradePrice() const { return FMath::Max(1, SellsLaunchPad() ? LaunchPadPrice : UpgradePrice); }

	UPROPERTY(EditAnywhere, Category = "Team Upgrade")
	EMouseTeamUpgrade Upgrade = EMouseTeamUpgrade::BelchBlower;

	UPROPERTY(EditAnywhere, Category = "Team Upgrade", meta = (ClampMin = "1", EditCondition = "Upgrade == EMouseTeamUpgrade::LaunchPad"))
	int32 LaunchPadPrice = 3;

	UPROPERTY(EditInstanceOnly, Category = "Team Upgrade", meta = (EditCondition = "Upgrade == EMouseTeamUpgrade::LaunchPad"))
	TObjectPtr<ATargetPoint> SupplyPoint;

	UPROPERTY(EditAnywhere, Category = "Team Upgrade", meta = (EditCondition = "Upgrade == EMouseTeamUpgrade::LaunchPad"))
	TSubclassOf<AMouseLaunchPad> SupplyClass;

	UFUNCTION(BlueprintPure, Category = "Blower|Upgrade")
	EMouseBlowerPurchaseResult GetLastResult() const { return LastResult; }

protected:
	virtual void PostRegisterAllComponents() override;
	virtual void OnConstruction(const FTransform& Transform) override;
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
	TObjectPtr<UMouseMapTextComponent> PanelLabel;

	UPROPERTY(EditAnywhere, Category = "Blower|Upgrade", meta = (ClampMin = "1", EditCondition = "Upgrade == EMouseTeamUpgrade::BelchBlower"))
	int32 UpgradePrice = 2;

	UPROPERTY(ReplicatedUsing = RefreshSign)
	EMouseBlowerPurchaseResult LastResult = EMouseBlowerPurchaseResult::None;

	TWeakObjectPtr<AMouseMouseGameState> BoundGameState;
	FDelegateHandle GameStateSetHandle;
};
