// Copyright Epic Games, Inc. All Rights Reserved.

#include "MouseMouseCharacter.h"
#include "Player/MouseAppearance.h"

#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interaction/MouseInteractionComponent.h"
#include "Interaction/MouseInteractable.h"
#include "World/MouseHingedDoor.h"
#include "Net/UnrealNetwork.h"
#include "Items/MousePickupActor.h"
#include "Items/MousePlaceablePickup.h"
#include "Items/Tools/MouseRatBlowerActor.h"
#include "Items/Tools/MouseBubbleVisualComponent.h"
#include "Items/Tools/MousePackedPropShell.h"
#include "TimerManager.h"

#include "MouseMouse.h"

AMouseMouseCharacter::AMouseMouseCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(55.f, 96.0f);

	ControlBubbleVisual = CreateDefaultSubobject<UMouseBubbleVisualComponent>(TEXT("Control Bubble"));
	ControlBubbleVisual->SetupAttachment(GetRootComponent());
	ControlBubbleVisual->SetVisibility(false);
	
	// Create the interaction component
	InteractionComponent = CreateDefaultSubobject<UMouseInteractionComponent>(TEXT("Interaction Component"));

	// Create the first person mesh that will be viewed only by this character's owner
	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("First Person Mesh"));

	FirstPersonMesh->SetupAttachment(GetMesh());
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(FName("NoCollision"));

	// Create the Camera Component	
	FirstPersonCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("First Person Camera"));
	FirstPersonCameraComponent->SetupAttachment(FirstPersonMesh, FName("head"));
	FirstPersonCameraComponent->SetRelativeLocationAndRotation(FVector(-2.8f, 5.89f, 0.0f), FRotator(0.0f, 90.0f, -90.0f));
	FirstPersonCameraComponent->bUsePawnControlRotation = true;
	FirstPersonCameraComponent->bEnableFirstPersonFieldOfView = true;
	FirstPersonCameraComponent->bEnableFirstPersonScale = true;
	FirstPersonCameraComponent->FirstPersonFieldOfView = 70.0f;
	FirstPersonCameraComponent->FirstPersonScale = 0.6f;

	// Create the point where held objects will be attached
	HoldPoint = CreateDefaultSubobject<USceneComponent>(TEXT("Hold Point"));
	HoldPoint->SetupAttachment(FirstPersonCameraComponent);
	HoldPoint->SetRelativeLocation(FVector(80.0f, 0.0f, -20.0f));

	// configure the character comps
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	Crew = CreateDefaultSubobject<UMouseCrewMesh>(TEXT("Crew"));
	Crew->SetupAttachment(GetMesh());

	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// Configure character movement
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	GetCharacterMovement()->AirControl = 0.5f;
}

void AMouseMouseCharacter::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps
) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(
		AMouseMouseCharacter,
		HeldActor
	);
	DOREPLIFETIME(AMouseMouseCharacter, bBubbleControlled);
}

bool AMouseMouseCharacter::CanReceiveVolleyEffect() const
{
	return IsValid(GetController()) && !IsActorBeingDestroyed() && GetCharacterMovement()->IsActive();
}

void AMouseMouseCharacter::ApplyBubbleControl()
{
	if (!HasAuthority() || !CanReceiveVolleyEffect() || bBubbleControlled)
	{
		return;
	}
	StopJumping();
	GetCharacterMovement()->StopMovementImmediately();
	bBubbleControlled = true;
	OnRep_BubbleControlled();
	GetWorldTimerManager().SetTimer(BubbleControlTimer, this, &ThisClass::EndBubbleControl, BubbleControlSeconds, false);
	ForceNetUpdate();
}

void AMouseMouseCharacter::EndBubbleControl()
{
	bBubbleControlled = false;
	OnRep_BubbleControlled();
	ForceNetUpdate();
}

void AMouseMouseCharacter::OnRep_BubbleControlled()
{
	ControlBubbleVisual->Resize(GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 1.1f);
	ControlBubbleVisual->SetVisibility(bBubbleControlled);
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (bBubbleControlled && !NormalMaxAcceleration)
	{
		NormalMaxAcceleration = Movement->MaxAcceleration;
		Movement->MaxAcceleration = 0.0f;
	}
	else if (!bBubbleControlled && NormalMaxAcceleration)
	{
		Movement->MaxAcceleration = NormalMaxAcceleration.GetValue();
		NormalMaxAcceleration.Reset();
	}
}

void AMouseMouseCharacter::ApplyVolleyKnockback(const FVector& ImpactVelocity)
{
	if (HasAuthority() && CanReceiveVolleyEffect() && !ImpactVelocity.ContainsNaN())
	{
		GetCharacterMovement()->AddImpulse((ImpactVelocity * 0.48).GetClampedToMaxSize(620.0), true);
	}
}

bool AMouseMouseCharacter::TryPickupActor(
	AActor* ActorToPickup
)
{
	if (!HasAuthority() || !HoldPoint || IsValid(HeldActor) || !IsValid(ActorToPickup))
	{
		return false;
	}

	AMousePickupActor* Pickup = Cast<AMousePickupActor>(ActorToPickup);
	if (!Pickup || Pickup->GetWorld() != GetWorld())
	{
		return false;
	}

	HeldActor = Pickup;
	if (!Pickup->TryClaim(*this))
	{
		HeldActor = nullptr;
		return false;
	}

	ForceNetUpdate();
	UE_LOG(LogMouseMouse, Log, TEXT("Server: '%s' picked up '%s'."), *GetNameSafe(this), *GetNameSafe(Pickup));
	return true;
}

bool AMouseMouseCharacter::ReleaseHeldPickup(AMousePickupActor* ExpectedPickup)
{
	return HasAuthority() && IsValid(ExpectedPickup) && HeldActor == ExpectedPickup &&
		ExpectedPickup->TryRelease(*this);
}

void AMouseMouseCharacter::ForgetHeldPickup(const AMousePickupActor* Pickup)
{
	if (HeldActor == Pickup)
	{
		HeldActor = nullptr;
		ForceNetUpdate();
	}
}

bool AMouseMouseCharacter::TryDropHeldActor()
{
	return ReleaseHeldPickup(Cast<AMousePickupActor>(HeldActor));
}

void AMouseMouseCharacter::BeginPlay()
{
	Super::BeginPlay();
	RefreshAppearance();
}

void AMouseMouseCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Camera evaluation applies control rotation only for the active local view.
	// Remote items inherit the same aim through the existing camera -> HoldPoint chain.
	if (IsValid(HeldActor) && !IsLocallyControlled() && GetPlayerState<AMouseCrewPlayerState>())
	{
		const FRotator Aim = GetController() ? GetControlRotation() : GetBaseAimRotation();
		FirstPersonCameraComponent->SetWorldRotation(Aim);
	}
}

void AMouseMouseCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	RefreshAppearance();
}

void AMouseMouseCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	RefreshAppearance();
}

void AMouseMouseCharacter::RefreshAppearance()
{
	auto* State = GetPlayerState<AMouseCrewPlayerState>();
	if (!State || !Crew->Wardrobe || (!HasActorBegunPlay() && !IsActorBeginningPlay()))
	{
		return;
	}
	if (HasAuthority() && State->Appearance.Parts.IsEmpty() && !Crew->Wardrobe->Presets.IsEmpty())
	{
		State->Appearance = Crew->Wardrobe->Presets[0];
		State->ForceNetUpdate();
	}
	// Keep Manny's mesh-space network smoothing, CopyPose and head-driven camera.
	// Hide only the source primitives, never their camera, item or crew children.
	for (USkeletalMeshComponent* Driver : { GetMesh(), FirstPersonMesh })
	{
		Driver->SetHiddenInGame(true, false);
		Driver->SetCastShadow(false);
		Driver->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	}
	const FVector Bind = GetBaseTranslationOffset();
	Crew->SetRelativeLocation(GetBaseRotationOffset().UnrotateVector(FVector(-Bind.X, -Bind.Y, 0)));
	Crew->Dress(State->Appearance);
}

void AMouseMouseCharacter::CrewPreset(int32 Index)
{
	Crew->PickPreset(Index);
}

void AMouseMouseCharacter::CancelToolInput()
{
	// Enhanced Input may emit Completed while the viewport relinquishes keyboard focus.
	// Disarm pending releases before flushing keys so opening the menu cannot deploy or throw.
	EndLocalDropCharge(true);
	if (auto* Tool = Cast<AMousePlaceablePickup>(HeldActor))
	{
		Tool->CancelPlacementPreview();
	}
	if (auto* Blower = Cast<AMouseRatBlowerActor>(HeldActor))
	{
		Blower->PrimaryUseCompleted();
		Blower->SecondaryUseCompleted();
	}
	StopJumping();
	ConsumeMovementInputVector();
}

void AMouseMouseCharacter::UnPossessed()
{
	TryDropHeldActor();
	Super::UnPossessed();
}

void AMouseMouseCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (EndPlayReason == EEndPlayReason::Destroyed || EndPlayReason == EEndPlayReason::RemovedFromWorld)
	{
		TryDropHeldActor();
	}
	Super::EndPlay(EndPlayReason);
}

void AMouseMouseCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{	
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AMouseMouseCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &AMouseMouseCharacter::DoJumpEnd);

		// Interacting
		if (InteractAction)
		{
			EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Started, this, &AMouseMouseCharacter::InteractInput);
		}

		// Dropping held item
		if (DropAction)
		{
			EnhancedInputComponent->BindAction(DropAction, ETriggerEvent::Started, this, &AMouseMouseCharacter::DropInput);
			EnhancedInputComponent->BindAction(DropAction, ETriggerEvent::Completed, this, &AMouseMouseCharacter::DropCompletedInput);
			EnhancedInputComponent->BindAction(DropAction, ETriggerEvent::Canceled, this, &AMouseMouseCharacter::DropCanceledInput);
		}

		// Primary use is intentionally item-agnostic. The held pickup owns its
		// own local preview and any server-authoritative gameplay request.
		if (PrimaryUseAction)
		{
			EnhancedInputComponent->BindAction(PrimaryUseAction, ETriggerEvent::Started, this, &AMouseMouseCharacter::PrimaryUseStartedInput);
			EnhancedInputComponent->BindAction(PrimaryUseAction, ETriggerEvent::Triggered, this, &AMouseMouseCharacter::PrimaryUseTriggeredInput);
			EnhancedInputComponent->BindAction(PrimaryUseAction, ETriggerEvent::Completed, this, &AMouseMouseCharacter::PrimaryUseCompletedInput);
			EnhancedInputComponent->BindAction(PrimaryUseAction, ETriggerEvent::Canceled, this, &AMouseMouseCharacter::PrimaryUseCompletedInput);
		}

		if (SecondaryUseAction)
		{
			EnhancedInputComponent->BindAction(SecondaryUseAction, ETriggerEvent::Started, this, &AMouseMouseCharacter::SecondaryUseStartedInput);
			EnhancedInputComponent->BindAction(SecondaryUseAction, ETriggerEvent::Completed, this, &AMouseMouseCharacter::SecondaryUseCompletedInput);
			EnhancedInputComponent->BindAction(SecondaryUseAction, ETriggerEvent::Canceled, this, &AMouseMouseCharacter::SecondaryUseCompletedInput);
		}

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AMouseMouseCharacter::MoveInput);

		// Looking/Aiming
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AMouseMouseCharacter::LookInput);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AMouseMouseCharacter::LookInput);
	}
	else
	{
		UE_LOG(LogMouseMouse, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}


void AMouseMouseCharacter::MoveInput(const FInputActionValue& Value)
{
	// get the Vector2D move axis
	FVector2D MovementVector = Value.Get<FVector2D>();

	// pass the axis values to the move input
	DoMove(MovementVector.X, MovementVector.Y);

}

void AMouseMouseCharacter::LookInput(const FInputActionValue& Value)
{
	// get the Vector2D look axis
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// pass the axis values to the aim input
	DoAim(LookAxisVector.X, LookAxisVector.Y);

}

void AMouseMouseCharacter::InteractInput()
{
	if (!InteractionComponent)
	{
		return;
	}

	AActor* TargetActor = InteractionComponent->FindInteractable(true);

	if (!TargetActor)
	{
		return;
	}

	if (HasAuthority())
	{
		TryExecuteInteraction(TargetActor);
	}
	else
	{
		ServerInteract(TargetActor);
	}
}

void AMouseMouseCharacter::DropInput()
{
	if (AMousePackedPropShell* Shell = Cast<AMousePackedPropShell>(HeldActor))
	{
		LocalChargeShell = Shell;
		LocalChargeStarted = GetWorld()->GetTimeSeconds();
		Shell->ShowLocalCharge(0.0f);
		ServerStartBubbleDrop(Shell);
		return;
	}
	if (HasAuthority())
	{
		TryDropHeldActor();
	}
	else
	{
		ServerDropHeldActor();
	}
}

void AMouseMouseCharacter::DropCompletedInput()
{
	EndLocalDropCharge(false);
}

void AMouseMouseCharacter::DropCanceledInput()
{
	EndLocalDropCharge(true);
}

void AMouseMouseCharacter::EndLocalDropCharge(bool bCanceled)
{
	if (AMousePackedPropShell* Shell = LocalChargeShell.Get(); Shell && HeldActor == Shell)
	{
		ServerFinishBubbleDrop(Shell, bCanceled);
	}
	LocalChargeShell.Reset();
}

void AMouseMouseCharacter::UpdateLocalThrowCharge()
{
	if (AMousePackedPropShell* Shell = LocalChargeShell.Get(); Shell && HeldActor == Shell)
	{
		const double Duration = GetWorld()->GetTimeSeconds() - LocalChargeStarted;
		Shell->ShowLocalCharge(FMath::Clamp(Duration / Shell->GetFullChargeTime(), 0.0, 1.0));
	}
}

void AMouseMouseCharacter::ServerStartBubbleDrop_Implementation(AMousePackedPropShell* Shell)
{
	if (IsValid(Shell) && HeldActor == Shell)
	{
		Shell->StartReleaseCharge(*this);
	}
}

void AMouseMouseCharacter::ServerFinishBubbleDrop_Implementation(AMousePackedPropShell* Shell, bool bCanceled)
{
	if (IsValid(Shell) && HeldActor == Shell)
	{
		Shell->FinishReleaseCharge(*this, bCanceled);
	}
}

void AMouseMouseCharacter::PrimaryUseStartedInput()
{
	if (AMousePickupActor* PickupActor =
		Cast<AMousePickupActor>(HeldActor))
	{
		PickupActor->PrimaryUseStarted();
	}
}

void AMouseMouseCharacter::PrimaryUseTriggeredInput()
{
	if (AMousePickupActor* PickupActor =
		Cast<AMousePickupActor>(HeldActor))
	{
		PickupActor->PrimaryUseTriggered();
	}
}

void AMouseMouseCharacter::PrimaryUseCompletedInput()
{
	if (AMousePickupActor* PickupActor =
		Cast<AMousePickupActor>(HeldActor))
	{
		PickupActor->PrimaryUseCompleted();
	}
}

void AMouseMouseCharacter::SecondaryUseStartedInput()
{
	if (AMousePickupActor* Pickup = Cast<AMousePickupActor>(HeldActor))
	{
		Pickup->SecondaryUseStarted();
	}
}

void AMouseMouseCharacter::SecondaryUseCompletedInput()
{
	if (AMousePickupActor* Pickup = Cast<AMousePickupActor>(HeldActor))
	{
		Pickup->SecondaryUseCompleted();
	}
}

void AMouseMouseCharacter::ServerInteract_Implementation(AActor* TargetActor)
{
	TryExecuteInteraction(TargetActor);
}

void AMouseMouseCharacter::ServerDropHeldActor_Implementation()
{
	if (!Cast<AMousePackedPropShell>(HeldActor))
	{
		TryDropHeldActor();
	}
}

void AMouseMouseCharacter::TryExecuteInteraction(
	AActor* TargetActor)
{
	// 这个函数只允许服务器真正执行 Gameplay 交互
	if (!HasAuthority())
	{
		return;
	}

	if (!InteractionComponent)
	{
		return;
	}

	// 目标必须仍然存在
	if (!IsValid(TargetActor))
	{
		return;
	}

	// 目标必须真的实现 MouseInteractable
	if (!TargetActor->GetClass()->ImplementsInterface(
		UMouseInteractable::StaticClass()))
	{
		return;
	}

	UWorld* World = GetWorld();

	if (!World)
	{
		return;
	}

	// 获取服务器认为的玩家视点
	FVector ViewLocation;
	FRotator ViewRotation;

	GetActorEyesViewPoint(
		ViewLocation,
		ViewRotation
	);

	// 给网络延迟和 Actor Pivot 留一点容差
	const float MaxInteractionDistance =
		InteractionComponent->GetInteractionDistance() + 100.0f;

	const float DistanceSquared =
		FVector::DistSquared(
			ViewLocation,
			TargetActor->GetActorLocation()
		);

	if (DistanceSquared >
		FMath::Square(MaxInteractionDistance))
	{
		UE_LOG(
			LogMouseMouse,
			Warning,
			TEXT("Server rejected interaction: target '%s' is too far away."),
			*GetNameSafe(TargetActor)
		);

		return;
	}

	// Use server-side geometry for all interaction traces. A physics pickup's
	// visible collision may extend above the floor even if its pivot does not.
	bool bHasClearInteraction = InteractionComponent->FindInteractable() == TargetActor;
	if (!bHasClearInteraction)
	{
		const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ServerInteractionTrace), false, this);
		const auto HitsTarget = [&](const FVector& End)
		{
			FHitResult Hit;
			if (!World->LineTraceSingleByChannel(Hit, ViewLocation, End, ECC_Visibility, QueryParams))
			{
				return false;
			}
			if (Hit.GetActor() == TargetActor)
			{
				return true;
			}
			const AMousePackedPropShell* Shell = Cast<AMousePackedPropShell>(TargetActor);
			return Shell && Shell->IsFreeForVolley() && Shell->GetPayload() == Hit.GetActor();
		};
		// The bottom hinge stays fixed while the visible panel swings away from it.
		const auto* Door = Cast<AMouseHingedDoor>(TargetActor);
		bHasClearInteraction = HitsTarget(Door ? Door->Panel->GetComponentLocation() : TargetActor->GetActorLocation());
		if (!bHasClearInteraction && TargetActor->IsA<AMousePickupActor>())
		{
			const UPrimitiveComponent* Collision = Cast<UPrimitiveComponent>(TargetActor->GetRootComponent());
			FVector SurfacePoint;
			if (Collision && Collision->GetClosestPointOnCollision(ViewLocation, SurfacePoint) > 0.0f)
			{
				bHasClearInteraction = HitsTarget(SurfacePoint + (SurfacePoint - ViewLocation).GetSafeNormal() * 2.0f);
			}
		}
	}

	if (!bHasClearInteraction)
	{
		UE_LOG(
			LogMouseMouse,
			Warning,
			TEXT("Server rejected interaction: target '%s' is blocked."),
			*GetNameSafe(TargetActor)
		);

		return;
	}

	UE_LOG(
		LogMouseMouse,
		Log,
		TEXT("Server accepted interaction with: %s"),
		*GetNameSafe(TargetActor)
	);

	// 所有验证通过以后，才真正执行 Gameplay 交互
	IMouseInteractable::Execute_Interact(
		TargetActor,
		this
	);
}

void AMouseMouseCharacter::DoAim(float Yaw, float Pitch)
{
	if (GetController())
	{
		// pass the rotation inputs
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AMouseMouseCharacter::DoMove(float Right, float Forward)
{
	if (GetController() && !bBubbleControlled)
	{
		// pass the move inputs
		AddMovementInput(GetActorRightVector(), Right);
		AddMovementInput(GetActorForwardVector(), Forward);
	}
}

void AMouseMouseCharacter::DoJumpStart()
{
	if (!bBubbleControlled)
	{
		Jump();
	}
}

void AMouseMouseCharacter::DoJumpEnd()
{
	// pass StopJumping to the character
	StopJumping();
}

bool AMouseMouseCharacter::CanJumpInternal_Implementation() const
{
	return !bBubbleControlled && Super::CanJumpInternal_Implementation();
}
