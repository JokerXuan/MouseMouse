#include "Capture/RatCaptureTypes.h"

#include "NativeGameplayTags.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_CaptureUnspecified, "Capture.Method.Unspecified");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_CaptureCage, "Capture.Method.Cage");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_CaptureTrap, "Capture.Method.Trap");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_RatTraitHeavy, "Rat.Trait.Heavy");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_RatTraitTrapThief, "Rat.Trait.TrapThief");

FRatCaptureContext::FRatCaptureContext()
	: CaptureMethod(TAG_CaptureUnspecified)
{
}

bool FRatCaptureContext::IsValid() const
{
	return CaptureMethod.IsValid() &&
		(LifeState == ERatCapturedLifeState::Alive || LifeState == ERatCapturedLifeState::Dead);
}
