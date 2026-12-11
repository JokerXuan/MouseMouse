#include "Items/Tools/MouseBubbleProjectile.h"

#include "Components/SphereComponent.h"
#include "Items/Tools/MouseDeflectableFlight.h"
#include "Items/Tools/MouseBubbleVisualComponent.h"
#include "Items/Tools/MousePackedPropShell.h"
#include "MouseMouseCharacter.h"
#include "Rat/MouseRatCharacter.h"

AMouseBubbleProjectile::AMouseBubbleProjectile()
{
	bReplicates = true;
	SetReplicateMovement(true);
	SetNetUpdateFrequency(40.0f);

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	SetRootComponent(Collision);
	Collision->InitSphereRadius(CollisionRadius);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Collision->SetCanEverAffectNavigation(false);

	Visual = CreateDefaultSubobject<UMouseBubbleVisualComponent>(TEXT("Shell"));
	Visual->SetupAttachment(Collision);

	Flight = CreateDefaultSubobject<UMouseDeflectableFlight>(TEXT("Flight"));
	Flight->UpdatedComponent = Collision;
	Flight->bAutoActivate = false;
	Flight->bInitialVelocityInLocalSpace = false;
	Flight->bRotationFollowsVelocity = true;
	Flight->ProjectileGravityScale = 0.0f;
	Flight->MaxSpeed = 1450.0f;
	Flight->MinimumLifetimeAfterVolley = 2.0f;
	Flight->OnProjectileStop.AddDynamic(this, &ThisClass::OnFlightStopped);
}

void AMouseBubbleProjectile::BeginPlay()
{
	Super::BeginPlay();
	Visual->Resize(CollisionRadius * 1.35f);
	if (HasAuthority())
	{
		Collision->IgnoreActorWhenMoving(GetInstigator(), true);
		Collision->IgnoreActorWhenMoving(GetOwner(), true);
		SetLifeSpan(FlightLifetime);
		Flight->Activate();
	}
	else
	{
		Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void AMouseBubbleProjectile::ConfigureShot(const FVector& Direction, float Speed, float Lifetime)
{
	Flight->Velocity = Direction.GetSafeNormal() * FMath::Max(1.0f, Speed);
	FlightLifetime = FMath::Max(0.05f, Lifetime);
}

void AMouseBubbleProjectile::ApplyWind(const FVector& VelocityChange)
{
	if (HasAuthority() && !bResolved && !VelocityChange.ContainsNaN())
	{
		Flight->Velocity = (Flight->Velocity + VelocityChange).GetClampedToMaxSize(Flight->MaxSpeed);
		ForceNetUpdate();
	}
}

void AMouseBubbleProjectile::OnFlightStopped(const FHitResult& Hit)
{
	if (!HasAuthority() || bResolved)
	{
		return;
	}
	bResolved = true;
	if (AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(Hit.GetActor()))
	{
		Rat->TryWrapInBubble(GetInstigator());
	}
	else if (AMouseMouseCharacter* Player = Cast<AMouseMouseCharacter>(Hit.GetActor()))
	{
		if (Flight->GetLastVolley().Defender)
		{
			Player->ApplyBubbleControl();
		}
	}
	else if (UPrimitiveComponent* Prop = Hit.GetComponent())
	{
		AMousePackedPropShell::TryPack(*Prop, PackablePropMass, PackedPropDuration, GetInstigator());
	}
	Destroy();
}
