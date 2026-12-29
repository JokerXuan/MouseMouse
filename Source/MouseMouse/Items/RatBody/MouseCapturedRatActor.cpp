#include "Items/RatBody/MouseCapturedRatActor.h"
#include "UI/MouseMapText.h"
#include "Rat/MouseRatVisual.h"

#include "Components/StaticMeshComponent.h"
#include "Items/Tools/MouseBubbleVisualComponent.h"
#include "Items/Tools/MouseDeflectableFlight.h"
#include "MouseMouseCharacter.h"
#include "Net/UnrealNetwork.h"
#include "Processing/MouseRatPressActor.h"
#include "TimerManager.h"
#include "UI/MouseWorldStatusComponent.h"
#include "UObject/ConstructorHelpers.h"

AMouseCapturedRatActor::AMouseCapturedRatActor()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Placeholder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Mesh->SetStaticMesh(Placeholder.Object);
	Mesh->SetRelativeScale3D(FVector(0.63, 0.37, 0.32));
	Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	Mesh->SetGenerateOverlapEvents(true);
	RatVisual = CreateDefaultSubobject<UMouseRatVisual>(TEXT("RatVisual"));
	RatVisual->SetupAttachment(Mesh);

	BubbleResidue = CreateDefaultSubobject<UMouseBubbleVisualComponent>(TEXT("Bubble Residue"));
	BubbleResidue->SetupAttachment(Mesh);
	BubbleResidue->SetVisibility(false);
	DefeatStatus = CreateDefaultSubobject<UMouseWorldStatusComponent>(TEXT("Defeat Status"));
	DefeatStatus->SetupAttachment(Mesh);
}

void AMouseCapturedRatActor::BeginPlay()
{
	Super::BeginPlay();
	ApplyHolderState();
	OnRep_LifeState();
	OnRep_BubbleResidue();
}

void AMouseCapturedRatActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AMouseCapturedRatActor, BodyData, COND_InitialOnly);
	DOREPLIFETIME(AMouseCapturedRatActor, LifeState);
	DOREPLIFETIME(AMouseCapturedRatActor, ProcessingState);
	DOREPLIFETIME(AMouseCapturedRatActor, bBubbleResidue);
}

FText AMouseCapturedRatActor::GetDefeatLabel() const
{
	FText Method;
	switch (BodyData.DefeatMethod)
	{
	case ERatDefeatMethod::Fall:
		Method = MouseMapText::Get(TEXT("Fall"));
		break;
	case ERatDefeatMethod::WallImpact:
		Method = MouseMapText::Get(TEXT("Wall"));
		break;
	case ERatDefeatMethod::HighFall:
		Method = MouseMapText::Get(TEXT("HighFall"));
		break;
	default:
		return FText::GetEmpty();
	}
	return FText::Format(MouseMapText::Get(TEXT("DefeatReward")), Method, FText::AsNumber(BodyData.GetRewardMultiplier()));
}

void AMouseCapturedRatActor::ShowDefeatStatus(float Seconds)
{
	if (CanBePickedUp() && BodyData.DefeatMethod != ERatDefeatMethod::None)
	{
		DefeatStatus->SetWorldLocation(Mesh->Bounds.Origin + FVector(0.0, 0.0, 48.0));
		DefeatStatus->ShowStatus(GetDefeatLabel(), -1.0f, Seconds);
	}
}

void AMouseCapturedRatActor::ShowBubbleResidue()
{
	if (HasAuthority() && CanBePickedUp())
	{
		bBubbleResidue = true;
		OnRep_BubbleResidue();
		GetWorldTimerManager().SetTimer(BubbleResidueTimer, this, &ThisClass::ClearBubbleResidue, 1.6f);
		ForceNetUpdate();
	}
}

void AMouseCapturedRatActor::ClearBubbleResidue()
{
	if (bBubbleResidue)
	{
		GetWorldTimerManager().ClearTimer(BubbleResidueTimer);
		bBubbleResidue = false;
		OnRep_BubbleResidue();
		ForceNetUpdate();
	}
}

void AMouseCapturedRatActor::OnRep_BubbleResidue()
{
	BubbleResidue->Resize(FMath::Max(22.0, Mesh->Bounds.SphereRadius));
	BubbleResidue->SetVisibility(bBubbleResidue);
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
		if (!UMouseDeflectableFlight::LaunchPhysicalActor(*this, Holder, Direction * ThrowVelocity))
		{
			Mesh->AddImpulse(Direction * ThrowVelocity, NAME_None, true);
		}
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
	ClearBubbleResidue();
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
