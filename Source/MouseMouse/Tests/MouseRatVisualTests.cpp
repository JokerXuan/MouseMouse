#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/MouseRoundTestWorld.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Items/Tools/MousePackedPropShell.h"
#include "Rat/MouseRatVisual.h"
#include "Rat/MouseRatAIController.h"
#include "GameFramework/PlayerController.h"

namespace MouseRatVisualTests
{
UMouseRatVisualProfile* FitProfile(const FString& Key)
{
	const FString Path = TEXT("/Game/MouseGame/Characters/Rats/Normal/Data/DA_Rat_") + Key;
	return LoadObject<UMouseRatVisualProfile>(nullptr, *(Path + TEXT(".") + FPackageName::GetShortName(Path)));
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRatRigTest, "MouseMouse.P3A841.RigAndActions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRatRigTest::RunTest(const FString& Parameters)
{
	auto* Definition = LoadObject<URatDefinition>(nullptr, TEXT("/Game/MouseGame/Data/Rats/DA_Rat_Normal.DA_Rat_Normal"));
	if (!TestNotNull(TEXT("Normal species"), Definition) || !TestNotNull(TEXT("Visual profile"), Definition->VisualProfile.Get())) return false;
	const auto* Profile = Definition->VisualProfile.Get();
	TestTrue(TEXT("Species still uses normal profile"), MouseRatVisualTests::FitProfile(TEXT("Normal_Visual")) == Profile);
	if (!TestNotNull(TEXT("Skeletal mesh"), Profile->Mesh.Get())) return false;
	TestEqual(TEXT("One shared material slot"), Profile->Mesh->GetMaterials().Num(), 1);
	TestTrue(TEXT("Two lid shapes follow the curved eye"),
		Profile->Mesh->FindMorphTarget(TEXT("LidHalf")) && Profile->Mesh->FindMorphTarget(TEXT("LidShut")));
	TestTrue(TEXT("Blueprint uses native rat proxy"), Profile->AnimClass && Profile->AnimClass->IsChildOf(UMouseRatAnim::StaticClass()));
	const auto& Rig = Profile->Mesh->GetRefSkeleton();
	for (const TCHAR* Bone : {TEXT("root"), TEXT("pelvis"), TEXT("spine_01"), TEXT("neck"), TEXT("head"), TEXT("jaw"),
		TEXT("ear_l"), TEXT("ear_r"), TEXT("eye_l"), TEXT("eye_r"), TEXT("paw_fore_l"), TEXT("paw_fore_r"),
		TEXT("paw_hind_l"), TEXT("paw_hind_r"), TEXT("tail_01"), TEXT("tail_09")})
	{
		TestTrue(Bone, Rig.FindBoneIndex(Bone) != INDEX_NONE);
	}
	for (const TCHAR* Action : {TEXT("Idle"), TEXT("Walk"), TEXT("Run"), TEXT("Sprint"), TEXT("Turn"), TEXT("Eat"),
		TEXT("LookAround"), TEXT("Flee"), TEXT("Jump"), TEXT("Land"), TEXT("Hit"), TEXT("Launch"), TEXT("Float"), TEXT("Wind"), TEXT("Rest")})
	{
		const auto* Clip = Profile->Motions.FindRef(Action).Get();
		TestTrue(Action, Clip && Clip->GetSkeleton() == Profile->Mesh->GetSkeleton() && Clip->GetPlayLength() > 0 && !Clip->HasRootMotion());
	}
	for (const TCHAR* Gait : {TEXT("Walk"), TEXT("Run"), TEXT("Sprint"), TEXT("Flee")})
	{
		TestTrue(Gait, Profile->StrideCm.FindRef(Gait) > 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRatFitTest, "MouseMouse.P3A841.FitBubbleAndCapture",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRatFitTest::RunTest(const FString& Parameters)
{
	MouseRoundObjectiveTests::FFixture F;
	if (!F.Initialize(*this)) return false;
	MouseRoundObjectiveTests::AddBubbleTestSurface(*F.World, FVector(0,0,-20), FVector(4000,1000,20));
	for (const TCHAR* Key : {TEXT("Normal_Visual"), TEXT("Fit_Wide"), TEXT("Fit_Small")})
	{
		auto* Profile = MouseRatVisualTests::FitProfile(Key);
		if (!TestNotNull(Key, Profile)) return false;
		F.Definition->VisualProfile = Profile;
		auto* Rat = F.SpawnRat();
		if (!TestNotNull(TEXT("Test rat"), Rat)) return false;
		auto* V = Rat->FindComponentByClass<UMouseRatVisual>();
		if (!TestNotNull(TEXT("Visual"), V)) return false;
		const auto* Default = GetDefault<AMouseRatCharacter>();
		TestTrue(TEXT("Visual only"), V->Profile == Profile && V->GetSkeletalMeshAsset() == Profile->Mesh
			&& V->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !V->CanEverAffectNavigation() && !V->GetGenerateOverlapEvents());
		TestEqual(TEXT("Capsule unchanged"), Rat->GetCapsuleComponent()->GetUnscaledCapsuleRadius(), Default->GetCapsuleComponent()->GetUnscaledCapsuleRadius());
		TestEqual(TEXT("Height unchanged"), Rat->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(), Default->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight());
		TestEqual(TEXT("Walk speed unchanged"), Rat->GetCharacterMovement()->MaxWalkSpeed, Default->GetCharacterMovement()->MaxWalkSpeed);
		MouseRoundObjectiveTests::PlaceBubbleTestRat(*Rat, Rat->GetActorLocation() * FVector(1,1,0));
		for (int32 Frame = 0; Frame < 25; ++Frame) F.TestWorld.TickTestWorld(.02f);
		for (int32 Frame = 0; Frame < 10; ++Frame)
		{
			Rat->AddMovementInput(FVector::ForwardVector, .2f, true);
			F.TestWorld.TickTestWorld(.02f);
		}
		AddInfo(FString::Printf(TEXT("%s speed %.1f cm/s, action %s"), Key, Rat->GetVelocity().Size2D(), *V->Motion.ToString()));
		TestTrue(TEXT("Slow movement selects Walk"), Rat->GetVelocity().Size2D() > 0 && V->Motion == TEXT("Walk"));
		if (!TestTrue(TEXT("Wrap original rat"), Rat->TryWrapInBubble())) return false;
		F.TestWorld.TickTestWorld(.04f);
		const auto* Shell = AMousePackedPropShell::FindForActor(*Rat);
		TestTrue(TEXT("Bubble pose and payload"), Shell && Shell->GetPayload() == Rat && V->Motion == TEXT("Float"));
		TestFalse(TEXT("Wrapping cannot waive the HP gate"), Rat->TryCapture());
		AMouseCapturedRatActor* Body = nullptr;
		auto* Card = F.Capture(*this, FRatCaptureContext(), &Body);
		if (!Card || !Body) return false;
		const auto* Rest = Body->FindComponentByClass<UMouseRatVisual>();
		TestTrue(TEXT("Captured body keeps the profile"), Rest && Rest->Profile == Profile && Rest->Motion == TEXT("Rest")
			&& Rest->GetSkeletalMeshAsset() == Profile->Mesh && Rest->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
		TestTrue(TEXT("Provenance unchanged"), Card->GetCardInstance().InstanceId == Body->GetBodyData().SourceCardInstanceId);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRatAttentionTest, "MouseMouse.P3A841.VisiblePlayerAttention",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRatAttentionTest::RunTest(const FString& Parameters)
{
	using namespace MouseRoundObjectiveTests;
	FFixture F;
	if (!F.Initialize(*this)) return false;
	F.Definition->VisualProfile = MouseRatVisualTests::FitProfile(TEXT("Normal_Visual"));
	AddBubbleTestSurface(*F.World, FVector(0,0,-20), FVector(2000,2000,20));
	auto* Rat = F.SpawnRat();
	auto* Controller = F.World->SpawnActor<AMouseRatAIController>();
	if (!Rat || !Controller) return false;
	PlaceBubbleTestRat(*Rat, FVector::ZeroVector);
	Controller->Possess(Rat);
	auto* Visual = Rat->FindComponentByClass<UMouseRatVisual>();
	if (!TestNotNull(TEXT("Normal visual"), Visual)) return false;
	auto SpawnViewer = [&](FVector Location)
	{
		auto* Player = F.SpawnPlayer();
		Player->SetActorLocation(Location);
		F.World->SpawnActor<APlayerController>()->Possess(Player);
		return Player;
	};
	auto Advance = [&](int32 Frames)
	{
		for (int32 i=0; i<Frames; ++i) F.TestWorld.TickTestWorld(.025f);
	};
	auto* Wall = AddBubbleTestSurface(*F.World, FVector(120,0,100), FVector(15,45,105));
	auto* Near = SpawnViewer(FVector(250,0,100));
	Advance(18);
	TestNull(TEXT("Solid wall prevents tracking"), Visual->GetLookTarget());
	auto* Far = SpawnViewer(FVector(400,330,100));
	Advance(30);
	TestTrue(TEXT("Only the visible player draws attention"), Visual->GetLookTarget()==Far);
	const auto First = Visual->GetAttention();
	TestTrue(TEXT("Head and iris aim off centre"), FMath::Abs(First.Yaw)>8 && FMath::Abs(First.Iris.X)>.15);
	Far->SetActorLocation(FVector(400,-330,100));
	Advance(16);
	const auto Second = Visual->GetAttention();
	TestTrue(TEXT("Head and iris change sides together"), First.Yaw*Second.Yaw<0 && First.Iris.X*Second.Iris.X<0);
	Wall->Destroy();
	Advance(16);
	TestTrue(TEXT("Switch to nearest visible player"), Visual->GetLookTarget()==Near);
	Near->Destroy();
	Far->SetActorLocation(FVector(1450,0,100));
	Advance(44);
	TestTrue(TEXT("Grace period still controls flight"), Controller->GetFoodBehaviorState()==ERatFoodBehaviorState::Fleeing);
	TestNull(TEXT("Lost sight releases the target before flight ends"), Visual->GetLookTarget());
	TestTrue(TEXT("Eyes and skull return to neutral"), Visual->GetAttention().Weight==0 && Visual->GetAttention().Iris.IsZero());
	Far->SetActorLocation(FVector(450,120,100));
	Advance(15);
	TestTrue(TEXT("Reacquire"), Visual->GetLookTarget()==Far);
	TestTrue(TEXT("Bubble wraps the same mouse"), Rat->TryWrapInBubble());
	Advance(5);
	TestNull(TEXT("Flight poses own the face"), Visual->GetLookTarget());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRatNoticeTest, "MouseMouse.P3A841.NoticeBlinkAndEscape",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRatNoticeTest::RunTest(const FString& Parameters)
{
	using namespace MouseRoundObjectiveTests;
	FFixture F;
	if (!F.Initialize(*this)) return false;
	F.Definition->RatId = TEXT("Rat.Normal");
	F.Definition->VisualProfile = MouseRatVisualTests::FitProfile(TEXT("Normal_Visual"));
	AddBubbleTestSurface(*F.World, FVector(0,0,-20), FVector(2000,2000,20));
	auto* Rat = F.SpawnRat();
	auto* AI = F.World->SpawnActor<AMouseRatAIController>();
	auto* Player = F.SpawnPlayer();
	if (!Rat || !AI || !Player) return false;
	PlaceBubbleTestRat(*Rat, FVector::ZeroVector);
	AI->Possess(Rat);
	auto* V = Rat->FindComponentByClass<UMouseRatVisual>();
	if (!TestNotNull(TEXT("Rat visual"), V)) return false;
	Player->SetActorLocation(FVector(60,310,100));
	F.World->SpawnActor<APlayerController>()->Possess(Player);
	auto Tick = [&] { F.TestWorld.TickTestWorld(.02f); };
	for (int i = 0; i < 25 && V->Motion != TEXT("Notice"); ++i) Tick();
	if (!TestTrue(TEXT("Notice precedes Flee"), AI->IsNoticingPlayer() && V->GetLookTarget() == Player)) return false;
	const double Start = V->StartedAt;
	const FVector Position = Rat->GetActorLocation();
	float Half = 0, Shut = 0;
	for (int i = 0; i < 25; ++i)
	{
		if (i == 5)
		{
			auto* Closer = F.SpawnPlayer();
			if (!TestNotNull(TEXT("Second player"), Closer)) return false;
			Closer->SetActorLocation(FVector(0,170,100));
			F.World->SpawnActor<APlayerController>()->Possess(Closer);
			Player = Closer;
		}
		Tick();
		Half = FMath::Max(Half, V->GetMorphTarget(TEXT("LidHalf")));
		Shut = FMath::Max(Shut, V->GetMorphTarget(TEXT("LidShut")));
	}
	TestTrue(TEXT("Switch attention without restarting the cue"), V->GetLookTarget() == Player && V->StartedAt == Start);
	TestTrue(TEXT("Lids travel and reopen during the pause"), Half > .55f && Shut > .95f &&
		V->GetMorphTarget(TEXT("LidShut")) == 0 && V->GetMorphTarget(TEXT("LidHalf")) == 0);
	TestTrue(TEXT("Body turns without travelling"), FVector::Dist2D(Position, Rat->GetActorLocation()) < 1. &&
		Rat->GetActorForwardVector().Dot((Player->GetActorLocation()-Position).GetSafeNormal2D()) > .9);
	for (int i = 0; i < 24 && V->Motion != TEXT("Flee"); ++i) Tick();
	TestTrue(TEXT("Flee cue starts at release, not at detection"), V->Motion == TEXT("Flee") &&
		V->StartedAt-Start > .69 && V->StartedAt-Start < .81 && !AI->IsNoticingPlayer());
	for (int i = 0; i < 45; ++i) Tick();
	TestFalse(TEXT("Same encounter cannot restart the pause"), AI->IsNoticingPlayer());
	AI->InterruptForExternalMovement();
	for (int i = 0; i < 20 && !AI->IsNoticingPlayer(); ++i) Tick();
	TestTrue(TEXT("New encounter"), AI->IsNoticingPlayer());
	if (!TestTrue(TEXT("Bubble can interrupt the pause"), Rat->TryWrapInBubble())) return false;
	Tick();
	TestTrue(TEXT("Bubble cancels Notice and releases the eyes"), !AI->IsNoticingPlayer() &&
		V->Motion == TEXT("Float") && !V->GetLookTarget() && V->GetMorphTarget(TEXT("LidShut")) == 0);
	return true;
}
#endif
