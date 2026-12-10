#include "Items/Tools/MouseBubbleGun.h"

#include "Components/StaticMeshComponent.h"
#include "Core/MouseMouseGameState.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Items/Tools/MouseBubbleProjectile.h"
#include "MouseMouseCharacter.h"
#include "UObject/ConstructorHelpers.h"

AMouseBubbleGun::AMouseBubbleGun()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Mesh->SetStaticMesh(Cube.Object);
	Mesh->SetRelativeScale3D(FVector(0.4, 0.24, 0.27));
	Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	Mesh->SetCanEverAffectNavigation(false);

	Barrel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Barrel"));
	Barrel->SetupAttachment(Mesh);
	Barrel->SetStaticMesh(Cylinder.Object);
	Barrel->SetAbsolute(false, false, true);
	Barrel->SetRelativeLocation(FVector(60, 0, 8));
	Barrel->SetRelativeRotation(FRotator(90, 0, 0));
	Barrel->SetRelativeScale3D(FVector(0.2, 0.2, 0.24));
	Barrel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Barrel->SetCanEverAffectNavigation(false);

	ProjectileClass = AMouseBubbleProjectile::StaticClass();
}

void AMouseBubbleGun::PrimaryUseStarted()
{
	const AMouseMouseCharacter* Holder = Cast<AMouseMouseCharacter>(GetHolder());
	if (Holder && Holder->IsLocallyControlled() && Holder->GetHeldActor() == this)
	{
		ServerFire();
	}
}

void AMouseBubbleGun::ServerFire_Implementation()
{
	AMouseMouseCharacter* Holder = Cast<AMouseMouseCharacter>(GetHolder());
	const APlayerController* Controller = Holder ? Cast<APlayerController>(Holder->GetController()) : nullptr;
	UWorld* World = GetWorld();
	const AMouseMouseGameState* State = World->GetGameState<AMouseMouseGameState>();
	if (!Controller || Controller->GetPawn() != Holder || GetOwner() != Holder || Holder->GetHeldActor() != this ||
		!CanBePickedUp() || !ProjectileClass || !State || State->GetRoundState().Phase != ERoundPhase::InProgress ||
		World->GetTimeSeconds() < NextShotTime)
	{
		return;
	}

	const FVector Direction = Controller->GetControlRotation().Vector();
	const FVector Eye = Holder->GetPawnViewLocation();
	const FVector Muzzle = Eye + Direction * 46.0;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BubbleMuzzle), false, Holder);
	Query.AddIgnoredActor(this);
	if (World->SweepTestByChannel(Eye, Muzzle, FQuat::Identity, ECC_Visibility,
		FCollisionShape::MakeSphere(AMouseBubbleProjectile::CollisionRadius), Query))
	{
		return;
	}

	const FTransform SpawnTransform(Direction.Rotation(), Muzzle);
	AMouseBubbleProjectile* Shot = World->SpawnActorDeferred<AMouseBubbleProjectile>(ProjectileClass, SpawnTransform,
		this, Holder, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Shot)
	{
		NextShotTime = World->GetTimeSeconds() + FMath::Max(ShotInterval, 0.1f);
		Shot->ConfigureShot(Direction, ShotSpeed, ShotLifetime);
		Shot->FinishSpawning(SpawnTransform);
	}
}
