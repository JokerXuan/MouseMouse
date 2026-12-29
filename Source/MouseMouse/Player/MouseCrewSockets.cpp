#if WITH_EDITOR
#include "Player/MouseAppearance.h"
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "HAL/IConsoleManager.h"

namespace
{
// Explicit authoring step after FBX import. The operator saves the skeleton separately.
void FitCrewSockets()
{
	auto* Body = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/MouseGame/Characters/Player/Meshes/SK_Body.SK_Body"));
	if (!Body || !Body->GetSkeleton())
	{
		return;
	}
	USkeleton* Skeleton = Body->GetSkeleton();
	const FReferenceSkeleton& Ref = Body->GetRefSkeleton();
	Skeleton->Modify();
	auto Fit = [&](FName Name, FName Bone, FVector Center)
	{
		FTransform Bind;
		int32 Index = Ref.FindBoneIndex(Bone);
		if (!ensure(Index != INDEX_NONE))
		{
			return;
		}
		for (; Index != INDEX_NONE; Index = Ref.GetParentIndex(Index))
		{
			Bind *= Ref.GetRefBonePose()[Index];
		}
		auto* Socket = Skeleton->FindSocket(Name);
		if (!Socket)
		{
			Socket = NewObject<USkeletalMeshSocket>(Skeleton, NAME_None, RF_Transactional);
			Socket->SocketName = Name;
			Skeleton->Sockets.Add(Socket);
		}
		Socket->Modify();
		Socket->BoneName = Bone;
		const FTransform Local = FTransform(Center).GetRelativeTransform(Bind);
		Socket->RelativeLocation = Local.GetLocation();
		Socket->RelativeRotation = Local.Rotator();
		Socket->RelativeScale = Local.GetScale3D();
		UE_LOG(LogTemp, Display, TEXT("CrewSocket %s bone %s rest %s target %s"), *Name.ToString(), *Bone.ToString(),
			*Bind.GetLocation().ToString(), *Center.ToString());
	};
	Fit("HeadSocket","head",{0,0,155});
	Fit("HatSocket","head",{0,0,185});
	Fit("HairSocket","head",{0,0,185});
	Fit("GlassesSocket","head",{0,29,148});
	Fit("EarAccessorySocket","head",{0,0,150});
	Fit("BackpackSocket","spine",{0,-20,105});
	Fit("ChestAccessorySocket","spine",{0,19,104});
	Fit("WaistAccessorySocket","pelvis",{0,23,85});
	Fit("LeftHandSocket","hand_l",{31,4,61});
	Fit("RightHandSocket","hand_r",{-31,4,61});
	Skeleton->MarkPackageDirty();
}
FAutoConsoleCommand FitCommand(TEXT("MouseMouse.FitCrewSockets"), TEXT("Calibrate the D skeleton in memory after importing SK_Body."),
	FConsoleCommandDelegate::CreateStatic(&FitCrewSockets));
}
#endif
