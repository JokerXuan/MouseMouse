#include "Capture/RatCaptureTypes.h"

#include "NativeGameplayTags.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_CaptureUnspecified, "Capture.Method.Unspecified");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_CaptureCage, "Capture.Method.Cage");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_CaptureTrap, "Capture.Method.Trap");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_CaptureBubble, "Capture.Method.Bubble");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_CaptureBubbleImpact, "Capture.Method.BubbleImpact");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_CaptureLaunchPadImpact, "Capture.Method.LaunchPadImpact");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_CaptureWindImpact, "Capture.Method.WindImpact");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_RatTraitVolley, "Rat.Trait.Volley");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_RatTraitHeavy, "Rat.Trait.Heavy");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_RatTraitTrapThief, "Rat.Trait.TrapThief");

FRatCaptureContext::FRatCaptureContext()
	: CaptureMethod(TAG_CaptureUnspecified)
{
}

bool FRatCaptureContext::IsValid() const
{
	return CaptureMethod.IsValid() &&
		(LifeState == ERatCapturedLifeState::Alive || LifeState == ERatCapturedLifeState::Dead) &&
		RewardMultiplier >= 1 && RewardMultiplier <= 10 &&
		(DefeatMethod == ERatDefeatMethod::None ? RewardMultiplier == 1 :
			LifeState == ERatCapturedLifeState::Dead &&
			(CaptureMethod == TAG_CaptureBubbleImpact || CaptureMethod == TAG_CaptureWindImpact ||
			 CaptureMethod == TAG_CaptureLaunchPadImpact));
}

bool FRatCaptureContext::HasBubbleResidue() const
{
	return bHadBubble || CaptureMethod == TAG_CaptureBubbleImpact;
}

FRatCaptureContext FRatCaptureContext::BubbleCatch()
{
	FRatCaptureContext Context;
	Context.CaptureMethod = TAG_CaptureBubble;
	return Context;
}

FRatCaptureContext FRatCaptureContext::BubbleImpact(ERatDefeatMethod Method, int32 Multiplier)
{
	FRatCaptureContext Context;
	Context.LifeState = ERatCapturedLifeState::Dead;
	Context.CaptureMethod = TAG_CaptureBubbleImpact;
	Context.DefeatMethod = Method;
	Context.RewardMultiplier = FMath::Clamp(Multiplier, 1, 10);
	return Context;
}

FRatCaptureContext FRatCaptureContext::WindImpact(ERatDefeatMethod Method, int32 Multiplier)
{
	FRatCaptureContext Context = BubbleImpact(Method, Multiplier);
	Context.CaptureMethod = TAG_CaptureWindImpact;
	return Context;
}

FRatCaptureContext FRatCaptureContext::LaunchPadImpact(ERatDefeatMethod Method, int32 Multiplier)
{
	FRatCaptureContext Context = BubbleImpact(Method, Multiplier);
	Context.CaptureMethod = TAG_CaptureLaunchPadImpact;
	return Context;
}
