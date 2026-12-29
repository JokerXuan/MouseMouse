#include "Player/MouseAppearance.h"

#include "MouseMouse.h"
#include "MouseMouseCharacter.h"
#include "MouseMousePlayerController.h"
#include "Persistence/MousePlayerAppearanceSaveGame.h"

void AMouseCrewPlayerState::RestorePersonalLook()
{
	auto* Player = Cast<AMouseMouseCharacter>(GetPawn());
	if (!Player || !Player->IsLocallyControlled() || !Player->Crew->Wardrobe) { return; }
	const FString Slot = UMousePlayerAppearanceSaveGame::SlotFor(*GetWorld());
	FMouseCharacterAppearance Stored;
	if (UMousePlayerAppearanceSaveGame::Read(Slot, *Player->Crew->Wardrobe, Stored))
	{
		UE_LOG(LogMouseMouse, Display, TEXT("Crew restored %s parts=%d"), *Slot, Stored.Parts.Num());
		ServerSetAppearance(Stored);
	}
}

void AMouseCrewPlayerState::SubmitPersonalLook(const FMouseCharacterAppearance& Look)
{
	if (IsSaving()) { return; }
	LocalDraft = Look;
	LocalTicket = FGuid::NewGuid();
	ServerSubmitLook(LocalTicket, Look);
}

void AMouseCrewPlayerState::ServerSubmitLook_Implementation(FGuid Ticket, const FMouseCharacterAppearance& Look)
{
	if (!Ticket.IsValid() || ServerTicket.IsValid() || !CanWear(Look))
	{
		ClientFinishSave(Ticket, false);
		return;
	}
	// Stage on the authoritative PlayerState. A failed write must not change the public appearance.
	Approved = Look;
	ServerTicket = Ticket;
	ClientWriteLook(Ticket);
}

void AMouseCrewPlayerState::ClientWriteLook_Implementation(FGuid Ticket)
{
	const auto* Player = Cast<AMouseMouseCharacter>(GetPawn());
	const FString Slot = UMousePlayerAppearanceSaveGame::SlotFor(*GetWorld());
	// A remote host cannot choose a local filename or ask us to write an unsolicited outfit.
	const bool bWritten = Ticket.IsValid() && LocalTicket == Ticket && Player && Player->IsLocallyControlled() &&
		CanWear(LocalDraft) && UMousePlayerAppearanceSaveGame::Write(Slot, *Player->Crew->Wardrobe, LocalDraft);
	UE_LOG(LogMouseMouse, Display, TEXT("Crew write %s parts=%d success=%d"), *Slot, LocalDraft.Parts.Num(), bWritten);
	ServerConfirmWrite(Ticket, bWritten);
}

void AMouseCrewPlayerState::ServerConfirmWrite_Implementation(FGuid Ticket, bool bWritten)
{
	if (!ServerTicket.IsValid() || Ticket != ServerTicket) { return; }
	ServerTicket.Invalidate();
	if (bWritten)
	{
		Appearance = MoveTemp(Approved);
		OnRep_Appearance();
		ForceNetUpdate();
	}
	Approved.Parts.Reset();
	ClientFinishSave(Ticket, bWritten);
}

void AMouseCrewPlayerState::ClientFinishSave_Implementation(FGuid Ticket, bool bSaved)
{
	if (!LocalTicket.IsValid() || Ticket != LocalTicket) { return; }
	LocalTicket.Invalidate();
	LocalDraft.Parts.Reset();
	if (auto* PC = Cast<AMouseMousePlayerController>(GetOwner()))
	{
		PC->FinishAppearanceSave(bSaved);
	}
}
