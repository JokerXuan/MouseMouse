#include "Persistence/MousePlayerAppearanceSaveGame.h"

#include "Algo/AnyOf.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace
{
	constexpr uint32 Signature = 0x314B4F4C;
	constexpr int32 HeaderSize = 2 * sizeof(uint32);
	constexpr int32 MaxBytes = 64 * 1024;

	bool PersonalSlot(const FString& Slot)
	{
		return Slot.StartsWith(TEXT("MouseMouse_Appearance")) && Slot.Len() < 100 &&
			!Algo::AnyOf(Slot, [](TCHAR C){ return !FChar::IsAlnum(C) && C != '_' && C != '-'; });
	}

	FString FilePath(const FString& Slot)
	{
		return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SaveGames") / (Slot + TEXT(".sav")));
	}
}

FString UMousePlayerAppearanceSaveGame::SlotFor(const UWorld& World)
{
	FString Name = TEXT("MouseMouse_Appearance");
#if !UE_BUILD_SHIPPING
	FString Test;
	if (FParse::Value(FCommandLine::Get(), TEXT("MouseAppearanceSlot="), Test))
	{
		if (Test.IsEmpty()) { return {}; }
		Name += TEXT("_") + Test;
	}
	if (GIsAutomationTesting) { return {}; }
#endif
#if WITH_EDITOR
	// PIE worlds share a filesystem. Each extra client needs its own local profile.
	if (World.WorldType == EWorldType::PIE)
	{
		if (const auto* Context = GEngine->GetWorldContextFromWorld(&World); Context && Context->PIEInstance > 0)
		{
			Name += FString::Printf(TEXT("_PIE%d"), Context->PIEInstance);
		}
	}
#endif
	return PersonalSlot(Name) ? Name : FString();
}

bool UMousePlayerAppearanceSaveGame::Read(const FString& Slot, const UMouseWardrobe& Book,
	FMouseCharacterAppearance& Out)
{
	if (!PersonalSlot(Slot)) { return false; }
	const int64 Size = IFileManager::Get().FileSize(*FilePath(Slot));
	TArray<uint8> Bytes;
	if (Size <= HeaderSize || Size > MaxBytes || !FFileHelper::LoadFileToArray(Bytes, *FilePath(Slot)) || Bytes.Num() != Size)
	{
		return false;
	}
	uint32 Header[2];
	FMemory::Memcpy(Header, Bytes.GetData(), HeaderSize);
	Bytes.RemoveAt(0, HeaderSize, EAllowShrinking::No);
	if (Header[0] != Signature || Header[1] != FCrc::MemCrc32(Bytes.GetData(), Bytes.Num()))
	{
		return false;
	}
	auto* Data = Cast<UMousePlayerAppearanceSaveGame>(UGameplayStatics::LoadGameFromMemory(Bytes));
	if (!Data || Data->Version != 1 || !Book.Accepts(Data->Look)) { return false; }
	Out = Data->Look;
	return true;
}

bool UMousePlayerAppearanceSaveGame::Write(const FString& Slot, const UMouseWardrobe& Book,
	const FMouseCharacterAppearance& In)
{
	if (!PersonalSlot(Slot) || !Book.Accepts(In)) { return false; }
	auto* Data = NewObject<UMousePlayerAppearanceSaveGame>();
	Data->Look = In;
	TArray<uint8> Payload;
	if (!UGameplayStatics::SaveGameToMemory(Data, Payload) || Payload.Num() + HeaderSize > MaxBytes)
	{
		return false;
	}
	const uint32 Header[] = {Signature, FCrc::MemCrc32(Payload.GetData(), Payload.Num())};
	Payload.Insert(reinterpret_cast<const uint8*>(Header), HeaderSize, 0);

	IFileManager& Files = IFileManager::Get();
	const FString Destination = FilePath(Slot);
	const FString Temp = Destination + TEXT(".") + FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".tmp");
	if (!Files.MakeDirectory(*FPaths::GetPath(Destination), true) || !FFileHelper::SaveArrayToFile(Payload, *Temp))
	{
		Files.Delete(*Temp, false, false, true);
		return false;
	}
#if PLATFORM_WINDOWS
	const bool bSaved = ::MoveFileExW(*Temp, *Destination, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
	const bool bSaved = Files.Move(*Destination, *Temp, true, false);
#endif
	if (!bSaved) { Files.Delete(*Temp, false, false, true); }
	return bSaved;
}
