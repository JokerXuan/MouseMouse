#include "Persistence/MouseTeamSaveGame.h"

#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace
{
constexpr uint32 TeamSaveMagic = 0x31544D4D; // MMT1
constexpr int32 TeamSaveHeaderSize = 2 * sizeof(uint32);
}

bool UMouseTeamSaveGame::Validate(FString& OutError) const
{
	if (SaveVersion != CurrentVersion)
	{
		OutError = FString::Printf(TEXT("Unsupported team save version %d (supported: %d)"), SaveVersion, CurrentVersion);
		return false;
	}
	if (TeamRatChips < 0)
	{
		OutError = TEXT("Negative team rat chip balance");
		return false;
	}

	TSet<FGuid> CardIds;
	for (const FRatCardInstance& Card : RatCards)
	{
		if (!Card.HasValidIdentity() || CardIds.Contains(Card.InstanceId) || Card.Generation < 0 ||
			(Card.SourceType != ERatCardSourceType::WildCapture && Card.SourceType != ERatCardSourceType::Breeding))
		{
			OutError = FString::Printf(TEXT("Invalid or duplicate card identity: %s (%s)"),
				*Card.InstanceId.ToString(), *Card.RatId.ToString());
			return false;
		}
		CardIds.Add(Card.InstanceId);
	}
	for (const auto& Entry : FormalCodexCounts)
	{
		if (Entry.Key.IsNone() || Entry.Value <= 0)
		{
			OutError = FString::Printf(TEXT("Invalid formal codex entry: %s (%d)"), *Entry.Key.ToString(), Entry.Value);
			return false;
		}
	}

	return true;
}

bool UMouseTeamSaveGame::WriteToSlot(const FString& Slot)
{
	TArray<uint8> Payload;
	if (!UGameplayStatics::SaveGameToMemory(this, Payload))
	{
		return false;
	}

	// Verify the full payload before invoking UE's UObject deserializer on read.
	TArray<uint8> FileData;
	FileData.Reserve(TeamSaveHeaderSize + Payload.Num());
	FMemoryWriter Writer(FileData, true);
	uint32 Magic = TeamSaveMagic;
	uint32 Checksum = FCrc::MemCrc32(Payload.GetData(), Payload.Num());
	Writer << Magic << Checksum;
	Writer.Serialize(Payload.GetData(), Payload.Num());
#if PLATFORM_WINDOWS
	// Replace only after a complete sibling file was written. A failed write
	// or replace leaves the previous valid Windows save intact.
	const FString Destination = GetSlotPath(Slot);
	const FString Directory = FPaths::GetPath(Destination);
	IFileManager& Files = IFileManager::Get();
	if (!Files.DirectoryExists(*Directory) && !Files.MakeDirectory(*Directory, true))
	{
		return false;
	}
	const FString Pending = Destination + TEXT(".") + FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".tmp");
	if (FFileHelper::SaveArrayToFile(FileData, *Pending) &&
		::MoveFileExW(*Pending, *Destination, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
	{
		return true;
	}
	Files.Delete(*Pending, false, false, true);
	return false;
#else
	return UGameplayStatics::SaveDataToSlot(FileData, Slot, 0);
#endif
}

FString UMouseTeamSaveGame::GetSlotPath(const FString& Slot)
{
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SaveGames") / (Slot + TEXT(".sav")));
}

UMouseTeamSaveGame* UMouseTeamSaveGame::ReadFromSlot(const FString& Slot, FString& OutError)
{
	TArray<uint8> FileData;
	if (!UGameplayStatics::LoadDataFromSlot(FileData, Slot, 0) || FileData.Num() <= TeamSaveHeaderSize)
	{
		OutError = TEXT("Cannot read the team save or its header is incomplete");
		return nullptr;
	}

	uint32 Magic = 0;
	uint32 Checksum = 0;
	{
		FMemoryReader Reader(FileData, true);
		Reader << Magic << Checksum;
	}
	if (Magic != TeamSaveMagic ||
		Checksum != FCrc::MemCrc32(FileData.GetData() + TeamSaveHeaderSize, FileData.Num() - TeamSaveHeaderSize))
	{
		OutError = TEXT("Team save signature or checksum mismatch");
		return nullptr;
	}

	FileData.RemoveAt(0, TeamSaveHeaderSize, EAllowShrinking::No);
	UMouseTeamSaveGame* Save = Cast<UMouseTeamSaveGame>(UGameplayStatics::LoadGameFromMemory(FileData));
	if (!Save)
	{
		OutError = TEXT("Team save payload has the wrong type");
	}
	return Save;
}
