// Fill out your copyright notice in the Description page of Project Settings.

#include "Items/MousePickupActor.h"

#include "Components/StaticMeshComponent.h"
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
}

void AMousePickupActor::SetHolder(
	ACharacter* NewHolder
)
{
	if (!HasAuthority() || (NewHolder && !CanBePickedUp()))
	{
		return;
	}

	ACharacter* OldHolder = HolderCharacter;

	HolderCharacter = NewHolder;

	// OnRep normally runs on clients, so the server applies it manually.
	ApplyHolderState();

	OnHolderChanged(
		OldHolder,
		NewHolder
	);

	ForceNetUpdate();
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

void AMousePickupActor::OnRep_HolderCharacter()
{
	ApplyHolderState();
}

bool AMousePickupActor::CanBePickedUp() const
{
	return !bCapturePending;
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

	Character->TryPickupActor(this);
}

