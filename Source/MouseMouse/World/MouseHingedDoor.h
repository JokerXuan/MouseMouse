#pragma once

#include "GameFramework/Actor.h"
#include "Interaction/MouseInteractable.h"
#include "MouseHingedDoor.generated.h"

class USoundBase;
class UStaticMeshComponent;
class UMouseMapTextComponent;

/** Place the origin at the bottom hinge. Local +X runs along the closed leaf. */
UCLASS()
class MOUSEMOUSE_API AMouseHingedDoor : public AActor, public IMouseInteractable
{
	GENERATED_BODY()

public:
	AMouseHingedDoor();
	virtual void PostRegisterAllComponents() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Interact_Implementation(AActor* Interactor) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditAnywhere, Category="Door", meta=(ClampMin="10"))
	float Width = 128.f;

	UPROPERTY(EditAnywhere, Category="Door", meta=(ClampMin="10"))
	float Height = 230.f;

	UPROPERTY(EditAnywhere, Category="Door", meta=(ClampMin="-150", ClampMax="150"))
	float SwingDegrees = 90.f;

	UPROPERTY(EditAnywhere, Category="Door")
	bool bInitiallyOpen = false;

	/** A decorative appliance hatch still responds to the interaction trace. */
	UPROPERTY(EditAnywhere, Category="Door")
	bool bDisplayOnly = false;

	UPROPERTY(EditAnywhere, Category="Door")
	TObjectPtr<USoundBase> LatchSound;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Door")
	TObjectPtr<UStaticMeshComponent> Panel;

	UFUNCTION(BlueprintPure, Category="Door")
	bool IsOpen() const { return bOpen; }

private:
	void SetAngle(float Angle);
	bool CanSwing(float From, float To) const;

	UFUNCTION()
	void OnRep_Open();
	void RefreshDoorLabels();

	UFUNCTION()
	void OnRep_Angle();

	UPROPERTY(VisibleAnywhere, Category="Door")
	TObjectPtr<USceneComponent> Hinge;

	UPROPERTY(VisibleAnywhere, Category="Door")
	TObjectPtr<UStaticMeshComponent> Handle;

	UPROPERTY(VisibleAnywhere, Category="Door")
	TArray<TObjectPtr<UMouseMapTextComponent>> DoorLabels;

	UPROPERTY(ReplicatedUsing=OnRep_Open)
	bool bOpen = false;

	/** Actual server pose. A pawn can stop the leaf partway through a swing. */
	UPROPERTY(ReplicatedUsing=OnRep_Angle)
	float ServerAngle = 0.f;
};
