#include "Rat/MouseRatVisual.h"

#include "Animation/AnimationPoseData.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Capture/MouseDeployableCaptureTool.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"
#include "MouseMouseCharacter.h"
#include "Rat/MouseRatAIController.h"
#include "Rat/MouseRatCharacter.h"

UMouseRatVisual::UMouseRatVisual()
{
	SetIsReplicatedByDefault(true);
	SetCollisionProfileName(TEXT("NoCollision"));
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	SetEnableGravity(false);
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UMouseRatVisual::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UMouseRatVisual, Profile, COND_InitialOnly);
	DOREPLIFETIME(UMouseRatVisual, Motion);
	DOREPLIFETIME(UMouseRatVisual, StartedAt);
	DOREPLIFETIME(UMouseRatVisual, SurfaceNormal);
	DOREPLIFETIME(UMouseRatVisual, LookTarget);
	DOREPLIFETIME(UMouseRatVisual, NoticedAt);
}

void UMouseRatVisual::Configure(UMouseRatVisualProfile* InProfile)
{
	Profile = InProfile;
	ApplyProfile();
}

void UMouseRatVisual::ApplyProfile()
{
	if (!Profile || !Profile->Mesh || !Profile->AnimClass || !GetOwner())
	{
		return;
	}

	// Retain ACharacter's smoothing transform / carry socket and the body's physics root.
	const auto* Rat = Cast<AMouseRatCharacter>(GetOwner());
	if (Rat)
	{
		const auto* Capsule = Rat->GetCapsuleComponent();
		const double Height = Capsule->GetUnscaledCapsuleHalfHeight();
		const double Gap = GetWorld()->IsGameWorld() ? 2.0 / FMath::Max(.05, Capsule->GetComponentScale().Z) : 0.;
		const FTransform Fit(FRotator(0,-90,0), FVector(0,0,-Height-Gap),
			FVector(Profile->VisualScale * Height / FMath::Max(1.f, Profile->ReferenceHalfHeight)));
		SetRelativeTransform(Fit.GetRelativeTransform(Rat->GetMesh()->GetRelativeTransform()));
	}
	else
	{
		// The captured item's physics root has non-uniform scale.
		SetAbsolute(false, false, true);
		SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator(0,-90,0));
		SetRelativeScale3D(FVector(Profile->CapturedScale * Profile->VisualScale));
		Motion = TEXT("Rest");
	}
	if (auto* Parent = GetAttachParent())
	{
		Parent->SetVisibility(false, false);
	}
	SetSkeletalMesh(Profile->Mesh);
	BiteInJaw = FVector::ZeroVector;
	if (Rat && !Profile->TrapBite.IsZero())
	{
		const int32 Jaw = GetBoneIndex(TEXT("jaw"));
		const auto& InverseBind = Profile->Mesh->GetRefBasesInvMatrix();
		if (InverseBind.IsValidIndex(Jaw))
		{
			BiteInJaw = FMatrix(InverseBind[Jaw]).TransformPosition(Profile->TrapBite);
		}
	}
	SetAnimInstanceClass(Profile->AnimClass);
	SetComponentTickEnabled(true);
}

void UMouseRatVisual::OnToolDeposited()
{
	// Only the normal escape endpoint signals this. Wind, capture and tool loss never do.
	if (Profile && Profile->Motions.Contains(TEXT("HideTrap")))
	{
		DepositUntil = GetWorld()->GetTimeSeconds() + .40;
	}
}

void UMouseRatVisual::FinalizeBoneTransform()
{
	Super::FinalizeBoneTransform();
	if (!BiteInJaw.IsZero())
	{
		if (const auto* Rat = Cast<AMouseRatCharacter>(GetOwner()))
		{
			UpdateToolGrip(*Rat);
		}
	}
}

void UMouseRatVisual::UpdateToolGrip(const AMouseRatCharacter& Rat)
{
	auto* Point = Rat.GetCarryPoint();
	const auto* Tool = Rat.GetCarriedTool();
	if (!Point) return;
	if (!IsValid(Tool) || Tool->GetHolder() != &Rat)
	{
		if (OriginalCarryPoint)
		{
			Point->SetRelativeTransform(*OriginalCarryPoint);
			OriginalCarryPoint.Reset();
		}
		return;
	}
	const auto* Root = Cast<UStaticMeshComponent>(Tool->GetRootComponent());
	if (!Root || !Root->GetStaticMesh()) return;
	if (!OriginalCarryPoint) OriginalCarryPoint = Point->GetRelativeTransform();

	// The existing trap is a large centred box. Grip the near bottom corner and
	// angle the far edge down, leaving space for the nose and clearance below.
	const FVector Bite = GetSocketTransform(TEXT("jaw")).TransformPosition(BiteInJaw);
	const FBox ToolBounds = Root->GetStaticMesh()->GetBoundingBox();
	const FVector Scale = Root->GetComponentScale();
	const FVector Corner = FVector(ToolBounds.Min.X, ToolBounds.Max.Y, ToolBounds.Min.Z) * Scale;
	const double Diagonal = (ToolBounds.GetSize() * Scale).Size2D();
	const double Clearance = Bite.Z - Rat.GetActorLocation().Z + Rat.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const double Down = FMath::Asin(FMath::Clamp((Clearance-4.) / FMath::Max(Diagonal,1.), 0., .18));
	const FQuat Aim = FRotator(0, GetComponentRotation().Yaw + 90., 0).Quaternion();
	const FQuat Orientation = Aim * FQuat(FVector::RightVector, Down) * FRotator(0,45,0).Quaternion();
	Point->SetWorldLocationAndRotation(Bite - Orientation.RotateVector(Corner), Orientation);
}

void UMouseRatVisual::TickComponent(float Delta, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	const auto* Rat = Cast<AMouseRatCharacter>(GetOwner());
	if (Profile && Rat && Rat->HasAuthority() && Rat->HasActorBegunPlay())
	{
		Sample(*Rat);
	}
	if (Rat && !BiteInJaw.IsZero())
	{
		// Offscreen releases still need the last evaluated jaw on the server.
		VisibilityBasedAnimTickOption = IsValid(Rat->GetCarriedTool()) || OriginalCarryPoint
			? EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones
			: EVisibilityBasedAnimTickOption::AlwaysTickPose;
	}
	if (Profile && Rat && GetNetMode() != NM_DedicatedServer)
	{
		UpdateAttention(Delta);
	}
	Super::TickComponent(Delta, TickType, Tick);
}

// Use the existing sweep. Only pose the overhang away from a wall, never displace the capsule.
void UMouseRatVisual::RememberSurface(const FHitResult& Hit)
{
	if (Profile && GetOwner()->HasAuthority() && Hit.IsValidBlockingHit()
		&& FMath::Abs(Hit.ImpactNormal.Z) < .2 && Hit.GetComponent()
		&& Hit.GetComponent()->GetCollisionObjectType() == ECC_WorldStatic)
	{
		ContactLocation = Hit.Location;
		SurfaceNormal = Hit.ImpactNormal.GetSafeNormal2D();
	}
}

void UMouseRatVisual::Sample(const AMouseRatCharacter& Rat)
{
	if (!SurfaceNormal.IsZero() && (Rat.IsBubbleWrapped() ||
		FVector::DistSquared2D(ContactLocation, Rat.GetActorLocation()) > 100.))
	{
		SurfaceNormal = FVector::ZeroVector;
	}
	const double Now = Rat.GetWorld()->GetTimeSeconds();
	const double Speed = Rat.GetVelocity().Size2D();
	const double Yaw = Rat.GetActorRotation().Yaw;
	const auto* AI = Cast<AMouseRatAIController>(Rat.GetController());
	const bool bNotice = AI && AI->IsNoticingPlayer();
	const bool bAlarm = AI && !bNotice && AI->GetFoodBehaviorState() == ERatFoodBehaviorState::Fleeing;
	const bool bAir = Rat.GetCharacterMovement()->IsFalling() || Rat.IsInImpactFlight();
	const bool bHasFood = Rat.GetCarriedFood() != nullptr;
	const bool bThief = Profile->Motions.Contains(TEXT("CarryTrap"));
	const bool bCarrying = bThief && IsValid(Rat.GetCarriedTool());
	if (bCarrying && !bWasCarrying) CelebrateUntil = Now + .33;
	bWasCarrying = bCarrying;
	if (Rat.IsExternalMovementActive() || bAir || bAlarm || bCarrying || Now < HitUntil) DepositUntil = 0;
	if (bSampled && Rat.GetHealth() < PreviousHealth) HitUntil = Now + .4;
	if (bAirborne && !bAir && !Rat.IsBubbleWrapped()) LandUntil = Now + .31;
	if (bHasFood && !bFood) ChewUntil = Now + 1.05;
	if (bAlarm && !bFleeing) AlarmUntil = Now + .44;
	if (bSampled && FMath::Abs(FMath::FindDeltaAngleDegrees(PreviousYaw, Yaw)) > 3.) TurnUntil = Now + .20;
	bFleeing = bAlarm;
	bAirborne = bAir;
	bFood = bHasFood;
	PreviousYaw = Yaw;
	PreviousHealth = Rat.GetHealth();
	bSampled = true;

	FName Next = TEXT("Idle");
	if (Now < HitUntil) Next = TEXT("Hit");
	else if (Rat.IsBubbleWrapped()) Next = TEXT("Float");
	else if (Rat.IsInImpactFlight()) Next = TEXT("Launch");
	else if (bAir) Next = TEXT("Jump");
	else if (Now < LandUntil) Next = TEXT("Land");
	else if (Rat.IsExternalMovementActive() && Speed > 6.) Next = TEXT("Wind");
	else if (bCarrying)
	{
		if (AI && AI->IsEvadingWithTool()) Next = TEXT("EscapeWithTrap");
		else Next = Now < CelebrateUntil ? TEXT("Celebrate") : TEXT("CarryTrap");
	}
	else if (bThief && Rat.IsDismantlingTool()) Next = TEXT("StealTrap");
	else if (bThief && AI && AI->GetFoodBehaviorState() == ERatFoodBehaviorState::ApproachingTool) Next = TEXT("ApproachTrap");
	else if (Now < DepositUntil) Next = TEXT("HideTrap");
	else if (bNotice) Next = TEXT("Notice");
	else if (bThief && bAlarm && Now < AlarmUntil - .11) Next = TEXT("Suspicious");
	else if (bAlarm && Now < AlarmUntil) Next = TEXT("Flee");
	else if (Now < TurnUntil && Speed < 160.) Next = TEXT("Turn");
	else if (bAlarm && Speed > 6.) Next = TEXT("Sprint");
	else if (bHasFood && Now < ChewUntil) Next = TEXT("Eat");
	else if (bThief && Speed > 6. && !bHasFood) Next = TEXT("Sneak");
	else if (Speed > 6.) Next = Speed < 95. ? TEXT("Walk") : TEXT("Run");
	else if (bAlarm || (Motion == TEXT("Idle") && Now-StartedAt > 2.4)
		|| (Motion == TEXT("LookAround") && Now-StartedAt < 1.72)) Next = TEXT("LookAround");
	const bool bCanLook = !bAir && !Rat.IsBubbleWrapped() && !Rat.IsExternalMovementActive()
		&& Now >= HitUntil && Now >= LandUntil && Rat.GetHealth() > 0;
	APawn* VisiblePlayer = bCanLook && AI ? AI->GetVisibleThreat() : nullptr;
	if (LookTarget != VisiblePlayer)
	{
		LookTarget = VisiblePlayer;
		NoticedAt = VisiblePlayer ? Now : 0.;
	}
	if (Next != Motion)
	{
		Motion = Next;
		StartedAt = Now;
		if (bThief) GetOwner()->ForceNetUpdate();
	}
}

void UMouseRatVisual::UpdateLids(double Clock)
{
	// Two shapes trace the convex cornea without shrinking the eye or its highlights.
	// Close briskly, hold contact briefly and open more slowly.
	const float Age = float(FMath::Max(0., Clock - StartedAt));
	float Closure = 0.f;
	if (Motion == TEXT("Notice") || Motion == TEXT("Idle") || Motion == TEXT("LookAround"))
	{
		const float T = Age - (Motion == TEXT("Notice") ? .185f : Motion == TEXT("Idle") ? 1.43f : .88f);
		Closure = FMath::SmoothStep(0.f, .068f, T) * (1.f - FMath::SmoothStep(.106f, .245f, T));
	}
	if (Closure == LidClosure) return;
	LidClosure = Closure;
	SetMorphTarget(TEXT("LidHalf"), 1.f - FMath::Abs(2.f * Closure - 1.f));
	SetMorphTarget(TEXT("LidShut"), FMath::Max(0.f, 2.f * Closure - 1.f));
}

void UMouseRatVisual::UpdateAttention(float Delta)
{
	const auto* State = GetWorld()->GetGameState();
	const double Clock = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	UpdateLids(Clock);
	// Mesh +Y points at the nose, X runs across the eyes. Work from the replicated
	// pawn, never the local camera or player index, including on a listen host.
	const bool bTracking = IsValid(LookTarget) && !LookTarget->IsActorBeingDestroyed();
	if (!bTracking && Attention.Weight == 0.f) return;
	// During a flight, the authored silhouette must fit the shell immediately.
	if (Motion == TEXT("Float") || Motion == TEXT("Launch") || Motion == TEXT("Hit") ||
		Motion == TEXT("Wind") || Motion == TEXT("Land") || Motion == TEXT("Jump"))
	{
		Attention = {};
		SetCustomPrimitiveDataVector2(0, FVector2D::ZeroVector);
		return;
	}
	const float Age = float(FMath::Max(0., Clock - NoticedAt));
	const bool bRunning = Motion == TEXT("Flee") || Motion == TEXT("Sprint");
	float Side = 0.f;
	float Up = 0.f;
	float Weight = 0.f;
	if (bTracking)
	{
		const FVector Target = FMath::Lerp(LookTarget->GetActorLocation(), LookTarget->GetPawnViewLocation(), .68);
		const FVector Offset = GetComponentTransform().InverseTransformVectorNoScale(Target - GetOwner()->GetActorLocation());
		Side = float(FMath::RadiansToDegrees(FMath::Atan2(Offset.X, Offset.Y)));
		Up = float(FMath::RadiansToDegrees(FMath::Atan2(Offset.Z, Offset.Size2D())));
		// Ease out before the discontinuity at +/-180. Never twist backwards on escape.
		Weight = 1.f - FMath::SmoothStep(116.f, 166.f, FMath::Abs(Side));
	}
	const float Snap = 1.f - FMath::Exp(-Delta * 34.f);
	const float Follow = 1.f - FMath::Exp(-Delta * (bTracking ? 14.f : 10.f));
	const float Lead = FMath::SmoothStep(.025f, .16f, Age);
	const float Startle = bTracking ? FMath::Exp(-Age * 4.5f) : 0.f;
	const float Limit = bRunning ? 37.f : 49.f;
	const float WantYaw = FMath::Clamp(Side * .81f, -Limit, Limit);
	const bool bNotice = Motion == TEXT("Notice");
	const float WantPitch = FMath::Clamp(Up * (bNotice ? .94f : .75f), -12.f, bNotice ? 43.f : bRunning ? 14.f : 22.f);
	FMouseRatAttention& A = Attention;
	A.Weight = FMath::Lerp(A.Weight, Weight, Follow);
	A.Yaw = FMath::Lerp(A.Yaw, WantYaw * Weight * Lead, Follow);
	const float Flinch = bNotice ? 4.f * LidClosure : 0.f;
	A.Pitch = FMath::Lerp(A.Pitch, (WantPitch + 5.f * Startle - Flinch) * Weight * Lead, Follow);

	// Look first, then let the skull catch up. The iris stays inside the eyelid.
	const FVector2D Previous = A.Iris;
	const FVector2D Goal(FMath::Clamp((Side - .66f * A.Yaw) / 47.f, -1.f, 1.f),
		FMath::Clamp((Up - .72f * A.Pitch) / 33.f, -.66f, 1.f));
	A.Iris += (Goal * Weight - A.Iris) * Snap;
	const float Beat = FMath::Sin(7.3f * Age);
	const float Twitch = FMath::Pow(FMath::Max(0.f, FMath::Sin(Age * 5.3f)), 8.f);
	A.Ears = A.Weight * (Startle * 18.f * FMath::Sin(Age * 29.f) + 3.f * Beat);
	A.EarsOffset = A.Weight * (Twitch * 6.f + 2.f * FMath::Sin(Age * 11.f)) + A.Yaw * .11f;
	A.Sniff = A.Weight * (4.f + 6.f * Startle + 2.f * Beat) * FMath::Sin(Age * 31.f);
	if (A.Weight < .001f && Weight == 0.f) A = {};
	if (!A.Iris.Equals(Previous, .00001) || (!Previous.IsZero() && A.Iris.IsZero()))
	{
		// M_RatVelvet eye UV offsets, reserved on this visual component only.
		SetCustomPrimitiveDataVector2(0, FVector2D(-.098 * A.Iris.X, .068 * A.Iris.Y));
	}
}

namespace
{
struct FRatPose final : FAnimInstanceProxy
{
	using FAnimInstanceProxy::FAnimInstanceProxy;

	UAnimSequence* Clip = nullptr;
	UAnimSequence* Previous = nullptr;
	UAnimSequence* Travel = nullptr;
	double TravelTime = 0;
	double Time = 0, PriorTime = 0;
	float Fade = 1, Width = 1, Drop = 0, Step = 1;
	FMouseRatAttention Attention;
	FTransform PoseCorrection = FTransform::Identity;
	FVector Recoil = FVector::ZeroVector;

	virtual void PreUpdate(UAnimInstance* Instance, float Delta) override
	{
		FAnimInstanceProxy::PreUpdate(Instance, Delta);
		const auto* Visual = Cast<UMouseRatVisual>(GetSkelMeshComponent());
		if (!Visual || !Visual->Profile) return;
		Attention = Visual->GetAttention();
		const auto& Profile = *Visual->Profile;
		const FName Key = Visual->Motion.IsNone() ? FName(TEXT("Idle")) : Visual->Motion;
		// Notice reuses the planted four-paw pose. Its own replicated start
		// time drives the blink even when the preceding action was Idle.
		auto* Next = Profile.Motions.FindRef(Key == TEXT("Notice") ? FName(TEXT("Idle")) : Key).Get();
		if (!Next) Next = Profile.Motions.FindRef(TEXT("Idle"));
		if (Clip != Next)
		{
			Previous = Clip;
			PriorTime = Time;
			Time = Fade = 0;
			Clip = Next;
		}
		if (!Clip || Clip->GetPlayLength() <= 0) return;

		// The sphere can settle upside down. Level the dozing pose around its centre
		// without rotating the simulated root or replicating a changing relative transform.
		PoseCorrection = FTransform::Identity;
		if (const auto* Rat = Cast<AMouseRatCharacter>(Visual->GetOwner()))
		{
			const double Radius = Rat->GetCapsuleComponent()->GetScaledCapsuleRadius();
			const double Beyond = Profile.BodyReachCm * Visual->GetComponentScale().GetAbsMax() - Radius;
			const FVector Goal = Visual->SurfaceNormal * FMath::Max(0., Beyond);
			Recoil = FMath::VInterpTo(Recoil, Goal, Delta, Goal.IsZero() ? 14.f : 32.f);
			PoseCorrection.SetTranslation(Visual->GetComponentTransform().InverseTransformVector(Recoil));
		}
		if (Key == TEXT("Rest") && Visual->GetAttachParent())
		{
			const FTransform& Frame = Visual->GetComponentTransform();
			const FVector Up = Frame.InverseTransformVectorNoScale(FVector::UpVector);
			const double Radius = 50 * Visual->GetAttachParent()->GetComponentScale().Z;
			PoseCorrection.SetRotation(FQuat::FindBetweenNormals(FVector::UpVector, Up));
			PoseCorrection.SetTranslation(Frame.InverseTransformVector(-Radius * FVector::UpVector));
		}
		Width = Profile.TrunkWidth;
		Drop = Profile.ShortenLegsCm;
		Fade = FMath::Min(1.f, Fade + Delta*12.f);
		const double Length = Clip->GetPlayLength();
		// Taking food does not stop path following. Keep the paws striding under the chewing pose.
		const double Speed = Visual->GetOwner()->GetVelocity().Size2D();
		FName Gait = Key;
		if (Speed > 6.)
		{
			if (Key == TEXT("Celebrate")) Gait = TEXT("CarryTrap");
			else if (Key == TEXT("Suspicious")) Gait = TEXT("Flee");
			else if (Key == TEXT("Eat") || Key == TEXT("HideTrap")) Gait = Speed < 95. ? TEXT("Walk") : TEXT("Run");
		}
		Travel = Gait != Key ? Profile.Motions.FindRef(Gait).Get() : nullptr;
		const float Stride = Profile.StrideCm.FindRef(Gait);
		Step = Stride > 0 ? Profile.StepLength : 1.f;
		if (Stride > 0)
		{
			const double Distance = Speed * Delta;
			const double Cycle = Stride * Step * Visual->GetComponentScale().GetAbsMax();
			const double Cycles = Distance / FMath::Max(1., Cycle);
			if (Travel && Travel->GetPlayLength() > 0)
			{
				const double Duration = Travel->GetPlayLength();
				TravelTime = FMath::Fmod(TravelTime + Cycles * Duration, Duration);
			}
			else Time += Length * Cycles;
		}
		if (Stride <= 0 || Travel)
		{
			const auto* State = Visual->GetWorld()->GetGameState();
			Time = State ? FMath::Max(0., State->GetServerWorldTimeSeconds()-Visual->StartedAt) : Time + Delta;
		}
		const bool bOnce = Key == TEXT("Land") || Key == TEXT("Hit") || Key == TEXT("Jump") ||
			Key == TEXT("StealTrap") || Key == TEXT("HideTrap") || Key == TEXT("Celebrate") || Key == TEXT("Suspicious");
		Time = bOnce ? FMath::Min(Time, Length) : FMath::Fmod(Time, Length);
	}

	// Reposition joints in component space. Do not scale the head, paws or tail with the torso.
	void Fit(FCompactPose& Pose) const
	{
		if (Width == 1 && Drop == 0 && Step == 1) return;
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		TArray<FTransform, TInlineAllocator<48>> Original, Adapted;
		for (auto Bone : Pose.ForEachBoneIndex())
		{
			const auto Parent = Pose.GetParentBoneIndex(Bone);
			const FTransform World = Parent.IsValid() ? Pose[Bone]*Original[Parent.GetInt()] : Pose[Bone];
			Original.Add(World);
			FTransform Adjusted = World;
			if (Parent.IsValid())
			{
				const FName Key = Bones.GetReferenceSkeleton().GetBoneName(Bones.MakeMeshPoseIndex(Bone).GetInt());
				const FString Label = Key.ToString();
				const bool bPaw = Label.StartsWith(TEXT("paw_"));
				const bool bKnee = Label.StartsWith(TEXT("lower_"));
				const bool bLeg = bPaw || bKnee || Label.StartsWith(TEXT("upper_"));
				FVector Location = World.GetLocation();
				Location.Z -= bPaw ? 0 : bKnee ? Drop*.5f : Drop;
				if (Key == TEXT("pelvis") || Label.StartsWith(TEXT("spine_")))
				{
					Adjusted.SetScale3D(World.GetScale3D() * FVector(Width,1,1));
				}
				if (bLeg)
				{
					Location.X *= FMath::Lerp(1.f, Width, .65f);
					if (bPaw)
					{
						FTransform Ref = Bones.GetRefPoseTransform(Bone);
						for (auto P = Parent; P.IsValid(); P = Pose.GetParentBoneIndex(P))
						{
							Ref *= Bones.GetRefPoseTransform(P);
						}
						Location.Y = FMath::Lerp(Ref.GetTranslation().Y, Location.Y, double(Step));
					}
				}
				Adjusted.SetTranslation(Location);
				Pose[Bone] = Adjusted.GetRelativeTransform(Adapted[Parent.GetInt()]);
			}
			Adapted.Add(Adjusted);
		}
	}

	// Rotate in mesh space after the gait and body fit. Local rotations keep the
	// jaw, eyelids and fur attached to the head without moving the capsule or root.
	void Look(FCompactPose& Pose) const
	{
		if (Attention.Weight <= 0.f) return;
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		auto Index = [&Bones](FName Name)
		{
			const int32 Raw = Bones.GetPoseBoneIndexForBoneName(Name);
			return Raw == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) :
				Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Raw));
		};
		auto Rotation = [&](FCompactPoseBoneIndex Bone, bool bRef)
		{
			FQuat Q = FQuat::Identity;
			for (; Bone.IsValid(); Bone = Pose.GetParentBoneIndex(Bone))
				Q = (bRef ? Bones.GetRefPoseTransform(Bone) : Pose[Bone]).GetRotation() * Q;
			return Q;
		};
		const auto Head = Index(TEXT("head"));
		if (!Head.IsValid()) return;
		const FQuat Parent = Rotation(Pose.GetParentBoneIndex(Head), false);
		const FQuat Skull = Parent * Pose[Head].GetRotation();
		const FQuat AxisInHead = Rotation(Head, true).Inverse();
		const FVector Nose = (Skull * AxisInHead).RotateVector(FVector::RightVector);
		const double Yaw = FMath::Atan2(Nose.X, Nose.Y);
		const double Pitch = FMath::Atan2(Nose.Z, Nose.Size2D());
		const double Aim = FMath::DegreesToRadians(double(Attention.Yaw));
		const FQuat Pan(FVector::UpVector, .89 * Attention.Weight * Yaw - Aim);
		const FQuat Tilt(FVector(FMath::Cos(Aim), -FMath::Sin(Aim), 0),
			FMath::DegreesToRadians(double(Attention.Pitch)) - .7 * Attention.Weight * Pitch);
		const FQuat NewHead = (Tilt * Pan * Skull).GetNormalized();
		Pose[Head].SetRotation((Parent.Inverse() * NewHead).GetNormalized());
		auto Flick = [&](FName Name, const FVector& Axis, float Degrees)
		{
			const auto Bone = Index(Name);
			if (!Bone.IsValid() || Pose.GetParentBoneIndex(Bone) != Head) return;
			const FQuat Add(AxisInHead.RotateVector(Axis), FMath::DegreesToRadians(double(Degrees)));
			Pose[Bone].SetRotation((Add * Pose[Bone].GetRotation()).GetNormalized());
		};
		Flick(TEXT("ear_l"), FVector::ForwardVector, Attention.Ears + Attention.EarsOffset);
		Flick(TEXT("ear_r"), FVector::ForwardVector, Attention.Ears - Attention.EarsOffset);
		Flick(TEXT("whisker_l"), FVector::RightVector, Attention.Sniff);
		Flick(TEXT("whisker_r"), FVector::RightVector, -.87f * Attention.Sniff);
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		Output.ResetToRefPose();
		if (Clip)
		{
			FAnimationPoseData Data(Output);
			Clip->GetAnimationPose(Data, FAnimExtractContext(Time));
			if (Travel)
			{
				const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
				const auto Neck = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(TEXT("neck"))));
				if (Neck.IsValid())
				{
					FPoseContext Moving(Output);
					FAnimationPoseData Gait(Moving);
					Travel->GetAnimationPose(Gait, FAnimExtractContext(TravelTime));
					for (auto Bone : Output.Pose.ForEachBoneIndex())
					{
						if (Bone != Neck && !Bones.BoneIsChildOf(Bone, Neck)) Output.Pose[Bone] = Moving.Pose[Bone];
					}
				}
			}
			if (Previous && Fade < 1)
			{
				FPoseContext Old(Output);
				FAnimationPoseData Prior(Old);
				Previous->GetAnimationPose(Prior, FAnimExtractContext(PriorTime));
				for (auto Bone : Output.Pose.ForEachBoneIndex())
				{
					Output.Pose[Bone].BlendWith(Old.Pose[Bone], 1-Fade);
				}
			}
			Fit(Output.Pose);
			Look(Output.Pose);
			auto& Root = Output.Pose[FCompactPoseBoneIndex(0)];
			Root = Root * PoseCorrection;
		}
		return true;
	}
};
}

FAnimInstanceProxy* UMouseRatAnim::CreateAnimInstanceProxy()
{
	return new FRatPose(this);
}

void UMouseRatAnim::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy)
{
	delete Proxy;
}
