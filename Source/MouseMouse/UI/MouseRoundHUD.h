#pragma once

#include "Blueprint/UserWidget.h"
#include "Core/MouseMouseGameState.h"
#include "MouseRoundHUD.generated.h"

class UMouseRoundResult;
class UProgressBar;
class UTextBlock;

UCLASS(Abstract, Blueprintable)
class MOUSEMOUSE_API UMouseRoundHUD : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void BindGameState(AGameStateBase* GameState);
	void UnbindGameState();
	void RefreshFromGameState();
	void RefreshResult(ERoundPhase Phase, const FText& ProgressText);

	UFUNCTION()
	void HandleCollectionProgressChanged(const FMouseRatCollectionProgress& NewProgress);

	UFUNCTION()
	void HandleRoundStateChanged(const FMouseRoundState& PreviousState, const FMouseRoundState& NewState);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> CollectionText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> CollectionBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PhaseText;

	UPROPERTY(EditDefaultsOnly, Category = "Round|UI")
	TSubclassOf<UMouseRoundResult> RoundResultClass;

	UPROPERTY(Transient)
	TObjectPtr<UMouseRoundResult> RoundResult;

	TWeakObjectPtr<AMouseMouseGameState> BoundGameState;
	FDelegateHandle GameStateSetHandle;
};
