#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "Components/Viewport.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Persistence/MousePlayerAppearanceSaveGame.h"
#include "Tests/AutomationCommon.h"
#include "UI/MouseCrewCustomization.h"

namespace
{
	const UMouseWardrobe* CustomizationBook()
	{
		return LoadObject<UMouseWardrobe>(nullptr, TEXT("/Game/MouseGame/Characters/Player/Data/DA_Crew.DA_Crew"));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseCrewEditingTest, "MouseMouse.P3A832.Choices",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseCrewEditingTest::RunTest(const FString&)
{
	const auto* Book = CustomizationBook();
	if (!Book || Book->Presets.IsEmpty()) { AddError(TEXT("No default outfit")); return false; }
	auto Look = Book->Presets[0];
	auto Wear = [&](EMouseSlot Slot, FName Id)
	{
		TestTrue(*Id.ToString(), Book->Select(Look, Slot, Id) && Book->Accepts(Look));
	};
	TestTrue(TEXT("Custom shirt dye"), Book->Dye(Look, EMouseSlot::Upper, FColor::Red));
	Wear(EMouseSlot::Upper, "Bib");
	Wear(EMouseSlot::Hair, "Quiff");
	Wear(EMouseSlot::Hat, "Helmet");
	TestNull(TEXT("Hat removes hair"), Book->Equipped(Look, EMouseSlot::Hair));
	Wear(EMouseSlot::Glasses, "Round");
	Wear(EMouseSlot::Ears, "Phones");
	TestNull(TEXT("Headphones remove hat"), Book->Equipped(Look, EMouseSlot::Hat));
	Wear(EMouseSlot::Beard, "Whiskers");
	TestNotNull(TEXT("Glasses and beard coexist"), Book->Equipped(Look, EMouseSlot::Glasses));
	Wear(EMouseSlot::Nose, "Berry");
	TestNull(TEXT("Reverse exclusion"), Book->Equipped(Look, EMouseSlot::Beard));
	Wear(EMouseSlot::Head, "Block");
	const auto* Top = Book->Equipped(Look, EMouseSlot::Upper);
	TestTrue(TEXT("Replacing garment and face keeps dye"), Top && Top->Color == FColor::Red);
	const auto Good = Look;
	TestFalse(TEXT("Mandatory head"), Book->Select(Look, EMouseSlot::Head, NAME_None));
	TestFalse(TEXT("Slot mismatch"), Book->Select(Look, EMouseSlot::Eyes, "Block"));
	TestFalse(TEXT("Unknown ID"), Book->Select(Look, EMouseSlot::Hair, "MissingHair"));
	TestFalse(TEXT("Fixed area"), Book->Dye(Look, EMouseSlot::Mouth, FColor::Red));
	TestFalse(TEXT("Invalid alpha"), Book->Dye(Look, EMouseSlot::Body, FColor::Transparent));
	TestTrue(TEXT("Invalid edits leave draft intact"), Good.Parts == Look.Parts);

	TSet<FName> Heads, Tops;
	TSet<FString> Combinations;
	FRandomStream Stream(832);
	for (int32 I = 0; I < 128; ++I)
	{
		if (!Book->Randomize(Look, Stream) || !Book->Accepts(Look))
		{
			AddError(TEXT("Invalid randomized outfit"));
			return false;
		}
		Heads.Add(Book->Equipped(Look, EMouseSlot::Head)->Id);
		Tops.Add(Book->Equipped(Look, EMouseSlot::Upper)->Id);
		TArray<FString> Names;
		for (const auto& Part : Look.Parts) { Names.Add(Part.Id.ToString()); }
		Names.Sort();
		Combinations.Add(FString::Join(Names, TEXT("/")));
	}
	TestTrue(TEXT("Independent shapes and garments"), Heads.Num() > 1 && Tops.Num() > 1 && Combinations.Num() > 20);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseCrewFileTest, "MouseMouse.P3A832.PersonalSave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseCrewFileTest::RunTest(const FString&)
{
	using Profile = UMousePlayerAppearanceSaveGame;
	const auto* Book = CustomizationBook();
	if (!Book || Book->Presets.Num() < 2) { AddError(TEXT("Missing presets")); return false; }
	const FString Slot = TEXT("MouseMouse_Appearance_Auto_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	const FString File = FPaths::ProjectSavedDir() / TEXT("SaveGames") / (Slot + TEXT(".sav"));
	auto& Files = IFileManager::Get();
	ON_SCOPE_EXIT
	{
		Files.Delete(*File, false, true);
	};
	auto Look = Book->Presets[1];
	Book->Dye(Look, EMouseSlot::Gloves, FColor(123,45,67));
	FMouseCharacterAppearance Loaded;
	TestFalse(TEXT("Missing profile"), Profile::Read(Slot, *Book, Loaded));
	if (!TestTrue(TEXT("Write user slot"), Profile::Write(Slot, *Book, Look))) { return false; }
	TestFalse(TEXT("Slots cannot escape directory"), Profile::Write(Slot + TEXT("/../other"), *Book, Look));
	TestFalse(TEXT("No overwrite with empty outfit"), Profile::Write(Slot, *Book, FMouseCharacterAppearance()));
#if PLATFORM_WINDOWS
	if (TestTrue(TEXT("Read-only destination"), FPlatformFileManager::Get().GetPlatformFile().SetReadOnly(*File, true)))
	{
		TestFalse(TEXT("Report failed replace"), Profile::Write(Slot, *Book, Book->Presets[0]));
		TestTrue(TEXT("Restore permissions"), FPlatformFileManager::Get().GetPlatformFile().SetReadOnly(*File, false));
	}
#endif
	TestTrue(TEXT("Prior file and custom color intact"), Profile::Read(Slot, *Book, Loaded) && Loaded.Parts == Look.Parts);
	TestTrue(TEXT("Replace valid file"), Profile::Write(Slot, *Book, Book->Presets[0]));
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *File) || Bytes.IsEmpty()) { AddError(TEXT("No payload")); return false; }
	Bytes.Last() ^= 1;
	TestTrue(TEXT("Corrupt isolated test payload"), FFileHelper::SaveArrayToFile(Bytes, *File));
	TestFalse(TEXT("Reject damaged file"), Profile::Read(Slot, *Book, Loaded));
	TestTrue(TEXT("Failed read preserves previous result"), Loaded.Parts == Look.Parts);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMouseCrewWidgetTest, "MouseMouse.P3A832.Widget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMouseCrewWidgetTest::RunTest(const FString&)
{
	auto* MenuClass = LoadClass<UMouseCrewCustomization>(nullptr,
		TEXT("/Game/MouseGame/UI/WBP_CrewCustomization.WBP_CrewCustomization_C"));
	if (!TestNotNull(TEXT("Widget blueprint"), MenuClass)) { return false; }
	FTestWorldWrapper Fixture;
	if (!Fixture.CreateTestWorld(EWorldType::Game))
	{
		Fixture.ForwardErrorMessages(this);
		return false;
	}
	auto* Menu = CreateWidget<UMouseCrewCustomization>(Fixture.GetTestWorld(), MenuClass);
	if (!Menu || !Menu->WidgetTree) { AddError(TEXT("No widget tree")); return false; }
	TestNotNull(TEXT("Separate preview viewport"), Cast<UViewport>(Menu->WidgetTree->FindWidget("Studio")));
	for (FName Key : {FName("Shuffle"), FName("ResetLook"), FName("SaveLook"), FName("Cancel")})
	{
		TestNotNull(*Key.ToString(), Cast<UMouseCrewButton>(Menu->WidgetTree->FindWidget(Key)));
	}
	return true;
}

#endif
