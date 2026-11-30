#if WITH_DEV_AUTOMATION_TESTS

#include "Items/RatCard/RatCardInstance.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRatCardInstanceValidIdentityTest,
	"MouseMouse.P2A.RatCardInstance.ValidIdentity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRatCardInstanceValidIdentityTest::RunTest(const FString& Parameters)
{
	FRatCardInstance Card;
	Card.InstanceId = FGuid(1, 0, 0, 0);
	Card.RatId = TEXT("Rat_Test");

	TestTrue(TEXT("Card with both identity fields is valid"), Card.HasValidIdentity());
	TestEqual(TEXT("Default source is wild capture"), Card.SourceType, ERatCardSourceType::WildCapture);
	TestFalse(TEXT("Wild card starts without parent A"), Card.ParentAId.IsValid());
	TestFalse(TEXT("Wild card starts without parent B"), Card.ParentBId.IsValid());
	TestEqual(TEXT("Wild card starts at generation zero"), Card.Generation, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRatCardInstanceInvalidIdentityTest,
	"MouseMouse.P2A.RatCardInstance.InvalidIdentity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRatCardInstanceInvalidIdentityTest::RunTest(const FString& Parameters)
{
	FRatCardInstance Card;
	TestFalse(TEXT("Default card has no identity"), Card.HasValidIdentity());

	Card.RatId = TEXT("Rat_Test");
	TestFalse(TEXT("A species key without an instance ID is invalid"), Card.HasValidIdentity());

	Card.InstanceId = FGuid(1, 0, 0, 0);
	Card.RatId = NAME_None;
	TestFalse(TEXT("An instance ID without a species key is invalid"), Card.HasValidIdentity());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRatCardInstanceBreedingParentDataTest,
	"MouseMouse.P2A.RatCardInstance.BreedingParentData",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRatCardInstanceBreedingParentDataTest::RunTest(const FString& Parameters)
{
	const FGuid ParentAId(1, 0, 0, 0);
	const FGuid ParentBId(2, 0, 0, 0);
	const FGuid ChildId(3, 0, 0, 0);

	FRatCardInstance Child;
	Child.InstanceId = ChildId;
	Child.RatId = TEXT("Rat_Test");
	Child.VariationSeed = 42;
	Child.SourceType = ERatCardSourceType::Breeding;
	Child.ParentAId = ParentAId;
	Child.ParentBId = ParentBId;
	Child.Generation = 1;

	const FRatCardInstance Copy = Child;
	TestTrue(TEXT("Breeding card has a valid identity"), Copy.HasValidIdentity());
	TestEqual(TEXT("Copy retains the child's own ID"), Copy.InstanceId, ChildId);
	TestEqual(TEXT("Copy retains the source"), Copy.SourceType, ERatCardSourceType::Breeding);
	TestEqual(TEXT("Copy retains parent A's card ID"), Copy.ParentAId, ParentAId);
	TestEqual(TEXT("Copy retains parent B's card ID"), Copy.ParentBId, ParentBId);
	TestEqual(TEXT("Copy retains the generation"), Copy.Generation, 1);
	TestEqual(TEXT("Copy retains the variation seed"), Copy.VariationSeed, 42);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
