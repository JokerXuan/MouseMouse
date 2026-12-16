#include "Items/Tools/MouseDeflectableFlight.h"

#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Items/MousePickupActor.h"
#include "Items/Tools/MousePackedPropShell.h"
#include "Net/UnrealNetwork.h"
#include "MouseMouseCharacter.h"
#include "Rat/MouseRatCharacter.h"

UMouseDeflectableFlight::UMouseDeflectableFlight()
{
	SetIsReplicatedByDefault(true);
}

void UMouseDeflectableFlight::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UMouseDeflectableFlight, LastVolley);
}

void UMouseDeflectableFlight::CheckIncomingPhysics(AMouseRatCharacter& Defender, float DeltaSeconds)
{
	// A short look-ahead only selects the movement driver. The real movement sweep
	// must still hit the defender before HandleBlockingHit can award a volley.
	UWorld* World = Defender.GetWorld();
	const double Horizon = FMath::Clamp(2.0 * DeltaSeconds, 0.045, 0.12);
	TArray<FOverlapResult> Nearby;
	World->OverlapMultiByObjectType(Nearby, Defender.GetActorLocation(), FQuat::Identity,
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllDynamicObjects), FCollisionShape::MakeSphere(140.0 + 2600.0 * Horizon),
		FCollisionQueryParams(SCENE_QUERY_STAT(VolleyNearby), false, &Defender));
	for (const FOverlapResult& Overlap : Nearby)
	{
		UPrimitiveComponent* Body = Overlap.GetComponent();
		AActor* Actor = Overlap.GetActor();
		if (!IsValid(Actor) || !Body || Actor->GetRootComponent() != Body || Actor->GetAttachParentActor() ||
			!Body->IsSimulatingPhysics() || Body->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block)
		{
			continue;
		}
		const FVector Speed = Body->GetPhysicsLinearVelocity();
		if (Speed.IsNearlyZero() || Speed.ContainsNaN())
		{
			continue;
		}
		if (const AMousePickupActor* Pickup = Cast<AMousePickupActor>(Actor))
		{
			const AMousePackedPropShell* Shell = AMousePackedPropShell::FindForActor(*Actor);
			if (Pickup->GetHolder() || (!Pickup->CanBePickedUp() && !(Shell && Shell->IsFreeForVolley())))
			{
				continue;
			}
		}

		const FVector Start = Body->GetComponentLocation();
		const FQuat Rotation = Body->GetComponentQuat();
		FComponentQueryParams Probe(SCENE_QUERY_STAT(VolleyApproach), Actor);
		TArray<FHitResult> Hits;
		FVector End = Start + Speed * Horizon;
		if (Body->IsGravityEnabled())
		{
			End.Z += World->GetGravityZ() * 0.5 * Horizon * Horizon;
		}
		if (!World->ComponentSweepMulti(Hits, Body, Start, End, Rotation, Probe) ||
			Hits.Last().GetActor() != &Defender || FVector::DotProduct(End - Start, Hits.Last().ImpactNormal) >= 0)
		{
			continue;
		}
		// Sweep the actual body, including its rotation, to distinguish a supported
		// slide from an airborne apex with exactly zero vertical velocity.
		Probe.AddIgnoredActor(&Defender);
		if (World->ComponentSweepMulti(Hits, Body, Start, Start - FVector::UpVector * 4.0, Rotation, Probe) &&
			Hits.Last().ImpactNormal.Z > 0.55)
		{
			continue;
		}
		StartPhysicalFlight(*Actor, Actor->GetInstigator(), Speed, nullptr, true);
	}
}

bool UMouseDeflectableFlight::LaunchPhysicalActor(AActor& Actor, APawn* Source, const FVector& LaunchVelocity,
	const FMouseVolleyResult* InitialVolley)
{
	return StartPhysicalFlight(Actor, Source, LaunchVelocity, InitialVolley, false);
}

bool UMouseDeflectableFlight::StartPhysicalFlight(AActor& Actor, APawn* Source, const FVector& LaunchVelocity,
	const FMouseVolleyResult* InitialVolley, bool bResumeChaos)
{
	UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Actor.GetRootComponent());
	if (!Actor.HasAuthority() || !Body || Actor.GetAttachParentActor() || LaunchVelocity.ContainsNaN() ||
		LaunchVelocity.IsNearlyZero() || !Body->IsQueryCollisionEnabled())
	{
		return false;
	}
	Actor.SetReplicates(true);
	Actor.SetReplicateMovement(true);
	UMouseDeflectableFlight* Flight = Actor.FindComponentByClass<UMouseDeflectableFlight>();
	if (!Flight)
	{
		Flight = NewObject<UMouseDeflectableFlight>(&Actor);
		Flight->bAutoActivate = false;
		Flight->bInitialVelocityInLocalSpace = false;
		Flight->bShouldBounce = false;
		Flight->MaxSpeed = 2600.0f;
		Actor.AddInstanceComponent(Flight);
		Flight->RegisterComponent();
		Flight->OnProjectileStop.AddDynamic(Flight, &ThisClass::FinishPhysicalFlight);
	}
	Flight->CancelPhysicalFlight();
	Body->SetSimulatePhysics(false);
	Flight->PhysicalBody = Body;
	Flight->LaunchSource.Reset();
	if (!bResumeChaos)
	{
		Actor.SetInstigator(Source);
		Flight->LastVolley = FMouseVolleyResult();
		if (Source && !InitialVolley)
		{
			Body->IgnoreActorWhenMoving(Source, true);
			Flight->LaunchSource = Source;
		}
	}
	if (InitialVolley)
	{
		Flight->LastVolley = *InitialVolley;
		AMouseRatCharacter* Defender = InitialVolley->Defender;
		Body->IgnoreActorWhenMoving(Defender, true);
		Flight->DeflectionIgnores.Add(Defender, Actor.GetWorld()->GetTimeSeconds() + 0.09);
	}
	Flight->bPhysicalFlight = true;
	Flight->SetUpdatedComponent(Body);
	Flight->Velocity = LaunchVelocity;
	Flight->Activate(true);
	Actor.ForceNetUpdate();
	return true;
}

void UMouseDeflectableFlight::CancelPhysicalFlight()
{
	if (!bPhysicalFlight)
	{
		return;
	}
	if (UPrimitiveComponent* Body = PhysicalBody.Get())
	{
		if (APawn* Source = LaunchSource.Get())
		{
			Body->IgnoreActorWhenMoving(Source, false);
		}
		for (const auto& Pair : DeflectionIgnores)
		{
			if (AActor* Rat = Pair.Key.Get())
			{
				Body->IgnoreActorWhenMoving(Rat, false);
			}
		}
	}
	DeflectionIgnores.Reset();
	bPhysicalFlight = false;
	SetUpdatedComponent(nullptr);
	Deactivate();
}

void UMouseDeflectableFlight::FinishPhysicalFlight(const FHitResult& Hit)
{
	if (!bPhysicalFlight || !GetOwner()->HasAuthority())
	{
		return;
	}
	if (AMouseMouseCharacter* Player = Cast<AMouseMouseCharacter>(Hit.GetActor()))
	{
		Player->ApplyVolleyKnockback(LastImpactVelocity);
	}
	CancelPhysicalFlight();
	if (UPrimitiveComponent* Body = PhysicalBody.Get())
	{
		Body->SetSimulatePhysics(true);
		if (Body->IsSimulatingPhysics())
		{
			const FVector Bounce = LastImpactVelocity.MirrorByVector(Hit.ImpactNormal) * 0.24;
			Body->SetPhysicsLinearVelocity(Bounce);
		}
	}
	GetOwner()->ForceNetUpdate();
}

void UMouseDeflectableFlight::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* TickFunction)
{
	if (!GetOwner()->HasAuthority())
	{
		return;
	}
	if (bPhysicalFlight && LaunchSource.IsValid() && UpdatedPrimitive &&
		!UpdatedPrimitive->Bounds.GetBox().Intersect(LaunchSource->GetComponentsBoundingBox(true)))
	{
		UpdatedPrimitive->IgnoreActorWhenMoving(LaunchSource.Get(), false);
		LaunchSource.Reset();
	}
	for (auto It = DeflectionIgnores.CreateIterator(); It; ++It)
	{
		AActor* Rat = It.Key().Get();
		if (!Rat || !UpdatedPrimitive)
		{
			It.RemoveCurrent();
		}
		else if (GetWorld()->GetTimeSeconds() >= It.Value() &&
			!UpdatedPrimitive->Bounds.GetBox().Intersect(Rat->GetComponentsBoundingBox(true)))
		{
			UpdatedPrimitive->IgnoreActorWhenMoving(Rat, false);
			It.RemoveCurrent();
		}
	}
	Super::TickComponent(DeltaTime, TickType, TickFunction);
}

UProjectileMovementComponent::EHandleBlockingHitResult UMouseDeflectableFlight::HandleBlockingHit(
	const FHitResult& Hit, float TimeTick, const FVector& MoveDelta, float& SubTickTimeRemaining)
{
	LastImpactVelocity = Velocity;
	AMouseRatCharacter* Rat = Cast<AMouseRatCharacter>(Hit.GetActor());
	FMouseVolleyResult Result;
	if (Rat && UpdatedPrimitive && Rat->TryVolleyFlight(*GetOwner(), Velocity, Hit, Result))
	{
		LastVolley = Result;
		Velocity = Result.Velocity;
		UpdatedPrimitive->IgnoreActorWhenMoving(Rat, true);
		DeflectionIgnores.Add(Rat, GetWorld()->GetTimeSeconds() + 0.09);
		// The launch-time ignore only prevents a muzzle overlap. A returned shot can hit its sender.
		if (AActor* Source = GetOwner()->GetInstigator())
		{
			UpdatedPrimitive->IgnoreActorWhenMoving(Source, false);
		}
		if (GetOwner()->GetLifeSpan() > 0.0f && GetOwner()->GetLifeSpan() < MinimumLifetimeAfterVolley)
		{
			GetOwner()->SetLifeSpan(MinimumLifetimeAfterVolley);
		}
		GetOwner()->ForceNetUpdate();
		return EHandleBlockingHitResult::AdvanceNextSubstep;
	}
	return Super::HandleBlockingHit(Hit, TimeTick, MoveDelta, SubTickTimeRemaining);
}
