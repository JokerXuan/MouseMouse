#include "World/MouseHouseholdProp.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "MouseMouseCharacter.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AMouseHouseholdProp::AMouseHouseholdProp()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Mesh->SetStaticMesh(Cube.Object);
	Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	// Collide with scenery and loose objects without tripping pawns or starting a volley hit.
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetUseCCD(true);
	Mesh->SetSimulatePhysics(true);
}

void AMouseHouseholdProp::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Mesh->SetMassOverrideInKg(NAME_None, MassKg);
}

void AMouseHouseholdProp::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority() && ImpactSound)
	{
		Mesh->SetNotifyRigidBodyCollision(true);
		Mesh->OnComponentHit.AddDynamic(this, &ThisClass::OnPropHit);
		NextSoundTime = GetWorld()->GetTimeSeconds() + .6;
	}
}

void AMouseHouseholdProp::OnHolderChanged(ACharacter* OldHolder, ACharacter* NewHolder)
{
	Super::OnHolderChanged(OldHolder, NewHolder);
	if (!OldHolder || NewHolder || !Mesh->GetStaticMesh())
	{
		return;
	}

	// The non-colliding hand can reach through a wall. Keep both Q and throws on the near side.
	FVector Eyes;
	FRotator View;
	OldHolder->GetActorEyesViewPoint(Eyes, View);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(HouseholdRelease), false, this);
	Query.AddIgnoredActor(OldHolder);
	FHitResult Hit;
	if (GetWorld()->SweepSingleByChannel(Hit, Eyes, GetActorLocation(), GetActorQuat(), ECC_PhysicsBody,
		FCollisionShape::MakeBox(Mesh->GetStaticMesh()->GetBounds().BoxExtent * GetActorScale3D().GetAbs()), Query))
	{
		SetActorLocation(Hit.bStartPenetrating ? OldHolder->GetActorLocation() : Hit.Location,
			false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void AMouseHouseholdProp::PrimaryUseStarted()
{
	const auto* Player = Cast<AMouseMouseCharacter>(GetHolder());
	if (Player && Player->IsLocallyControlled() && GetOwner() == Player)
	{
		ServerThrow();
	}
}

void AMouseHouseholdProp::ServerThrow_Implementation()
{
	auto* Player = Cast<AMouseMouseCharacter>(GetHolder());
	if (IsValid(Player) && Player == GetOwner() && CanBePickedUp() && Player->ReleaseHeldPickup(this))
	{
		Mesh->SetPhysicsLinearVelocity(Player->GetBaseAimRotation().Vector() * ThrowSpeed);
		Mesh->SetPhysicsAngularVelocityInDegrees(Player->GetActorRightVector() * 320);
		ForceNetUpdate();
	}
}

void AMouseHouseholdProp::OnPropHit(UPrimitiveComponent*, AActor*, UPrimitiveComponent*,
	FVector NormalImpulse, const FHitResult&)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextSoundTime && NormalImpulse.Size() > MassKg * 130.f)
	{
		NextSoundTime = Now + .25;
		MulticastClatter();
	}
}

void AMouseHouseholdProp::MulticastClatter_Implementation()
{
	if (ImpactSound && GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ImpactSound, GetActorLocation(), .18f);
	}
}
