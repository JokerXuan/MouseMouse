#if WITH_DEV_AUTOMATION_TESTS

#include "Tests/MouseRoundTestWorld.h"
#include "Components/StaticMeshComponent.h"
#include "Internationalization/StringTableCore.h"
#include "Misc/Paths.h"
#include "UI/MouseMapText.h"
#include "World/MouseHingedDoor.h"
#include "World/MouseHouseholdProp.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseHouseMapTextTest, "MouseMouse.A101.MapTranslations",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseHouseMapTextTest::RunTest(const FString&)
{
	const FString Root = FPaths::ProjectContentDir() / TEXT("MouseGame/Localization/Map");
	const FStringTableRef Chinese = FStringTable::NewStringTable();
	const FStringTableRef English = FStringTable::NewStringTable();
	if (!TestTrue(TEXT("Read Simplified Chinese"), Chinese->ImportStrings(Root / TEXT("zh-Hans.csv"))) ||
		!TestTrue(TEXT("Read English"), English->ImportStrings(Root / TEXT("en.csv"))))
	{
		return false;
	}

	Chinese->EnumerateSourceStrings([&](const FString& Key, const FString& Value)
	{
		FString Translation;
		TestTrue(*Key, !Value.IsEmpty() && English->GetSourceString(Key, Translation) && !Translation.IsEmpty());
		TArray<FString> SourceArgs, TranslatedArgs;
		FText::GetFormatPatternParameters(FTextFormat::FromString(Value), SourceArgs);
		FText::GetFormatPatternParameters(FTextFormat::FromString(Translation), TranslatedArgs);
		SourceArgs.Sort();
		TranslatedArgs.Sort();
		TestTrue(*FString::Printf(TEXT("Format arguments for %s"), *Key), SourceArgs == TranslatedArgs);
		return true;
	});
	English->EnumerateSourceStrings([&](const FString& Key, const FString&)
	{
		FString Source;
		TestTrue(*Key, Chinese->GetSourceString(Key, Source));
		return true;
	});
	const FString Room = MouseMapText::Get(TEXT("Living")).ToString();
	FString ZhRoom, EnRoom;
	TestTrue(TEXT("Configured living room label"), Chinese->GetSourceString(TEXT("Living"), ZhRoom) &&
		English->GetSourceString(TEXT("Living"), EnRoom) && (Room == ZhRoom || Room == EnRoom));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseHouseSwingTest, "MouseMouse.A101.DoorClearance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseHouseSwingTest::RunTest(const FString&)
{
	MouseRoundObjectiveTests::FFixture Fixture;
	if (!Fixture.Initialize(*this)) { return false; }
	auto* Player = Fixture.SpawnPlayer();
	auto* Rat = Fixture.SpawnRat();
	auto* Door = Fixture.World->SpawnActor<AMouseHingedDoor>();
	if (!Player || !Rat || !Door) { return false; }

	TInlineComponentArray<UMouseMapTextComponent*> Labels(Door);
	TestEqual(TEXT("A label on each face"), Labels.Num(), 2);
	auto CheckLabels = [&](const TCHAR* Key)
	{
		for (const auto* Label : Labels)
		{
			TestTrue(Key, Label->GetCaption().EqualTo(MouseMapText::Get(Key)));
			TestFalse(TEXT("Labels never block player traces"), Label->IsCollisionEnabled());
		}
	};
	CheckLabels(TEXT("Open"));
	auto Blocks = [&]()
	{
		FHitResult Hit;
		return Fixture.World->LineTraceSingleByChannel(Hit, FVector(64, -60, 100), FVector(64, 60, 100), ECC_Pawn)
			&& Hit.GetActor() == Door;
	};
	TestTrue(TEXT("Closed leaf is solid"), Blocks());
	Rat->SetActorScale3D(FVector(.42));
	Rat->SetActorLocation(FVector(74, 61, 40));
	Door->Interact_Implementation(Player);
	TestFalse(TEXT("A rat midway through the arc prevents opening"), Door->IsOpen());
	Rat->SetActorLocation(FVector(500, 500, 40));
	Door->Interact_Implementation(Player);
	Door->Tick(.5f);
	TestTrue(TEXT("Leaf parks to one side"), Door->IsOpen() && !Blocks() && !Door->IsActorTickEnabled());
	CheckLabels(TEXT("Close"));
	Player->SetActorLocation(FVector(64, 0, 98));
	Door->Interact_Implementation(Player);
	TestTrue(TEXT("Cannot close on player in threshold"), Door->IsOpen());
	Player->SetActorLocation(FVector(300, 0, 98));
	Door->Interact_Implementation(Player);
	Rat->SetActorLocation(FVector(65, 5, 40));
	Door->Tick(.5f);
	TestFalse(TEXT("Intruder during a long frame stops the closing leaf"), Blocks());
	Rat->SetActorLocation(FVector(500, 500, 40));
	Door->Tick(.5f);
	CheckLabels(TEXT("Open"));
	TestTrue(TEXT("Resumes when clear"), Blocks() && !Door->IsActorTickEnabled());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseHousePropTest, "MouseMouse.A101.PropUsesExistingSlot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseHousePropTest::RunTest(const FString&)
{
	MouseRoundObjectiveTests::FFixture Fixture;
	if (!Fixture.Initialize(*this)) { return false; }
	auto* Player = Fixture.SpawnPlayer();
	auto* Peer = Fixture.SpawnPlayer();
	auto* PC = Fixture.World->SpawnActor<APlayerController>();
	auto* Prop = Fixture.World->SpawnActor<AMouseHouseholdProp>();
	if (!Player || !Peer || !PC || !Prop) { return false; }
	PC->Possess(Player);
	Prop->SetActorScale3D(FVector(.2));
	auto* Body = CastChecked<UStaticMeshComponent>(Prop->GetRootComponent());
	TestFalse(TEXT("Scenery has no gameplay tick"), Prop->IsActorTickEnabled());
	TestTrue(TEXT("Collides with walls without blocking rats"), Body->GetCollisionResponseToChannel(ECC_WorldStatic) == ECR_Block &&
		Body->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore);
	Prop->Interact_Implementation(Player);
	TestTrue(TEXT("Attached in original slot"), Player->GetHeldActor() == Prop && Prop->GetHolder() == Player &&
		Prop->GetAttachParentActor() == Player && !Body->IsSimulatingPhysics());
	TestFalse(TEXT("No double claim"), Peer->TryPickupActor(Prop));
	Prop->PrimaryUseStarted();
	TestTrue(TEXT("Throw detaches and restores simulation"), !Player->GetHeldActor() && !Prop->GetHolder() &&
		!Prop->GetOwner() && !Prop->GetAttachParentActor() && Body->IsSimulatingPhysics() &&
		Body->GetPhysicsLinearVelocity().Size() > 800);
	TestTrue(TEXT("Peer can now pick up and drop"), Peer->TryPickupActor(Prop) && Peer->ReleaseHeldPickup(Prop));
	TestEqual(TEXT("No card progress"), Fixture.GameState->GetCollectedRatCardCount(), 0);
	TestEqual(TEXT("No chips"), Fixture.GameState->GetTeamRatChips(), 0);
	return true;
}
#endif
