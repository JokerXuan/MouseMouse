#include "Player/MouseCrewAnim.h"

#include "Animation/AnimationPoseData.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Items/Tools/MouseBubbleGun.h"
#include "Items/Tools/MouseRatBlowerActor.h"
#include "MouseMouseCharacter.h"
#include "Player/MouseAppearance.h"

namespace
{
struct FCrewPose final : FAnimInstanceProxy
{
	using FAnimInstanceProxy::FAnimInstanceProxy;

	// Strong asset references live on the component's wardrobe. Only PreUpdate reads actors.
	UAnimSequence* Clip = nullptr;
	UAnimSequence* LastClip = nullptr;
	double Time = 0, LastTime = 0;
	float Fade = 1, Grasp = 0, PreviousYaw = 0, Landing = 0, Turning = 0;
	bool bAir = false, bStarted = false;
	FVector Targets[2] = {};

	virtual void PreUpdate(UAnimInstance* Instance, float Dt) override
	{
		FAnimInstanceProxy::PreUpdate(Instance, Dt);
		auto* Crew = Cast<UMouseCrewMesh>(GetSkelMeshComponent());
		if (!Crew || !Crew->Wardrobe)
		{
			return;
		}
		const auto* Pawn = Cast<AMouseMouseCharacter>(Crew->GetOwner());
		FName Motion = TEXT("Idle");
		float Rate = 1;
		if (Pawn)
		{
			const FVector Velocity = Pawn->GetVelocity();
			const float Speed = Velocity.Size2D();
			const float Yaw = Pawn->GetActorRotation().Yaw;
			const bool bFalling = Pawn->GetCharacterMovement()->IsFalling();
			Landing = bAir && !bFalling ? .24f : Landing - Dt;
			Turning = bStarted && FMath::Abs(FMath::FindDeltaAngleDegrees(PreviousYaw, Yaw)) > 1.f ? .22f : Turning - Dt;
			bStarted = true;
			bAir = bFalling;
			PreviousYaw = Yaw;
			if (bFalling)
			{
				Motion = Velocity.Z > 0 ? TEXT("Jump") : TEXT("Fall");
			}
			else if (Landing > 0)
			{
				Motion = TEXT("Land");
			}
			else if (Speed > 5)
			{
				Motion = Speed > 320 ? TEXT("Run") : TEXT("Walk");
				Rate = FMath::Clamp(Speed / (Speed > 320 ? 480.f : 175.f), .55f, 1.5f);
			}
			else if (Turning > 0)
			{
				Motion = TEXT("Turn");
			}
			const AActor* Item = Pawn->GetHeldActor();
			const bool bHolding = IsValid(Item) && Item->GetAttachParentActor() == Pawn;
			Crew->ShowGrip(bHolding && Pawn->IsLocallyControlled());
			Grasp = FMath::FInterpConstantTo(Grasp, bHolding ? 1.f : 0.f, Dt, 8.f);
			if (bHolding)
			{
				// Contact points in unscaled prop space; scale is already baked into the tool dimensions.
				FVector Left(-4,-15,-2), Right(-4,15,-2);
				if (Item->IsA<AMouseBubbleGun>())
				{
					Left = FVector(0,-17,-1);
					Right = FVector(-13,17,-3);
				}
				else if (Item->IsA<AMouseRatBlowerActor>())
				{
					Left = FVector(3,-17,-1);
					Right = FVector(-8,10,18);
				}
				else if (const auto* Primitive = Cast<UPrimitiveComponent>(Item->GetRootComponent()))
				{
					const FVector Size = Primitive->CalcBounds(FTransform(FQuat::Identity, FVector::ZeroVector, Item->GetActorScale3D())).BoxExtent;
					Left.Y = -FMath::Clamp(Size.Y + 4., 8., 38.);
					Right.Y = -Left.Y;
				}
				for (int32 Hand = 0; Hand < 2; ++Hand)
				{
					Targets[Hand] = Crew->GetComponentTransform().InverseTransformPosition(
						Item->GetActorTransform().TransformPositionNoScale(Hand ? Right : Left));
				}
			}
		}

		UAnimSequence* Next = Crew->Wardrobe->Motions.FindRef(Motion);
		if (Clip != Next)
		{
			LastClip = Clip;
			LastTime = Time;
			Clip = Next;
			Time = 0;
			Fade = 0;
			Crew->CurrentMotion = Motion;
		}
		Fade = FMath::Min(1.f, Fade + Dt * 9.f);
		if (Clip && Clip->GetPlayLength() > 0)
		{
			const double Length = Clip->GetPlayLength();
			Time += Dt * Rate;
			// Join-in-progress players should breathe in phase with existing clients.
			if (Pawn && Motion == TEXT("Idle") && Pawn->GetWorld()->GetGameState())
			{
				Time = FMath::Max(0., Pawn->GetWorld()->GetGameState()->GetServerWorldTimeSeconds());
			}
			Time = Motion == TEXT("Jump") || Motion == TEXT("Land") ? FMath::Min(Time, Length) : FMath::Fmod(Time, Length);
		}
	}

	// A two-segment cartoon reach. Move the elbow and wrist origins as well as rotating
	// the links, so the sleeve and glove retain their shape even beyond anatomical reach.
	void Reach(FCompactPose& Pose, int32 Side) const
	{
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		const FName HandName = Side ? TEXT("hand_r") : TEXT("hand_l");
		const auto Hand = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(HandName)));
		if (!Hand.IsValid())
		{
			return;
		}
		const auto Lower = Pose.GetParentBoneIndex(Hand);
		const auto Upper = Pose.GetParentBoneIndex(Lower);
		FTransform Parent = FTransform::Identity;
		for (auto Bone = Pose.GetParentBoneIndex(Upper); Bone.IsValid(); Bone = Pose.GetParentBoneIndex(Bone))
		{
			Parent = Parent * Pose[Bone];
		}
		const FTransform Shoulder = Pose[Upper] * Parent;
		const FTransform Elbow = Pose[Lower] * Shoulder;
		const FTransform Wrist = Pose[Hand] * Elbow;
		const FVector A = Shoulder.GetLocation();
		const FVector End = Targets[Side];
		const FVector Direction = (End - A).GetSafeNormal();
		const FVector C = End - Direction * 8;
		const FVector B = (A + C) * .5 + FVector(Side ? -7 : 7, 0, -12);
		auto Aim = [](FTransform Initial, FVector Old, FVector From, FVector To)
		{
			Initial.SetRotation(FQuat::FindBetweenNormals(Old.GetSafeNormal(), (To-From).GetSafeNormal()) * Initial.GetRotation());
			Initial.SetTranslation(From);
			return Initial;
		};
		const FTransform U = Aim(Shoulder, Elbow.GetLocation()-A, A, B);
		const FTransform L = Aim(Elbow, Wrist.GetLocation()-Elbow.GetLocation(), B, C);
		const FTransform H = Aim(Wrist, Wrist.GetLocation()-Elbow.GetLocation(), C, End);
		Pose[Upper].BlendWith(U.GetRelativeTransform(Parent), Grasp);
		Pose[Lower].BlendWith(L.GetRelativeTransform(U), Grasp);
		Pose[Hand].BlendWith(H.GetRelativeTransform(L), Grasp);
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		Output.ResetToRefPose();
		if (Clip)
		{
			FAnimationPoseData Current(Output);
			Clip->GetAnimationPose(Current, FAnimExtractContext(Time));
			if (Fade < 1 && LastClip)
			{
				FPoseContext Previous(Output);
				FAnimationPoseData Prior(Previous);
				LastClip->GetAnimationPose(Prior, FAnimExtractContext(LastTime));
				for (auto Bone : Output.Pose.ForEachBoneIndex())
				{
					Output.Pose[Bone].BlendWith(Previous.Pose[Bone], 1-Fade);
				}
			}
			if (Grasp > 0)
			{
				Reach(Output.Pose, 0);
				Reach(Output.Pose, 1);
			}
		}
		return true;
	}
};
}

FAnimInstanceProxy* UMouseCrewAnim::CreateAnimInstanceProxy()
{
	return new FCrewPose(this);
}

void UMouseCrewAnim::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy)
{
	delete Proxy;
}
