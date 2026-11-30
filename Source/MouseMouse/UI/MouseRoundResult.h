#pragma once

#include "Blueprint/UserWidget.h"
#include "MouseRoundResult.generated.h"

class UTextBlock;
class UWidgetAnimation;

UCLASS(Abstract, Blueprintable)
class MOUSEMOUSE_API UMouseRoundResult : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetCollectionText(const FText& Text);

protected:
	virtual void NativeConstruct() override;

private:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ResultCollectionText;

	UPROPERTY(Transient, meta = (BindWidgetAnim))
	TObjectPtr<UWidgetAnimation> VictoryFadeIn;
};
