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
	if (AMousePackedPropShell* Parent = Cast<AMousePackedPropShell>(Actor.GetAttachParentActor()))
	{
		return Parent;
	}
	TArray<AActor*> Attached;
	Actor.GetAttachedActors(Attached);
	for (AActor* Child : Attached)
	{
		if (AMousePackedPropShell* Shell = Cast<AMousePackedPropShell>(Child))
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
		Payload->SetActorLocation(GetActorLocation() + PayloadOffset, false, nullptr, ETeleportType::TeleportPhysics);
		Payload->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
		Payload->ForceNetUpdate();
		return;
	}

	FVector Location = RequestedRelease.Get(LastFreeLocation);
	if (!RequestedRelease && OldHolder)
	{
		FindSafeRelease(*OldHolder, OldHolder->GetBaseAimRotation().Vector(), Location);
	}
	ReleasePayloadAt(Location, ReleaseVelocity, OldHolder, true);
	RequestedRelease.Reset();
	ReleaseVelocity = FVector::ZeroVector;
}

bool AMousePackedPropShell::FindSafeRelease(const ACharacter& Holder, const FVector& Direction, FVector& Location) const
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
	if (!FindSafeRelease(Player, Aim, Location))
	{
		return;
	}

	RequestedRelease = Location;
	if (Duration > ShortPressSeconds)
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

void AMousePackedPropShell::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsValid(Payload))
	{
		return;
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
		if (!HasAuthority())
		{
			Payload->SetActorEnableCollision(bPropActorCollision && !GetHolder());
		}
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

void AMousePackedPropShell::ApplyPropWind(const FVector& VelocityChange)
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
			if (UMouseDeflectableFlight::LaunchPhysicalActor(*Payload, Payload->GetInstigator(), Velocity))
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
				FindSafeRelease(*Holder, Holder->GetBaseAimRotation().Vector(), Location);
				ReleasePayloadAt(Location, FVector::ZeroVector, nullptr, false);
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
		else if (!HasAuthority() && !Cast<AMouseRatCharacter>(Payload))
		{
			Payload->SetActorEnableCollision(bPropActorCollision);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void AMousePackedPropShell::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMousePackedPropShell, Payload);
	DOREPLIFETIME_CONDITION(AMousePackedPropShell, ShellRadius, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AMousePackedPropShell, ExpireTime, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AMousePackedPropShell, bPropActorCollision, COND_InitialOnly);
}

#undef LOCTEXT_NAMESPACE
