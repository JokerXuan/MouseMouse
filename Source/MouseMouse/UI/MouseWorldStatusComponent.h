#pragma once

#include "Blueprint/UserWidget.h"
#include "Components/WidgetComponent.h"
#include "MouseWorldStatusComponent.generated.h"

class SProgressBar;
class STextBlock;

UCLASS()
class UMouseWorldStatusWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetStatus(const FText& Text, float Fraction);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	TSharedPtr<STextBlock> Label;
	TSharedPtr<SProgressBar> Progress;
};

/** Local billboard. A negative fraction hides the progress bar. */
UCLASS()
class MOUSEMOUSE_API UMouseWorldStatusComponent : public UWidgetComponent
{
	GENERATED_BODY()

public:
	UMouseWorldStatusComponent();
	void ShowStatus(const FText& Text, float Fraction, float Seconds);

protected:
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

private:
	void UpdateBillboard();
	FTimerHandle BillboardTimer;
	double VisibleUntil = 0.0;
};
