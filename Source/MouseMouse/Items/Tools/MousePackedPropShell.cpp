#include "Items/Tools/MousePackedPropShell.h"

#include "Engine/World.h"
#include "Items/MousePickupActor.h"
#include "Items/Tools/MouseBubbleVisualComponent.h"
#include "Net/UnrealNetwork.h"

AMousePackedPropShell::AMousePackedPropShell()
{
	bReplicates = true;
	SetReplicateMovement(true);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Anchor")));
	Visual = CreateDefaultSubobject<UMouseBubbleVisualComponent>(TEXT("Bubble Shell"));
	Visual->SetupAttachment(GetRootComponent());
}

void AMousePackedPropShell::TryPack(UPrimitiveComponent& Prop, float MaxMass)
{
	AActor* Actor = Prop.GetOwner();
	if (!IsValid(Actor) || !Actor->HasAuthority() || Actor->GetAttachParentActor() ||
		Actor->GetRootComponent() != &Prop || !Prop.IsSimulatingPhysics() || Prop.GetMass() > MaxMass)
	{
		return;
	}
	const AMousePickupActor* Pickup = Cast<AMousePickupActor>(Actor);
	if (Pickup && (Pickup->GetHolder() || !Pickup->CanBePickedUp()))
	{
		return;
	}

	TArray<AActor*> Attached;
	Actor->GetAttachedActors(Attached);
	for (const AActor* Child : Attached)
	{
		if (IsValid(Child) && Child->IsA<AMousePackedPropShell>())
		{
			return;
		}
	}

	const FTransform Transform(FRotator::ZeroRotator, Prop.Bounds.Origin);
	AMousePackedPropShell* Shell = Actor->GetWorld()->SpawnActorDeferred<AMousePackedPropShell>(
		StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Shell)
	{
		return;
	}
	Shell->Target = Actor;
	Shell->ShellRadius = FMath::Clamp(Prop.Bounds.SphereRadius * 1.12f, 12.0f, 100.0f);
	Shell->FinishSpawning(Transform);
	if (!Shell->AttachToComponent(&Prop, FAttachmentTransformRules::KeepWorldTransform))
	{
		Shell->Destroy();
		return;
	}
	Actor->OnDestroyed.AddDynamic(Shell, &ThisClass::OnTargetDestroyed);
	Prop.AddImpulse(FVector(0, 0, 100), NAME_None, true);
	Shell->ForceNetUpdate();
}

void AMousePackedPropShell::BeginPlay()
{
	Super::BeginPlay();
	ApplyShellSize();
	if (HasAuthority())
	{
		SetLifeSpan(3.0f);
	}
}

void AMousePackedPropShell::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	if (AActor* Actor = Target.Get())
	{
		Actor->OnDestroyed.RemoveDynamic(this, &ThisClass::OnTargetDestroyed);
	}
	Super::EndPlay(EndPlayReason);
}

void AMousePackedPropShell::ApplyShellSize()
{
	Visual->Resize(ShellRadius);
}

void AMousePackedPropShell::OnTargetDestroyed(AActor* DestroyedActor)
{
	Destroy();
}

void AMousePackedPropShell::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AMousePackedPropShell, ShellRadius, COND_InitialOnly);
}
