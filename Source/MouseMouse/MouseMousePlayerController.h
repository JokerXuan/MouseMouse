// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "MouseMousePlayerController.generated.h"

class UInputMappingContext;
class UMouseRoundHUD;
class UUserWidget;
class UMouseCrewCustomization;
class AMouseCrewPlayerState;

/**
 *  Simple first person Player Controller
 *  Manages the input mapping context.
 *  Overrides the Player Camera Manager class.
 */
UCLASS(abstract)
class MOUSEMOUSE_API AMouseMousePlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:

	/** Constructor */
	AMouseMousePlayerController();

	void OpenCrewEditor();
	void CloseCrewEditor();
	void FinishAppearanceSave(bool bSaved);

protected:

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** Gameplay initialization */
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

	/** Input mapping context setup */
	virtual void SetupInputComponent() override;

private:
	void RestoreCrewProfile();
	TWeakObjectPtr<AMouseCrewPlayerState> RestoredState;
	bool bPreviousCursor = false;

	UPROPERTY(EditDefaultsOnly, Category="Crew")
	TSubclassOf<UMouseCrewCustomization> CustomizationClass;

	UPROPERTY(Transient)
	TObjectPtr<UMouseCrewCustomization> CrewEditor;

	void UpdateTargetStatus();
	FTimerHandle TargetStatusTimer;

	UPROPERTY(EditDefaultsOnly, Category = "Round|UI")
	TSubclassOf<UMouseRoundHUD> RoundHUDClass;

	UPROPERTY(Transient)
	TObjectPtr<UMouseRoundHUD> RoundHUD;
};
