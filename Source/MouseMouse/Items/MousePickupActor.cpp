// Fill out your copyright notice in the Description page of Project Settings.

#include "Items/MousePickupActor.h"

#include "Components/StaticMeshComponent.h"
#include "Items/Tools/MouseDeflectableFlight.h"
#include "Items/Tools/MousePackedPropShell.h"
#include "MouseMouseCharacter.h"
#include "Rat/MouseRatCharacter.h"
#include "Net/UnrealNetwork.h"


AMousePickupActor::AMousePickupActor()
{
	PrimaryActorTick.bCanEverTick = false;

	bReplicates = true;
	SetReplicateMovement(true);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(
		TEXT("Mesh")
	);

	SetRootComponent(Mesh);
}

void AMousePickupActor::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps
) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(
		AMousePickupActor,
		HolderCharacter
	);
	DOREPLIFETIME(AMousePickupActor, bCapturePending);
	DOREPLIFETIME(AMousePickupActor, PackedShell);
}

bool AMousePickupActor::TryClaim(ACharacter& NewHolder)
{
	if (!HasAuthority() || IsActorBeingDestroyed() || !IsValid(&NewHolder) || NewHolder.IsActorBeingDestroyed() ||
		NewHolder.GetWorld() != GetWorld() || HolderCharacter || GetOwner() || !CanBePickedUp())
	{
		return false;
	}

	HolderCharacter = &NewHolder;
	SetOwner(&NewHolder);
	ApplyHolderState();
	OnHolderChanged(nullptr, &NewHolder);
	ForceNetUpdate();
	return true;
}

bool AMousePickupActor::TryRelease(const ACharacter& ExpectedHolder)
{
	if (!HasAuthority() || HolderCharacter != &ExpectedHolder)
	{
		return false;
	}

	ACharacter* OldHolder = HolderCharacter;
	ClearHolder();
	ApplyHolderState();
	OnHolderChanged(OldHolder, nullptr);
	ForceNetUpdate();
	return true;
}

void AMousePickupActor::ClearHolder()
{
	ACharacter* OldHolder = HolderCharacter;
	HolderCharacter = nullptr;
	SetOwner(nullptr);
	if (AMouseMouseCharacter* Player = Cast<AMouseMouseCharacter>(OldHolder))
	{
		Player->ForgetHeldPickup(this);
	}
	else if (AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(OldHolder))
	{
		Rat->ForgetCarriedPickup(this);
	}
}

void AMousePickupActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority() && HolderCharacter &&
		(EndPlayReason == EEndPlayReason::Destroyed || EndPlayReason == EEndPlayReason::RemovedFromWorld))
	{
		ClearHolder();
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}
	Super::EndPlay(EndPlayReason);
}

void AMousePickupActor::PrimaryUseStarted()
{
}

void AMousePickupActor::PrimaryUseTriggered()
{
}

void AMousePickupActor::PrimaryUseCompleted()
{
}

void AMousePickupActor::SecondaryUseStarted()
{
}

void AMousePickupActor::SecondaryUseCompleted()
{
}

void AMousePickupActor::OnRep_HolderCharacter()
{
	ApplyHolderState();
}

bool AMousePickupActor::CanBePickedUp() const
{
	return !bCapturePending && !IsValid(PackedShell);
}

void AMousePickupActor::SetPackedShell(AMousePackedPropShell* Shell)
{
	if (HasAuthority())
	{
		PackedShell = Shell;
		ForceNetUpdate();
	}
}

void AMousePickupActor::OnRep_CapturePending()
{
	ApplyHolderState();
}

void AMousePickupActor::ApplyHolderState()
{
	if (!Mesh)
	{
		return;
	}
	if (!CanBePickedUp() || IsValid(HolderCharacter))
	{
		if (UMouseDeflectableFlight* Flight = FindComponentByClass<UMouseDeflectableFlight>())
		{
			Flight->CancelPhysicalFlight();
		}
	}

	if (!CanBePickedUp())
	{
		Mesh->SetSimulatePhysics(false);
		SetActorEnableCollision(false);
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}
	else if (IsValid(HolderCharacter))
	{
		// ----- HELD STATE -----

		Mesh->SetSimulatePhysics(false);

		SetActorEnableCollision(false);

		USceneComponent* AttachPoint = nullptr;

		// Held by player
		if (AMouseMouseCharacter* PlayerCharacter =
			Cast<AMouseMouseCharacter>(HolderCharacter))
		{
			AttachPoint =
				PlayerCharacter->GetHoldPoint();
		}

		// Held by rat
		else if (AMouseRatCharacter* RatCharacter =
			Cast<AMouseRatCharacter>(HolderCharacter))
		{
			AttachPoint =
				RatCharacter->GetCarryPoint();
		}

		if (AttachPoint)
		{
			AttachToComponent(
				AttachPoint,
				FAttachmentTransformRules::
				SnapToTargetNotIncludingScale
			);

			if (HolderCharacter->IsA<AMouseMouseCharacter>())
			{
				const FVector Offset = GetPlayerHoldOffset();
				if (!Offset.IsZero())
				{
					SetActorRelativeLocation(Offset);
				}
			}
		}
	}
	else
	{
		// ----- DROPPED STATE -----

		DetachFromActor(
			FDetachmentTransformRules::
			KeepWorldTransform
		);

		SetActorEnableCollision(true);

		const bool bShouldSimulatePhysics =
			ShouldSimulatePhysicsWhenUnheld();

		Mesh->SetSimulatePhysics(bShouldSimulatePhysics);

		if (bShouldSimulatePhysics)
		{
			Mesh->WakeAllRigidBodies();
		}
	}
}

bool AMousePickupActor::ShouldSimulatePhysicsWhenUnheld() const
{
	return true;
}

void AMousePickupActor::OnHolderChanged(
	ACharacter* /*OldHolder*/,
	ACharacter* /*NewHolder*/
)
{
}

void AMousePickupActor::Interact_Implementation(
	AActor* Interactor
)
{
	AMouseMouseCharacter* Character =
		Cast<AMouseMouseCharacter>(Interactor);

	if (!Character)
	{
		return;
	}

	Character->TryPickupActor(IsValid(PackedShell) ? static_cast<AActor*>(PackedShell.Get()) : this);
}

