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
#include "Widgets/Input/SVirtualJoystick.h"

AMouseMousePlayerController::AMouseMousePlayerController()
{
	// set the player camera manager class
	PlayerCameraManagerClass = AMouseMouseCameraManager::StaticClass();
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
	GetWorldTimerManager().ClearTimer(TargetStatusTimer);
	Super::EndPlay(EndPlayReason);
}

void AMouseMousePlayerController::UpdateTargetStatus()
{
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
