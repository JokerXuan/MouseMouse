#include "Items/Tools/MousePackedPropShell.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Items/Tools/MouseBubbleVisualComponent.h"
#include "Items/Tools/MouseDeflectableFlight.h"
#include "MouseMouseCharacter.h"
#include "Net/UnrealNetwork.h"
#include "Rat/MouseRatCharacter.h"
#include "UI/MouseWorldStatusComponent.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "PackedBubble"

AMousePackedPropShell::AMousePackedPropShell()
{
	PrimaryActorTick.bCanEverTick = true;
	SetNetUpdateFrequency(30.0f);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Mesh->SetStaticMesh(Sphere.Object);
	Mesh->SetAbsolute(false, false, true);
	Mesh->SetVisibility(false);
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Mesh->SetCollisionObjectType(ECC_WorldDynamic);
	Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetGenerateOverlapEvents(false);
	Visual = CreateDefaultSubobject<UMouseBubbleVisualComponent>(TEXT("Bubble Shell"));
	Visual->SetupAttachment(Mesh);
	ChargeStatus = CreateDefaultSubobject<UMouseWorldStatusComponent>(TEXT("Throw Charge"));
	ChargeStatus->SetupAttachment(Mesh);
}

AMousePackedPropShell* AMousePackedPropShell::Create(AActor& Target, FVector Center, float Radius, float Seconds)
{
	const FTransform Transform(FRotator::ZeroRotator, Center);
	AMousePackedPropShell* Shell = Target.GetWorld()->SpawnActorDeferred<AMousePackedPropShell>(
		StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Shell)
	{
		return nullptr;
	}
	Shell->Payload = &Target;
	Shell->PayloadOffset = Target.GetActorLocation() - Center;
	Shell->ShellRadius = Radius;
	Shell->LastFreeLocation = Center;
	Shell->ExpireTime = Target.GetWorld()->GetTimeSeconds() + Seconds;
	Shell->bPropActorCollision = Target.GetActorEnableCollision();
	if (const UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Target.GetRootComponent()))
	{
		Shell->bPropGravity = Body->IsGravityEnabled();
	}
	Shell->FinishSpawning(Transform);
	Shell->FollowPayload();
	Target.OnDestroyed.AddDynamic(Shell, &ThisClass::OnTargetDestroyed);
	Shell->ForceNetUpdate();
	return Shell;
}

AMousePackedPropShell* AMousePackedPropShell::WrapRat(AMouseRatCharacter& Rat, float Seconds)
{
	return Create(Rat, Rat.GetActorLocation(),
		Rat.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 1.28f, Seconds);
}

AMousePackedPropShell* AMousePackedPropShell::FindForActor(const AActor& Actor)
{
	if (const auto* Player = Cast<AMouseMouseCharacter>(Actor.GetAttachParentActor()))
	{
		AMousePackedPropShell* Held = Cast<AMousePackedPropShell>(Player->GetHeldActor());
		return Held && Held->GetPayload() == &Actor ? Held : nullptr;
	}
	TArray<AActor*> Attached;
	Actor.GetAttachedActors(Attached);
	for (AActor* Child : Attached)
	{
		// A player holding a bubble also has an attached shell, but is not its payload.
		if (auto* Shell = Cast<AMousePackedPropShell>(Child); Shell && Shell->GetPayload() == &Actor)
		{
			return Shell;
		}
	}
	return nullptr;
}

void AMousePackedPropShell::TryPack(UPrimitiveComponent& Prop, float MaxMass, float Duration, APawn* Source)
{
	AActor* Actor = Prop.GetOwner();
	if (!IsValid(Actor) || !Actor->HasAuthority() || Actor->GetAttachParentActor() ||
		Actor->GetRootComponent() != &Prop || !Prop.IsSimulatingPhysics() || Prop.GetMass() > MaxMass ||
		FindForActor(*Actor))
	{
		return;
	}
	AMousePickupActor* Pickup = Cast<AMousePickupActor>(Actor);
	if (Pickup && (Pickup->GetHolder() || !Pickup->CanBePickedUp()))
	{
		return;
	}
	const float PropWrapSeconds = FMath::Max(0.25f, Duration);
	if (AMousePackedPropShell* Shell = Create(*Actor, Prop.Bounds.Origin,
		FMath::Clamp(Prop.Bounds.SphereRadius * 1.12f, 12.0f, 100.0f), PropWrapSeconds))
	{
		Actor->SetReplicates(true);
		Actor->SetReplicateMovement(true);
		if (Pickup)
		{
			Pickup->SetPackedShell(Shell);
		}
		Actor->SetInstigator(Source);
		Prop.SetEnableGravity(false);
		Shell->SetLifeSpan(PropWrapSeconds);
	}
}

void AMousePackedPropShell::BeginPlay()
{
	Super::BeginPlay();
	OnRep_Payload();
}

void AMousePackedPropShell::OnRep_Payload()
{
	const bool bRatShell = Cast<AMouseRatCharacter>(Payload) != nullptr;
	Mesh->SetRelativeScale3D(FVector(ShellRadius / 50.0f));
	Mesh->SetCollisionResponseToChannel(ECC_Visibility, bRatShell ? ECR_Ignore : ECR_Block);
	Visual->Resize(ShellRadius);
	Visual->SetVisibility(!bRatShell);
}

void AMousePackedPropShell::FollowPayload()
{
	if (IsValid(Payload))
	{
		SetActorLocation(Payload->GetActorLocation() - PayloadOffset);
		AttachToActor(Payload, FAttachmentTransformRules::KeepWorldTransform);
	}
}

void AMousePackedPropShell::AttachCarriedPayload()
{
	// Both actors use the same hand transform. Reversing a parent/child pair on
	// pickup would create a transient attachment cycle on an out-of-order peer.
	if (USceneComponent* Hand = Mesh->GetAttachParent(); Hand && Hand->GetOwner() == GetHolder())
	{
		Payload->SetActorLocation(GetActorLocation() + PayloadOffset, false, nullptr, ETeleportType::TeleportPhysics);
		Payload->AttachToComponent(Hand, FAttachmentTransformRules::KeepWorldTransform);
	}
}

bool AMousePackedPropShell::CanBePickedUp() const
{
	return Super::CanBePickedUp() && IsValid(Payload);
}

bool AMousePackedPropShell::IsFreeForVolley() const
{
	return CanBePickedUp() && !GetHolder();
}

void AMousePackedPropShell::OnHolderChanged(ACharacter* OldHolder, ACharacter* NewHolder)
{
	Super::OnHolderChanged(OldHolder, NewHolder);
	ChargeStartTime = -1.0;
	if (!IsValid(Payload))
	{
		return;
	}
	if (NewHolder)
	{
		LastFreeLocation = Payload->GetActorLocation() - PayloadOffset;
		if (AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(Payload))
		{
			Rat->SetBubbleCarried(true);
		}
		else if (UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Payload->GetRootComponent()))
		{
			if (UMouseDeflectableFlight* Flight = Payload->FindComponentByClass<UMouseDeflectableFlight>())
			{
				Flight->CancelPhysicalFlight();
			}
			Body->SetSimulatePhysics(false);
			Payload->SetActorEnableCollision(false);
		}
		AttachCarriedPayload();
		Payload->ForceNetUpdate();
		return;
	}

	FVector Location = RequestedRelease.Get(LastFreeLocation);
	if (!RequestedRelease && OldHolder)
	{
		FindGentleRelease(*OldHolder, Location);
	}
	ReleasePayloadAt(Location, ReleaseVelocity, OldHolder, true);
	RequestedRelease.Reset();
	ReleaseVelocity = FVector::ZeroVector;
}

bool AMousePackedPropShell::FindGentleRelease(const ACharacter& Holder, FVector& Location) const
{
	const UCapsuleComponent* PlayerCapsule = Holder.GetCapsuleComponent();
	const AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(Payload);
	const UCapsuleComponent* Capsule = Rat ? Rat->GetCapsuleComponent() : nullptr;
	const float Radius = Capsule ? Capsule->GetScaledCapsuleRadius() :
		FMath::Max(ShellRadius, float(Payload->GetRootComponent()->Bounds.SphereRadius));
	const float Height = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : Radius;
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, Height);
	const ECollisionChannel Channel = Rat ? ECC_Pawn : ECC_PhysicsBody;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BubbleSetDown), false, &Holder);
	Query.AddIgnoredActor(this);
	Query.AddIgnoredActor(Payload);

	const FVector Forward = FRotator(0, Holder.GetBaseAimRotation().Yaw, 0).Vector();
	const double Reach = PlayerCapsule->GetScaledCapsuleRadius() + FMath::Max(Radius, ShellRadius) + 18.0;
	FVector Start = Holder.GetActorLocation();
	Start.Z += FMath::Max(0.f, Height + FloatHeight + 8.f - PlayerCapsule->GetScaledCapsuleHalfHeight());
	for (const double Angle : {0., 55., -55., 100., -100., 180.})
	{
		const FVector End = Start + Forward.RotateAngleAxis(Angle, FVector::UpVector) * Reach;
		if (GetWorld()->SweepTestByChannel(Start, End, FQuat::Identity, Channel, Shape, Query))
		{
			continue;
		}
		// A clear path over an edge is intentional. Never search all the way to
		// the lower floor or move back onto the deck just because support is absent.
		Location = End;
		FHitResult Floor;
		if (GetWorld()->SweepSingleByChannel(Floor, End, End - FVector::UpVector * 90., FQuat::Identity,
			Channel, Shape, Query) && Floor.IsValidBlockingHit() && Floor.ImpactNormal.Z > 0.6 &&
			!Cast<APawn>(Floor.GetActor()))
		{
			Location.Z = FMath::Min(End.Z, Floor.Location.Z + FloatHeight);
		}
		return true;
	}
	return false;
}

bool AMousePackedPropShell::FindThrowRelease(const ACharacter& Holder, const FVector& Direction, FVector& Location) const
{
	const FVector Start = Holder.GetPawnViewLocation();
	const FVector End = Start + Direction * (ShellRadius + 70.0f);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BubbleRelease), false, &Holder);
	Query.AddIgnoredActor(this);
	Query.AddIgnoredActor(Payload);
	const FCollisionShape Shape = FCollisionShape::MakeSphere(FMath::Max(12.f, ShellRadius * 0.78f));
	FCollisionObjectQueryParams Types;
	for (const ECollisionChannel Channel : {ECC_WorldStatic, ECC_WorldDynamic, ECC_PhysicsBody, ECC_Pawn})
	{
		Types.AddObjectTypesToQuery(Channel);
	}
	FHitResult Hit;
	if (GetWorld()->SweepSingleByObjectType(Hit, Start, End, FQuat::Identity, Types, Shape, Query))
	{
		if (Hit.bStartPenetrating || FVector::DistSquared(Start, Hit.Location) < FMath::Square(ShellRadius + 15.0f))
		{
			return false;
		}
		Location = Hit.Location - Direction * 3.0;
		return true;
	}
	Location = End;
	return true;
}

void AMousePackedPropShell::StartReleaseCharge(AMouseMouseCharacter& Player)
{
	if (HasAuthority() && Player.GetHeldActor() == this && GetHolder() == &Player &&
		IsValid(Payload) && ChargeStartTime < 0.0 && GetWorld()->GetTimeSeconds() < ExpireTime)
	{
		ChargeStartTime = GetWorld()->GetTimeSeconds();
	}
}

void AMousePackedPropShell::FinishReleaseCharge(AMouseMouseCharacter& Player, bool bCanceled)
{
	if (!HasAuthority() || Player.GetHeldActor() != this || GetHolder() != &Player || ChargeStartTime < 0.0)
	{
		return;
	}
	const double Duration = GetWorld()->GetTimeSeconds() - ChargeStartTime;
	ChargeStartTime = -1.0;
	if (bCanceled || !IsValid(Payload) || GetWorld()->GetTimeSeconds() >= ExpireTime)
	{
		return;
	}
	const FVector Aim = Player.GetBaseAimRotation().Vector();
	FVector Location;
	const bool bThrow = Duration > ShortPressSeconds;
	if (!(bThrow ? FindThrowRelease(Player, Aim, Location) : FindGentleRelease(Player, Location)))
	{
		return;
	}

	RequestedRelease = Location;
	if (bThrow)
	{
		const double Alpha = FMath::Clamp((Duration - ShortPressSeconds) /
			FMath::Max(0.01, double(FullChargeSeconds - ShortPressSeconds)), 0.0, 1.0);
		ReleaseVelocity = Aim * FMath::Lerp(MinimumThrowSpeed, MaximumThrowSpeed, Alpha);
	}
	Player.ReleaseHeldPickup(this);
}

void AMousePackedPropShell::ReleasePayloadAt(const FVector& Location, const FVector& Velocity, APawn* Source, bool bKeepWrapped)
{
	Payload->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Payload->SetActorLocation(Location + PayloadOffset, false, nullptr, ETeleportType::TeleportPhysics);
	if (AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(Payload))
	{
		Rat->ReleaseBubbleCarry(Velocity, Source);
	}
	else if (UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Payload->GetRootComponent()))
	{
		Payload->SetActorEnableCollision(bPropActorCollision);
		Body->SetEnableGravity(bPropGravity || !Velocity.IsNearlyZero());
		Body->SetSimulatePhysics(true);
		if (bKeepWrapped && Velocity.IsNearlyZero())
		{
			Body->SetEnableGravity(false);
			Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
		}
		else if (!Velocity.IsNearlyZero())
		{
			PropStrongUntil = GetWorld()->GetTimeSeconds() + 1.6;
			if (!UMouseDeflectableFlight::LaunchPhysicalActor(*Payload, Source, Velocity))
			{
				Body->SetPhysicsLinearVelocity(Velocity);
			}
		}
	}
	if (bKeepWrapped)
	{
		FollowPayload();
	}
	Payload->ForceNetUpdate();
}

void AMousePackedPropShell::PrimaryUseStarted()
{
	const AMouseMouseCharacter* Player = Cast<AMouseMouseCharacter>(GetHolder());
	if (Player && Player->IsLocallyControlled() && Player->GetHeldActor() == this)
	{
		ServerCatchHeldRat();
	}
}

void AMousePackedPropShell::ServerCatchHeldRat_Implementation()
{
	const AMouseMouseCharacter* Player = Cast<AMouseMouseCharacter>(GetHolder());
	AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(Payload);
	if (Player && Player->GetHeldActor() == this && Rat && Rat->IsBubbleWrapped() &&
		GetWorld()->GetTimeSeconds() < ExpireTime)
	{
		Rat->TryCapture(FRatCaptureContext::BubbleCatch());
	}
}

void AMousePackedPropShell::ShowLocalCharge(float Fraction)
{
	ChargeStatus->SetWorldLocation(GetActorLocation() + FVector(0, 0, ShellRadius + 9.0f));
	ChargeStatus->ShowStatus(LOCTEXT("ThrowCharge", "Q　投掷蓄力"), Fraction, 0.13f);
}

void AMousePackedPropShell::SyncClientAttachment(bool bEnding)
{
	// Holder, attachment and FRepMovement arrive on different actor channels.
	// Use the payload's first free transform to avoid smoothing from a raised hand.
	const bool bHeld = !bEnding && IsValid(GetHolder());
	UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Payload->GetRootComponent());
	if (!Payload->IsA<AMouseRatCharacter>() && Body)
	{
		Payload->SetActorEnableCollision(bPropActorCollision && !bHeld);
		const FRepMovement& Movement = Payload->GetReplicatedMovement();
		const bool bSimulate = !bHeld && Movement.bRepPhysics;
		if (Body->IsSimulatingPhysics() != bSimulate)
		{
			Body->SetSimulatePhysics(bSimulate);
		}
		if (bHeld)
		{
			bAwaitingFreeTransform = true;
		}
		else if (bAwaitingFreeTransform && !Payload->GetAttachmentReplication().AttachParent)
		{
			bAwaitingFreeTransform = false;
			if (bSimulate)
			{
				Payload->SetActorLocationAndRotation(FRepMovement::RebaseOntoLocalOrigin(Movement.Location, Payload),
					Movement.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
	}
	if (bHeld)
	{
		if (GetAttachParentActor() != GetHolder())
		{
			ApplyHolderState();
		}
		if (Payload->GetAttachParentActor() != GetHolder())
		{
			AttachCarriedPayload();
		}
		return;
	}
	if (!bEnding && !Payload->GetAttachParentActor() && GetAttachParentActor() != Payload)
	{
		FollowPayload();
	}
}

void AMousePackedPropShell::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsValid(Payload))
	{
		return;
	}
	if (!HasAuthority())
	{
		SyncClientAttachment(false);
	}
	const AGameStateBase* State = GetWorld()->GetGameState();
	const double Now = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	const bool bVisible = ExpireTime - Now > 2.0 || FMath::Fmod(Now, 0.34) < 0.24;
	if (AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(Payload))
	{
		Rat->RefreshBubbleVisibility(bVisible);
		if (HasAuthority() && !GetHolder())
		{
			Rat->UpdateGentleBubble(SamplePush(Rat->GetActorLocation(), DeltaSeconds), DeltaSeconds);
		}
	}
	else
	{
		Visual->SetVisibility(bVisible);
		if (HasAuthority() && !GetHolder())
		{
			UpdatePropFloat(DeltaSeconds);
		}
	}
}

FVector AMousePackedPropShell::SamplePush(const FVector& Center, float DeltaSeconds)
{
	const double Now = GetWorld()->GetTimeSeconds();
	GentlePushVelocity *= FMath::Exp(-3.8 * DeltaSeconds);
	if (Now < NextPushTime)
	{
		return GentlePushVelocity;
	}
	NextPushTime = Now + 0.25;
	TArray<FOverlapResult> Nearby;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BubblePush), false, Payload);
	Query.AddIgnoredActor(this);
	GetWorld()->OverlapMultiByObjectType(Nearby, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(ShellRadius + 9.0), Query);
	for (const FOverlapResult& Overlap : Nearby)
	{
		const AMouseMouseCharacter* Player = Cast<AMouseMouseCharacter>(Overlap.GetActor());
		if (!Player)
		{
			continue;
		}
		const FVector Direction = Player->GetVelocity().GetSafeNormal2D();
		const FVector Away = (Center - Player->GetActorLocation()).GetSafeNormal2D();
		if (Player->GetVelocity().SizeSquared2D() > FMath::Square(70.0) && FVector::DotProduct(Away, Direction) > 0.30)
		{
			GentlePushVelocity = Direction.RotateAngleAxis(FMath::FRandRange(-8.0f, 8.0f), FVector::UpVector) * 122.0;
			break;
		}
	}
	return GentlePushVelocity;
}

void AMousePackedPropShell::UpdatePropFloat(float DeltaSeconds)
{
	UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Payload->GetRootComponent());
	if (!Body || !Body->IsSimulatingPhysics() || GetWorld()->GetTimeSeconds() < PropStrongUntil)
	{
		return;
	}
	const FVector Center = Body->Bounds.Origin;
	const double HalfHeight = Body->Bounds.BoxExtent.Z;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(BubblePropSupport), false, Payload);
	Query.AddIgnoredActor(this);
	FHitResult Floor;
	if (!GetWorld()->LineTraceSingleByChannel(Floor, Center, Center - FVector::UpVector * (HalfHeight + 150.0),
		ECC_Visibility, Query) || Floor.ImpactNormal.Z < 0.6)
	{
		Body->SetEnableGravity(true);
		return;
	}

	Body->SetEnableGravity(false);
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextDriftChange)
	{
		PropDrift = FMath::VRand().GetSafeNormal2D() * DriftSpeed;
		NextDriftChange = Now + FMath::FRandRange(0.9, 1.8);
	}
	const double TargetZ = Floor.ImpactPoint.Z + HalfHeight + FloatHeight;
	FVector Desired = PropDrift + SamplePush(Center, DeltaSeconds);
	Desired.Z = FMath::Clamp((TargetZ - Center.Z) * 2.4, -60.0, 60.0);
	FHitResult Ceiling;
	if (Desired.Z > 0.0 && GetWorld()->LineTraceSingleByChannel(Ceiling, Center,
		Center + FVector::UpVector * (HalfHeight + 5.0), ECC_Visibility, Query))
	{
		Desired.Z = 0.0;
	}
	Body->SetPhysicsLinearVelocity(FMath::VInterpTo(Body->GetPhysicsLinearVelocity(), Desired, DeltaSeconds, 4.3));
}

bool AMousePackedPropShell::LaunchFromPad(const FVector& Velocity, APawn* Deployer)
{
	if (!HasAuthority() || !IsFreeForVolley() || Payload->GetAttachParentActor())
	{
		return false;
	}
	if (AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(Payload))
	{
		return Rat->ApplyExternalLaunch(Velocity, Deployer);
	}
	if (!UMouseDeflectableFlight::LaunchPhysicalActor(*Payload, Deployer, Velocity))
	{
		return false;
	}
	// UpdatePropFloat already yields while the swept driver owns the body.
	CastChecked<UPrimitiveComponent>(Payload->GetRootComponent())->SetEnableGravity(true);
	PropStrongUntil = GetWorld()->GetTimeSeconds() + 0.20;
	return true;
}

void AMousePackedPropShell::ApplyPropWind(const FVector& VelocityChange, APawn* Source)
{
	if (!HasAuthority() || !IsFreeForVolley() || Cast<AMouseRatCharacter>(Payload) || VelocityChange.ContainsNaN())
	{
		return;
	}
	if (UMouseDeflectableFlight* Flight = Payload->FindComponentByClass<UMouseDeflectableFlight>();
		Flight && Flight->IsPhysicalFlightActive())
	{
		Flight->Velocity = (Flight->Velocity + VelocityChange).GetClampedToMaxSize(1650.0);
	}
	else if (UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Payload->GetRootComponent()); Body && Body->IsSimulatingPhysics())
	{
		const FVector Velocity = (Body->GetPhysicsLinearVelocity() + VelocityChange).GetClampedToMaxSize(1300.0);
		if (Velocity.SizeSquared() > FMath::Square(300.0))
		{
			PropStrongUntil = GetWorld()->GetTimeSeconds() + 1.15;
			Body->SetEnableGravity(true);
			if (UMouseDeflectableFlight::LaunchPhysicalActor(*Payload, Source, Velocity))
			{
				return;
			}
		}
		Body->SetPhysicsLinearVelocity(Velocity);
	}
}

bool AMousePackedPropShell::VolleyFrom(AMouseRatCharacter& Rat)
{
	if (!HasAuthority() || !IsFreeForVolley())
	{
		return false;
	}
	const FVector Offset = GetActorLocation() - Rat.GetActorLocation();
	FHitResult Contact(&Rat, Rat.GetCapsuleComponent(), GetActorLocation(), Offset.GetSafeNormal());
	Contact.bBlockingHit = true;
	FMouseVolleyResult Result;
	if (!Rat.TryVolleyFlight(*Payload, -Offset.GetSafeNormal() * 350.0, Contact, Result))
	{
		return false;
	}
	if (AMouseRatCharacter* BubbleRat = Cast<AMouseRatCharacter>(Payload))
	{
		BubbleRat->RedirectBubbleFlight(Result.Velocity, &Rat, Result.Target);
		return true;
	}
	PropStrongUntil = GetWorld()->GetTimeSeconds() + 1.6;
	return UMouseDeflectableFlight::LaunchPhysicalActor(*Payload, Payload->GetInstigator(), Result.Velocity, &Result);
}

void AMousePackedPropShell::OnTargetDestroyed(AActor* DestroyedActor)
{
	Payload = nullptr;
	Destroy();
}

void AMousePackedPropShell::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(Payload))
	{
		Payload->OnDestroyed.RemoveDynamic(this, &ThisClass::OnTargetDestroyed);
		if (HasAuthority() && EndPlayReason == EEndPlayReason::Destroyed)
		{
			if (ACharacter* Holder = GetHolder())
			{
				FVector Location = LastFreeLocation;
				FindGentleRelease(*Holder, Location);
				ReleasePayloadAt(Location, FVector::ZeroVector, Holder, false);
			}
			else if (UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Payload->GetRootComponent());
				Body && !Cast<AMouseRatCharacter>(Payload))
			{
				// Any active swept flight keeps its velocity and gravity through expiry.
				Body->SetEnableGravity(bPropGravity);
			}
			if (AMousePickupActor* Pickup = Cast<AMousePickupActor>(Payload))
			{
				Pickup->SetPackedShell(nullptr);
			}
		}
		else if (!HasAuthority() && EndPlayReason == EEndPlayReason::Destroyed)
		{
			SyncClientAttachment(true);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void AMousePackedPropShell::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMousePackedPropShell, Payload);
	DOREPLIFETIME_CONDITION(AMousePackedPropShell, PayloadOffset, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AMousePackedPropShell, ShellRadius, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AMousePackedPropShell, ExpireTime, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AMousePackedPropShell, bPropActorCollision, COND_InitialOnly);
}

#undef LOCTEXT_NAMESPACE
