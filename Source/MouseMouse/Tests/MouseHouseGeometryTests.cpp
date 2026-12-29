#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "World/MouseHouseholdProp.h"

namespace MouseHouseGeometry
{
	struct FPart
	{
		FString Name;
		FBox Box;
		bool bSolid;
		bool bVisibleCube;
		bool bProp;
	};

	// Opposite normals at a seam are fine. Test only overlapping, same-facing
	// planes. A rotated or sculpted mesh's bounding box is not its surface.
	static void CheckCubePair(FAutomationTestBase& Test, const FPart& A, const FPart& B)
	{
		const FVector Overlap = A.Box.Max.ComponentMin(B.Box.Max) - A.Box.Min.ComponentMax(B.Box.Min);
		if (Overlap.GetMin() <= 0.1)
		{
			return;
		}
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			const bool bSameMax = FMath::Abs(A.Box.Max[Axis] - B.Box.Max[Axis]) < 0.1;
			const bool bSameMin = FMath::Abs(A.Box.Min[Axis] - B.Box.Min[Axis]) < 0.1;
			// Furniture bases are not seen from under the floor.
			if ((bSameMax && (Axis != 2 || A.Box.Max.Z > 0.1)) ||
				(bSameMin && (Axis != 2 || A.Box.Min.Z > 0.1)))
			{
				Test.AddError(FString::Printf(TEXT("%s and %s have overlapping %c faces"),
					*A.Name, *B.Name, TEXT("XYZ")[Axis]));
				return;
			}
		}
		if (A.bSolid && B.bSolid && Overlap.GetMin() > 0.5)
		{
			Test.AddError(FString::Printf(TEXT("%s intersects %s by %s cm"),
				*A.Name, *B.Name, *Overlap.ToCompactString()));
		}
	}

	static bool Above(const FBox& Upper, const FBox& Lower)
	{
		const FVector Center = Upper.GetCenter();
		return Center.X >= Lower.Min.X && Center.X <= Lower.Max.X &&
			Center.Y >= Lower.Min.Y && Center.Y <= Lower.Max.Y;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseHouseGeometryTest, "MouseMouse.A101.VerticalClearance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseHouseGeometryTest::RunTest(const FString&)
{
	using namespace MouseHouseGeometry;
	const UWorld* House = LoadObject<UWorld>(nullptr, TEXT("/Game/MouseGame/Maps/Lvl_A101_House.Lvl_A101_House"));
	if (!House || !House->PersistentLevel)
	{
		AddError(TEXT("Could not read Lvl_A101_House"));
		return false;
	}

	TArray<FPart> Parts;
	for (const AActor* Actor : House->PersistentLevel->Actors)
	{
		if (!IsValid(Actor))
		{
			continue;
		}
		const bool bProp = Actor->IsA<AMouseHouseholdProp>();
		if (!bProp && !Actor->IsA<AStaticMeshActor>())
		{
			continue;
		}
		const auto* Component = Cast<UStaticMeshComponent>(Actor->GetRootComponent());
		const UStaticMesh* Mesh = Component ? Component->GetStaticMesh() : nullptr;
		if (!Mesh)
		{
			continue;
		}
		// A package loaded for inspection may have unregistered components.
		const FTransform Transform = Component->GetRelativeTransform();
		const FRotator Rotation = Transform.Rotator();
		const bool bVisibleCube = !Actor->IsHidden() && Component->IsVisible() &&
			Mesh->GetPathName() == TEXT("/Engine/BasicShapes/Cube.Cube") &&
			Rotation.Equals(Rotation.GridSnap(FRotator(90, 90, 90)), 0.01);
		const bool bSolid = Component->IsPhysicsCollisionEnabled() &&
			Component->GetCollisionResponseToChannel(ECC_PhysicsBody) == ECR_Block;
		Parts.Add({Actor->GetActorLabel(), Mesh->GetBoundingBox().TransformBy(Transform), bSolid, bVisibleCube, bProp});
	}

	int32 NumProps = 0;
	int32 NumCubes = 0;
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		const FPart& Part = Parts[Index];
		if (Part.bVisibleCube)
		{
			++NumCubes;
			for (int32 Other = Index + 1; Other < Parts.Num(); ++Other)
			{
				if (Parts[Other].bVisibleCube)
				{
					CheckCubePair(*this, Part, Parts[Other]);
				}
			}
		}
		if (!Part.bProp)
		{
			continue;
		}
		++NumProps;
		const FPart* Support = nullptr;
		for (const FPart& Candidate : Parts)
		{
			if (!Candidate.bProp && Candidate.bSolid && Above(Part.Box, Candidate.Box) &&
				Candidate.Box.Min.Z < Part.Box.GetCenter().Z &&
				(!Support || Support->Box.Max.Z < Candidate.Box.Max.Z))
			{
				Support = &Candidate;
			}
		}
		if (!Support)
		{
			AddError(FString::Printf(TEXT("%s has no physical support"), *Part.Name));
			continue;
		}
		const double Gap = Part.Box.Min.Z - Support->Box.Max.Z;
		if (Gap < -0.5 || Gap > 1.5)
		{
			AddError(FString::Printf(TEXT("%s bottom to %s top: %.2f cm"), *Part.Name, *Support->Name, Gap));
		}
	}
	TestTrue(TEXT("Checked A101 scenery"), NumCubes > 0);
	TestTrue(TEXT("Checked the loose props"), NumProps >= 35);
	AddInfo(FString::Printf(TEXT("Checked %d visible cubes and %d loose props"), NumCubes, NumProps));

	// Some visible furniture has a separate hidden, simple collision mesh.
	// Check both sides of that contract even if no loose prop is placed on it.
	auto CheckJoint = [&](const TCHAR* Upper, const TCHAR* Lower, bool bSameTop = false)
	{
		auto Find = [&](const TCHAR* Name)
		{
			return Parts.FindByPredicate([&](const FPart& Part) { return Part.Name == Name; });
		};
		const FPart* A = Find(Upper);
		const FPart* B = Find(Lower);
		if (!A || !B)
		{
			AddError(FString::Printf(TEXT("Missing support pair %s / %s"), Upper, Lower));
			return;
		}
		const double Gap = (bSameTop ? A->Box.Max.Z : A->Box.Min.Z) - B->Box.Max.Z;
		if ((!Above(A->Box, B->Box) && !Above(B->Box, A->Box)) || FMath::Abs(Gap) > 0.5)
		{
			AddError(FString::Printf(TEXT("%s is misaligned with %s (Z difference %.2f cm)"), Upper, Lower, Gap));
		}
	};
	for (const TCHAR* Table : {TEXT("Dining"), TEXT("Desk"), TEXT("Bed"), TEXT("CoffeeTable"), TEXT("MediaConsole")})
	{
		const FString Surface = FString(TEXT("A101_")) + Table;
		for (int32 Index = 1; Index <= 4; ++Index)
		{
			const FString Leg = Surface + TEXT("Foot") + (Index == 1 ? FString() : FString::Printf(TEXT("_%d"), Index));
			CheckJoint(*Surface, *Leg);
		}
	}
	CheckJoint(TEXT("A101_Art_Table"), TEXT("A101_CoffeeTable"), true);
	CheckJoint(TEXT("A101_Art_Sideboard"), TEXT("A101_Sideboard"), true);
	CheckJoint(TEXT("A101_Art_Console"), TEXT("A101_MediaConsole"), true);
	CheckJoint(TEXT("A101_Art_Broadcast"), TEXT("A101_Art_Console"));
	CheckJoint(TEXT("A101_Art_PlantSmall"), TEXT("A101_Art_Sideboard"));
	CheckJoint(TEXT("A101_Mattress"), TEXT("A101_Bed"));
	CheckJoint(TEXT("A101_Duvet"), TEXT("A101_Mattress"));
	CheckJoint(TEXT("A101_BenchPad"), TEXT("A101_Top_8"));
	CheckJoint(TEXT("A101_Stock"), TEXT("A101_Shelf"));
	CheckJoint(TEXT("A101_Stock_2"), TEXT("A101_Shelf_2"));
	CheckJoint(TEXT("A101_Stock_3"), TEXT("A101_Shelf_3"));
	CheckJoint(TEXT("A101_Stock_4"), TEXT("A101_Shelf_5"));
	CheckJoint(TEXT("A101_Stock_5"), TEXT("A101_Shelf_6"));
	return true;
}

#endif
