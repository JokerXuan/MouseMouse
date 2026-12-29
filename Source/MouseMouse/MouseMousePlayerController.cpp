// Copyright Epic Games, Inc. All Rights Reserved.


#include "MouseMousePlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "MouseMouseCameraManager.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraComponent.h"
#include "Interaction/MouseInteractionComponent.h"
#include "Items/RatBody/MouseCapturedRatActor.h"
#include "MouseMouse.h"
#include "MouseMouseCharacter.h"
#include "Rat/MouseRatCharacter.h"
#include "TimerManager.h"
#include "UI/MouseRoundHUD.h"
#include "UI/MouseCrewCustomization.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Input/SVirtualJoystick.h"

AMouseMousePlayerController::AMouseMousePlayerController()
{
	// set the player camera manager class
	PlayerCameraManagerClass = AMouseMouseCameraManager::StaticClass();
	static ConstructorHelpers::FClassFinder<UMouseCrewCustomization> EditorClass(
		TEXT("/Game/MouseGame/UI/WBP_CrewCustomization"));
	CustomizationClass = EditorClass.Class;
}

void AMouseMousePlayerController::BeginPlay()
{
	Super::BeginPlay();

	
	// only spawn touch controls on local player controllers
	if (SVirtualJoystick::ShouldDisplayTouchInterface() && IsLocalPlayerController())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogMouseMouse, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}

	if (IsLocalPlayerController() && GetLocalPlayer() && RoundHUDClass && !RoundHUD)
	{
		RoundHUD = CreateWidget<UMouseRoundHUD>(this, RoundHUDClass);
		if (RoundHUD && !RoundHUD->AddToPlayerScreen())
		{
			RoundHUD = nullptr;
		}
	}

	if (IsLocalPlayerController() && GetLocalPlayer())
	{
		GetWorldTimerManager().SetTimer(TargetStatusTimer, this, &ThisClass::UpdateTargetStatus, 0.1f, true);
	}
}

void AMouseMousePlayerController::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	CloseCrewEditor();
	GetWorldTimerManager().ClearTimer(TargetStatusTimer);
	Super::EndPlay(EndPlayReason);
}

void AMouseMousePlayerController::RestoreCrewProfile()
{
	auto* State = GetPlayerState<AMouseCrewPlayerState>();
	auto* CrewPawn = Cast<AMouseMouseCharacter>(GetPawn());
	if (State && RestoredState.Get() != State && CrewPawn && CrewPawn->IsLocallyControlled() &&
		State->GetPawn() == CrewPawn && CrewPawn->GetPlayerState() == State && CrewPawn->Crew->Wardrobe && !State->Appearance.Parts.IsEmpty())
	{
		RestoredState = State;
		State->RestorePersonalLook();
	}
}

void AMouseMousePlayerController::OpenCrewEditor()
{
	if (!IsLocalPlayerController() || CrewEditor || !CustomizationClass || !GetLocalPlayer()) { return; }
	RestoreCrewProfile();
	auto* CrewPawn = Cast<AMouseMouseCharacter>(GetPawn());
	auto* State = GetPlayerState<AMouseCrewPlayerState>();
	if (!CrewPawn || !State || State != RestoredState.Get() || State->IsSaving() ||
		CrewPawn->GetPlayerState() != State || State->GetPawn() != CrewPawn ||
		!CrewPawn->Crew->Wardrobe || !CrewPawn->Crew->Wardrobe->Accepts(State->Appearance))
	{
		return;
	}
	CrewEditor = CreateWidget<UMouseCrewCustomization>(this, CustomizationClass);
	if (!CrewEditor || !CrewEditor->AddToPlayerScreen(100))
	{
		CrewEditor = nullptr;
		return;
	}
	CrewPawn->CancelToolInput();
	CrewPawn->DisableInput(this);
	FlushPressedKeys();
	SetIgnoreMoveInput(true);
	SetIgnoreLookInput(true);
	bPreviousCursor = bShowMouseCursor;
	bShowMouseCursor = true;
	SetInputMode(FInputModeUIOnly().SetWidgetToFocus(CrewEditor->TakeWidget()).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
}

void AMouseMousePlayerController::CloseCrewEditor()
{
	if (!CrewEditor) { return; }
	CrewEditor->RemoveFromParent();
	CrewEditor = nullptr;
	FlushPressedKeys();
	if (APawn* CrewPawn = GetPawn()) { CrewPawn->EnableInput(this); }
	SetIgnoreMoveInput(false);
	SetIgnoreLookInput(false);
	bShowMouseCursor = bPreviousCursor;
	SetInputMode(FInputModeGameOnly());
}

void AMouseMousePlayerController::FinishAppearanceSave(bool bSaved)
{
	if (CrewEditor) { CrewEditor->SaveFinished(bSaved); }
}

void AMouseMousePlayerController::UpdateTargetStatus()
{
	// Controller, pawn, and replicated PlayerState can arrive in any order.
	if (RestoredState.Get() != PlayerState) { RestoreCrewProfile(); }
	if (CrewEditor) { return; }
	AMouseMouseCharacter* PlayerCharacter = Cast<AMouseMouseCharacter>(GetPawn());
	const UCameraComponent* Camera = PlayerCharacter ? PlayerCharacter->GetFirstPersonCameraComponent() : nullptr;
	if (!Camera)
	{
		return;
	}
	PlayerCharacter->UpdateLocalThrowCharge();

	const UMouseInteractionComponent* Interaction = PlayerCharacter->GetInteractionComponent();
	if (AMouseCapturedRatActor* Body = Interaction ? Cast<AMouseCapturedRatActor>(Interaction->FindInteractable()) : nullptr)
	{
		Body->ShowDefeatStatus(0.25f);
		return;
	}

	const FVector Start = Camera->GetComponentLocation();
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(AimedRatStatus), false, PlayerCharacter);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, Start, Start + Camera->GetForwardVector() * 1050.0,
		FCollisionObjectQueryParams(ECC_Pawn), Query))
	{
		return;
	}

	if (AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(Hit.GetActor()))
	{
		FCollisionQueryParams SightQuery(Query);
		SightQuery.AddIgnoredActor(Rat);
		if (!GetWorld()->LineTraceTestByChannel(Start, Hit.ImpactPoint, ECC_Visibility, SightQuery))
		{
			Rat->ShowHealthBar(0.25f);
		}
	}
}

void AMouseMousePlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		InputComponent->BindKey(EKeys::C, IE_Pressed, this, &ThisClass::OpenCrewEditor);
		// Add Input Mapping Context
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!SVirtualJoystick::ShouldDisplayTouchInterface())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}
	
}
