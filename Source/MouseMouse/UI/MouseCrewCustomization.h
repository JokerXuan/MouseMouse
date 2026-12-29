#pragma once

#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Player/MouseAppearance.h"
#include "MouseCrewCustomization.generated.h"

class UHorizontalBox;
class UScrollBox;
class UTextBlock;
class UVerticalBox;
class UViewport;

// Carry the choice on the button itself, without relying on selection indices or widget names.
UCLASS()
class UMouseCrewButton : public UButton
{
	GENERATED_BODY()
public:
	UMouseCrewButton();
	void Bind(TFunction<void()> Action);

private:
	UFUNCTION()
	void Invoke();
	TFunction<void()> Click;
};

UCLASS(Abstract, Blueprintable)
class UMouseCrewCustomization : public UUserWidget
{
	GENERATED_BODY()
public:
	void SaveFinished(bool bSuccess);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Key) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Mouse) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Mouse) override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Mouse) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Mouse) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& Event) override;

private:
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UViewport> Studio;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UVerticalBox> Categories;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UScrollBox> Options;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UHorizontalBox> Colors;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UHorizontalBox> Samples;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> Caption;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> DyeLabel;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UTextBlock> Notice;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UMouseCrewButton> Shuffle;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UMouseCrewButton> ResetLook;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UMouseCrewButton> Cancel;
	UPROPERTY(meta=(BindWidget))
	TObjectPtr<UMouseCrewButton> SaveLook;

	UPROPERTY(Transient)
	TObjectPtr<UMouseWardrobe> Book;
	UPROPERTY(Transient)
	TObjectPtr<AMouseCrewPreview> Model;

	FMouseCharacterAppearance Draft;
	EMouseSlot Category = EMouseSlot::Head;
	EMouseSlot DyeSlot = EMouseSlot::Body;
	// Framing includes the tallest head accessory at the default zoom.
	static constexpr float DefaultDistance = 190.f;
	float Distance = DefaultDistance;
	float Yaw = -12;
	bool bDragging = false;
	bool bSaving = false;
	FRandomStream Stream;

	void SetCategory(EMouseSlot Slot);
	void Choose(EMouseSlot Slot, FName Id);
	void Update(bool bDress = true);
	void UpdateCamera();
	void Close();
	void Submit();
};
