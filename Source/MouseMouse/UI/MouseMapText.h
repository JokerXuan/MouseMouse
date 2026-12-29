#pragma once

#include "CoreMinimal.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/Actor.h"
#include "MouseMapText.generated.h"

namespace MouseMapText
{
	/** Local text only. Servers replicate the gameplay state, never a translated string. */
	MOUSEMOUSE_API FText Get(const FString& Key);
}

/** World-space lettering using Slate's composite font and fallback glyphs. */
UCLASS()
class MOUSEMOUSE_API UMouseMapTextComponent : public UWidgetComponent
{
	GENERATED_BODY()

public:
	UMouseMapTextComponent();
	void ConfigurePanel();
	void SetCaption(const FText& InCaption);
	const FText& GetCaption() const { return Caption; }

protected:
	virtual void OnRegister() override;

private:
	void DrawCaption();

	bool bPanel = false;
	FText Caption;
};

/** A fixed wall sign, keyed independently of its editor label. */
UCLASS()
class MOUSEMOUSE_API AMouseMapSign : public AActor
{
	GENERATED_BODY()

public:
	AMouseMapSign();
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sign")
	FString LabelKey;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Sign")
	TObjectPtr<UMouseMapTextComponent> Lettering;

private:
	virtual void PostRegisterAllComponents() override;
};
