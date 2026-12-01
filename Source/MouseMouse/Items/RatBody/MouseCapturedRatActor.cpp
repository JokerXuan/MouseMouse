#include "Items/RatBody/MouseCapturedRatActor.h"

#include "Components/StaticMeshComponent.h"
#include "MouseMouseCharacter.h"
#include "Net/UnrealNetwork.h"
#include "Processing/MouseRatPressActor.h"
#include "UObject/ConstructorHelpers.h"

AMouseCapturedRatActor::AMouseCapturedRatActor()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Placeholder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Mesh->SetStaticMesh(Placeholder.Object);
	Mesh->SetRelativeScale3D(FVector(0.63, 0.37, 0.32));
	Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	Mesh->SetGenerateOverlapEvents(true);
}

void AMouseCapturedRatActor::BeginPlay()
{
	Super::BeginPlay();
	ApplyHolderState();
	OnRep_LifeState();
}

void AMouseCapturedRatActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AMouseCapturedRatActor, BodyData, COND_InitialOnly);
	DOREPLIFETIME(AMouseCapturedRatActor, LifeState);
	DOREPLIFETIME(AMouseCapturedRatActor, ProcessingState);
}

bool AMouseCapturedRatActor::InitializeCaptureBody(const FCapturedRatBodyData& Data, ERatCapturedLifeState InLifeState)
{
	if (!HasAuthority() || HasActorBegunPlay() || BodyData.IsValid() || !Data.IsValid())
	{
		return false;
	}

	BodyData = Data;
	LifeState = InLifeState;
	return true;
}

bool AMouseCapturedRatActor::CanBePickedUp() const
{
	return Super::CanBePickedUp() && BodyData.IsValid() && ProcessingState == ERatBodyProcessingState::Available;
}

void AMouseCapturedRatActor::PrimaryUseStarted()
{
	const AMouseMouseCharacter* Holder = Cast<AMouseMouseCharacter>(GetHolder());
	if (Holder && Holder->IsLocallyControlled() && GetOwner() == Holder)
	{
		ServerThrow();
	}
}

void AMouseCapturedRatActor::ServerThrow_Implementation()
{
	AMouseMouseCharacter* Holder = Cast<AMouseMouseCharacter>(GetHolder());
	if (!HasAuthority() || !IsValid(Holder) || GetOwner() != Holder || !CanBePickedUp())
	{
		return;
	}

	const FVector Direction = Holder->GetBaseAimRotation().Vector();
	if (Holder->ReleaseHeldPickup(this) && IsValid(this) && CanBePickedUp() && !GetHolder() &&
		Mesh->IsSimulatingPhysics())
	{
		Mesh->AddImpulse(Direction * ThrowVelocity, NAME_None, true);
		ForceNetUpdate();
	}
}

bool AMouseCapturedRatActor::TryBeginProcessing(AMouseRatPressActor& Press)
{
	if (!HasAuthority() || Press.GetWorld() != GetWorld() || !CanBePickedUp() || IsValid(GetHolder()))
	{
		return false;
	}

	ProcessingPress = &Press;
	ProcessingState = ERatBodyProcessingState::Processing;
	ApplyHolderState();
	ForceNetUpdate();
	return true;
}

void AMouseCapturedRatActor::CancelProcessing(const AMouseRatPressActor& Press)
{
	if (HasAuthority() && ProcessingPress.Get(true) == &Press && ProcessingState == ERatBodyProcessingState::Processing)
	{
		ProcessingPress.Reset();
		ProcessingState = ERatBodyProcessingState::Available;
		ApplyHolderState();
		ForceNetUpdate();
	}
}

bool AMouseCapturedRatActor::MarkConsumed(const AMouseRatPressActor& Press)
{
	if (!HasAuthority() || ProcessingPress.Get() != &Press || ProcessingState != ERatBodyProcessingState::Processing)
	{
		return false;
	}

	ProcessingPress.Reset();
	ProcessingState = ERatBodyProcessingState::Consumed;
	return true;
}

void AMouseCapturedRatActor::OnRep_BodyState()
{
	ApplyHolderState();
}

void AMouseCapturedRatActor::OnRep_LifeState()
{
	BP_OnLifeStateChanged(LifeState);
}
