#include "Items/Tools/MouseLaunchPad.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Items/RatBody/MouseCapturedRatActor.h"
#include "Items/Tools/MouseDeflectableFlight.h"
#include "Items/Tools/MousePackedPropShell.h"
#include "Kismet/GameplayStatics.h"
#include "MouseMouse.h"
#include "MouseMouseCharacter.h"
#include "Net/UnrealNetwork.h"
#include "Rat/MouseRatCharacter.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AMouseLaunchPad::AMouseLaunchPad()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Mesh->SetStaticMesh(Cube.Object);
	Mesh->SetRelativeScale3D(FVector(1.4, 1.4, 0.1));
	Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	Mesh->SetCanEverAffectNavigation(false);
	MaxGroundSlopeAngle = 5.f;

	auto MakeTrim = [this](FName Name, USceneComponent* Parent, FVector Offset, FVector Scale, float Yaw)
	{
		auto* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Cube.Object);
		Part->SetRelativeLocation(Offset);
		Part->SetRelativeRotation(FRotator(0, Yaw, 0));
		Part->SetRelativeScale3D(Scale);
		Part->SetCollisionProfileName(TEXT("NoCollision"));
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		return Part;
	};
	Deck = MakeTrim(TEXT("Spring deck"), Mesh, FVector(0, 0, 73), FVector(.94, .94, .38), 0);
	DirectionMarks.Add(MakeTrim(TEXT("Shaft"), Deck, FVector(-5, 0, 64), FVector(.64, .1, .22), 0));
	DirectionMarks.Add(MakeTrim(TEXT("Left"), Deck, FVector(20, -12, 64), FVector(.41, .1, .22), 43));
	DirectionMarks.Add(MakeTrim(TEXT("Right"), Deck, FVector(20, 12, 64), FVector(.41, .1, .22), -43));
}

void AMouseLaunchPad::OnPreviewCreated(UStaticMeshComponent& Preview)
{
	for (const UStaticMeshComponent* Mark : DirectionMarks)
	{
		auto* Copy = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		Copy->SetupAttachment(&Preview);
		Copy->SetStaticMesh(Mark->GetStaticMesh());
		Copy->SetMaterial(0, Mesh->GetMaterial(0));
		Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Copy->SetCastShadow(false);
		Copy->SetRelativeTransform(Mark->GetRelativeTransform());
		Copy->RegisterComponent();
	}
}

void AMouseLaunchPad::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMouseLaunchPad, PadState);
}

void AMouseLaunchPad::BeginPlay()
{
	Super::BeginPlay();
	// Initial replication can deliver a non-default state before BeginPlay.
	if (PadState == EMousePadState::Inactive)
	{
		OnRep_PadState();
	}
}

void AMouseLaunchPad::EndPlay(EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(TransitionTimer);
	GetWorldTimerManager().ClearTimer(ScanTimer);
	GetWorldTimerManager().ClearTimer(ReboundTimer);
	EndLocalPrimaryUse();
	Super::EndPlay(Reason);
}

void AMouseLaunchPad::OnHolderChanged(ACharacter* OldHolder, ACharacter* NewHolder)
{
	GetWorldTimerManager().ClearTimer(TransitionTimer);
	GetWorldTimerManager().ClearTimer(ScanTimer);
	LaunchedHere.Reset();
	SetPadState(NewHolder ? EMousePadState::Held : EMousePadState::Inactive);
}

bool AMouseLaunchPad::AcceptsSurface(const FHitResult& Hit) const
{
	return Hit.GetComponent() && Hit.GetComponent()->Mobility == EComponentMobility::Static &&
		Hit.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block;
}

void AMouseLaunchPad::OnPlaced(AMouseMouseCharacter& Deployer)
{
	LastDeployer = &Deployer;
	SetPadState(EMousePadState::Arming);
	GetWorldTimerManager().SetTimer(TransitionTimer, this, &ThisClass::BecomeReady, ArmDelay);
}

void AMouseLaunchPad::SetPadState(EMousePadState Next)
{
	check(HasAuthority());
	PadState = Next;
	OnRep_PadState();
	ForceNetUpdate();
}

void AMouseLaunchPad::OnRep_PadState()
{
	if (PadState != EMousePadState::Held)
	{
		EndLocalPrimaryUse();
	}
	// Let a floor-level crate slide across the footprint. Pawns step onto the base.
	const bool bDeployed = PadState != EMousePadState::Held && PadState != EMousePadState::Inactive;
	Mesh->SetCollisionResponseToChannel(ECC_PhysicsBody, bDeployed ? ECR_Ignore : ECR_Block);
	ApplyHolderState();
	if (GetNetMode() != NM_DedicatedServer)
	{
		BP_OnPadStateChanged(PadState);
	}
}

void AMouseLaunchPad::SetPadAppearance(UMaterialInterface* Surface, UMaterialInterface* Arrow, float Lift, USoundBase* Sound)
{
	GetWorldTimerManager().ClearTimer(ReboundTimer);
	Deck->SetMaterial(0, Surface);
	Deck->SetRelativeLocation(FVector(0, 0, 50 + Lift * 10));
	for (UStaticMeshComponent* Mark : DirectionMarks)
	{
		Mark->SetMaterial(0, Arrow);
	}
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation());
		GetWorldTimerManager().SetTimer(ReboundTimer, FTimerDelegate::CreateWeakLambda(this, [this]
		{
			Deck->SetRelativeLocation(FVector(0, 0, 78));
		}), 0.14f, false);
	}
}

FVector AMouseLaunchPad::GetLaunchVelocity() const
{
	return FRotator(LaunchAngle, GetActorRotation().Yaw, 0).Vector() * LaunchSpeed;
}

void AMouseLaunchPad::BecomeReady()
{
	SetPadState(EMousePadState::Ready);
	// Chaos bodies and the packed shell need not generate overlap events.
	if (!GetWorldTimerManager().IsTimerActive(ScanTimer))
	{
		GetWorldTimerManager().SetTimer(ScanTimer, this, &ThisClass::ScanSurface, 0.04f, true);
	}
	ScanSurface();
}

bool AMouseLaunchPad::CanLaunch(AActor& Target, AMousePackedPropShell* Shell) const
{
	if (Target.GetAttachParentActor() || Target.IsActorBeingDestroyed() || (Shell && !Shell->IsFreeForVolley()))
	{
		return false;
	}
	if (const auto* Rat = Cast<AMouseRatCharacter>(&Target))
	{
		return Rat->CanReceiveExternalLaunch();
	}
	if (const auto* Player = Cast<AMouseMouseCharacter>(&Target))
	{
		return Player->GetCharacterMovement()->MovementMode != MOVE_None;
	}
	if (Target.IsA<APawn>())
	{
		return false;
	}
	if (const auto* Pickup = Cast<AMousePickupActor>(&Target))
	{
		if (Pickup->GetHolder() || (!Shell && (!Pickup->IsA<AMouseCapturedRatActor>() || !Pickup->CanBePickedUp())))
		{
			return false;
		}
	}
	const auto* Body = Cast<UPrimitiveComponent>(Target.GetRootComponent());
	const auto* Flight = Target.FindComponentByClass<UMouseDeflectableFlight>();
	return Body && Body->IsQueryCollisionEnabled() && (Body->IsSimulatingPhysics() || (Flight && Flight->IsPhysicalFlightActive()));
}

bool AMouseLaunchPad::Launch(AActor& Target, AMousePackedPropShell* Shell)
{
	const FVector Velocity = GetLaunchVelocity();
	if (auto* Rat = Cast<AMouseRatCharacter>(&Target))
	{
		return Shell ? Shell->LaunchFromPad(Velocity, LastDeployer.Get()) : Rat->ApplyExternalLaunch(Velocity, LastDeployer.Get());
	}
	if (auto* Player = Cast<AMouseMouseCharacter>(&Target))
	{
		Player->LaunchCharacter(Velocity, true, true);
		return true;
	}
	const bool bLaunched = Shell ? Shell->LaunchFromPad(Velocity, LastDeployer.Get()) :
		UMouseDeflectableFlight::LaunchPhysicalActor(Target, LastDeployer.Get(), Velocity);
	if (bLaunched && Target.GetRootComponent()->Bounds.GetBox().Min.Z <= Mesh->Bounds.GetBox().Max.Z)
	{
		// Non-bouncing ProjectileMovement stops even on a zero-depth initial floor contact.
		// Sweep a small separation after Chaos releases the crate, without bypassing a ceiling.
		Target.AddActorWorldOffset(FVector::UpVector * 0.5, true);
	}
	return bLaunched;
}

bool AMouseLaunchPad::IsSurfaceBlocked(UPrimitiveComponent& Body, double SurfaceZ) const
{
	// Project the payload's collision bounds onto the physical plate, not the animated trim.
	const FVector Center = Body.Bounds.Origin;
	const FVector Surface(Center.X, Center.Y, SurfaceZ);
	FVector Bottom = Center - FVector::UpVector * Body.Bounds.BoxExtent.Z;
	// A rotated box can have a much lower bounds corner than its underside above this point.
	FHitResult Underside;
	if (Body.LineTraceComponent(Underside, Bottom - FVector::UpVector, Center,
		FCollisionQueryParams(SCENE_QUERY_STAT(LaunchPadUnderside), false)))
	{
		Bottom = Underside.ImpactPoint;
	}
	if (Bottom.Z <= SurfaceZ)
	{
		return false; // Pawns can touch the plate and floor-level crates can straddle it.
	}

	FCollisionQueryParams Query(SCENE_QUERY_STAT(LaunchPadObstruction), false, this);
	Query.AddIgnoredActor(Body.GetOwner());
	TArray<FHitResult> Obstacles;
	GetWorld()->LineTraceMultiByObjectType(Obstacles, Surface, Bottom + FVector::UpVector,
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), Query);
	for (const FHitResult& Hit : Obstacles)
	{
		UPrimitiveComponent* Other = Hit.GetComponent();
		if (Other && (Other->Mobility == EComponentMobility::Static || Other->GetCollisionObjectType() == ECC_WorldStatic) &&
			Body.GetCollisionResponseToComponent(Other) == ECR_Block)
		{
			return true;
		}
	}
	return false;
}

void AMouseLaunchPad::ScanSurface()
{
	if (!HasAuthority() || !Mesh->GetStaticMesh() ||
		(PadState != EMousePadState::Ready && PadState != EMousePadState::Recovering))
	{
		return;
	}
	// Use the unrotated footprint and actual root bounds, never a shell's larger radius.
	const FVector Half = Mesh->GetStaticMesh()->GetBounds().BoxExtent * GetActorScale3D().GetAbs();
	const FVector Extent(Half.X, Half.Y, TriggerHeight * 0.5);
	const FVector Center = GetActorLocation() + FVector(0, 0, Half.Z + Extent.Z);
	TArray<FOverlapResult> Hits;
	GetWorld()->OverlapMultiByObjectType(Hits, Center, GetActorQuat(),
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllDynamicObjects), FCollisionShape::MakeBox(Extent),
		FCollisionQueryParams(SCENE_QUERY_STAT(LaunchPadSurface), false, this));

	TSet<TWeakObjectPtr<AActor>> Present;
	TMap<AActor*, AMousePackedPropShell*> Candidates;
	for (const FOverlapResult& Hit : Hits)
	{
		AActor* Actor = Hit.GetActor();
		auto* Shell = Cast<AMousePackedPropShell>(Actor);
		if (Shell)
		{
			Actor = Shell->GetPayload();
		}
		if (!IsValid(Actor) || Actor == this || Present.Contains(Actor))
		{
			continue;
		}
		auto* Body = Cast<UPrimitiveComponent>(Actor->GetRootComponent());
		if (!Body)
		{
			continue;
		}
		const FBoxSphereBounds& Bounds = Body->Bounds;
		const FVector Local = GetActorQuat().UnrotateVector(Bounds.Origin - GetActorLocation());
		const double Bottom = Local.Z - Bounds.BoxExtent.Z;
		if (FMath::Abs(Local.X) > Half.X || FMath::Abs(Local.Y) > Half.Y || Local.Z < Half.Z ||
			Bottom < -Half.Z - 3.0 || Bottom > Half.Z + TriggerHeight)
		{
			continue;
		}
		Present.Add(Actor);
		if (PadState == EMousePadState::Ready && !LaunchedHere.Contains(Actor))
		{
			Shell = Shell ? Shell : AMousePackedPropShell::FindForActor(*Actor);
			if (CanLaunch(*Actor, Shell) && !IsSurfaceBlocked(*Body, GetActorLocation().Z + Half.Z))
			{
				Candidates.Add(Actor, Shell);
			}
		}
	}
	LaunchedHere = LaunchedHere.Intersect(Present);
	if (Candidates.IsEmpty())
	{
		return;
	}
	SetPadState(EMousePadState::Recovering);
	GetWorldTimerManager().SetTimer(TransitionTimer, this, &ThisClass::BecomeReady, RecoveryTime);
	for (const auto& Pair : Candidates)
	{
		if (IsValid(Pair.Key) && Launch(*Pair.Key, Pair.Value))
		{
			LaunchedHere.Add(Pair.Key);
			UE_LOG(LogMouseMouse, Verbose, TEXT("Launch pad %s fired %s wrapped=%d deployer=%s velocity=%s"),
				*GetName(), *Pair.Key->GetName(), Pair.Value != nullptr, *GetNameSafe(LastDeployer.Get()), *GetLaunchVelocity().ToCompactString());
		}
	}
}
