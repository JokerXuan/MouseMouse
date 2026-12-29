#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"
#include "Player/MouseAppearance.h"
#include "Tests/AutomationCommon.h"

namespace
{
UMouseWardrobe* LoadCrew()
{
	return LoadObject<UMouseWardrobe>(nullptr, TEXT("/Game/MouseGame/Characters/Player/Data/DA_Crew.DA_Crew"));
}
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseWardrobeTest, "MouseMouse.P3A831.Wardrobe",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseWardrobeTest::RunTest(const FString&)
{
	const auto* Book = LoadCrew();
	if (!TestNotNull(TEXT("Cookable wardrobe"), Book) || !TestTrue(TEXT("Three presets"), Book->Presets.Num() >= 3))
	{
		return false;
	}
	TSet<FName> Ids;
	for (const auto& Style : Book->Styles)
	{
		TestFalse(TEXT("Unique style ID"), Ids.Contains(Style.Id));
		Ids.Add(Style.Id);
		TestFalse(*Style.Id.ToString(), Style.Label.IsEmpty());
	}
	for (const auto& Look : Book->Presets)
	{
		TestTrue(TEXT("Accept authored outfit"), Book->Accepts(Look));
	}
	auto Invalid = Book->Presets[0];
	Invalid.Parts.Add(FMouseWear{TEXT("NotInCatalog")});
	TestFalse(TEXT("Unknown ID"), Book->Accepts(Invalid));
	Invalid.Parts.Last().Id = TEXT("Block");
	TestFalse(TEXT("Two heads"), Book->Accepts(Invalid));
	Invalid.Parts.Last().Id = TEXT("Helmet");
	TestTrue(TEXT("Add an accessory"), Book->Accepts(Invalid));
	Invalid.Parts.Add(FMouseWear{TEXT("Quiff")});
	TestFalse(TEXT("Hair through helmet"), Book->Accepts(Invalid));
	Invalid = Book->Presets[0];
	Invalid.Parts.RemoveAt(0);
	TestFalse(TEXT("Missing required slot"), Book->Accepts(Invalid));
	Invalid = Book->Presets[0];
	Invalid.Parts[0].Color.A = 0;
	TestFalse(TEXT("Invalid alpha"), Book->Accepts(Invalid));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseCrewRigTest, "MouseMouse.P3A831.Rig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseCrewRigTest::RunTest(const FString&)
{
	const auto* Book = LoadCrew();
	if (!Book || !Book->Find("Body") || !Book->Find("Body")->Garment)
	{
		AddError(TEXT("Missing body"));
		return false;
	}
	const auto* Body = Book->Find("Body")->Garment.Get();
	const auto* Rig = Body->GetSkeleton();
	if (!TestNotNull(TEXT("Shared skeleton"), Rig))
	{
		return false;
	}
	for (FName Name : TArray<FName>{"HeadSocket","HatSocket","GlassesSocket","HairSocket","EarAccessorySocket",
		"BackpackSocket","ChestAccessorySocket","WaistAccessorySocket","LeftHandSocket","RightHandSocket"})
	{
		TestTrue(*Name.ToString(), Rig->FindSocket(Name) != nullptr);
	}
	for (const auto& Style : Book->Styles)
	{
		if (Style.Detail)
		{
			TestTrue(*Style.Id.ToString(), Rig->FindSocket(Style.Socket) != nullptr);
		}
		if (const auto* Mesh = Style.Garment.Get())
		{
			TestTrue(TEXT("Same skeleton"), Mesh->GetSkeleton() == Rig);
			TestEqual(TEXT("One section material"), Mesh->GetMaterials().Num(), 1);
			TestEqual(TEXT("Same bone count"), Mesh->GetRefSkeleton().GetNum(), Body->GetRefSkeleton().GetNum());
			for (int32 I = 0; I < Mesh->GetRefSkeleton().GetNum(); ++I)
			{
				TestEqual(TEXT("Matching bone order"), Body->GetRefSkeleton().FindBoneIndex(Mesh->GetRefSkeleton().GetBoneName(I)), I);
			}
		}
	}
	for (FName Key : TArray<FName>{"Idle","Walk","Run","Jump","Fall","Land","Turn"})
	{
		const auto* Seq = Book->Motions.FindRef(Key).Get();
		TestTrue(*Key.ToString(), Seq && Seq->GetSkeleton() == Rig && Seq->GetPlayLength() > .1);
	}
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseCrewPreviewTest, "MouseMouse.P3A831.Preview",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseCrewPreviewTest::RunTest(const FString&)
{
	FTestWorldWrapper Fixture;
	if (!Fixture.CreateTestWorld(EWorldType::Game))
	{
		Fixture.ForwardErrorMessages(this);
		return false;
	}
	auto* Preview = Fixture.GetTestWorld()->SpawnActor<AMouseCrewPreview>();
	if (!Preview || !Preview->Crew->Wardrobe)
	{
		AddError(TEXT("Could not spawn the preview"));
		return false;
	}
	auto* Crew = Preview->Crew.Get();
	const auto* Registry = Crew->Wardrobe.Get();
	for (const auto& Look : Registry->Presets)
	{
		Crew->Dress(Look);
		TInlineComponentArray<UMeshComponent*> Meshes(Preview);
		TestEqual(TEXT("No stale modules after changing look"), Meshes.Num(), Look.Parts.Num());
		for (const auto* Mesh : Meshes)
		{
			TestTrue(TEXT("Visual only"), !Mesh->IsCollisionEnabled() && !Mesh->CanEverAffectNavigation());
			TestNotNull(TEXT("Valid material"), Mesh->GetMaterial(0));
			if (const auto* Skin = Cast<USkeletalMeshComponent>(Mesh))
			{
				TestTrue(TEXT("Only one animation leader"), Skin == Crew || Skin->LeaderPoseComponent.Get() == Crew);
			}
			else
			{
				TestTrue(TEXT("Owner-hidden head module"), Mesh->bOwnerNoSee && Mesh->GetAttachParent() == Crew);
			}
		}
	}
	return true;
}
#endif
