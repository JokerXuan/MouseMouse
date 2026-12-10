#include "Rat/RatBubbleImpactSettings.h"

FRatBubbleImpact FRatBubbleImpactSettings::Evaluate(const FVector& IncomingVelocity, const FVector& SurfaceNormal,
	bool bLanding, float FallHeight) const
{
	const FVector Normal = SurfaceNormal.GetSafeNormal();
	const double ClosingSpeed = -FVector::DotProduct(IncomingVelocity, Normal);
	if (!FMath::IsFinite(ClosingSpeed) || !FMath::IsFinite(FallHeight) || MaximumDamage <= 0.0f)
	{
		return {};
	}

	if (bLanding)
	{
		if (ClosingSpeed <= MinLandingSpeed || FallHeight < MinLandingHeight)
		{
			return {};
		}
		const double Damage = (ClosingSpeed - MinLandingSpeed) * FallDamagePerSpeed +
			(FallHeight - MinLandingHeight) * FallDamagePerHeight;
		const bool bHighFall = FallHeight >= HighFallHeight;
		return {static_cast<float>(FMath::Clamp(Damage, 0.0, MaximumDamage)),
			bHighFall ? ERatDefeatMethod::HighFall : ERatDefeatMethod::Fall, bHighFall ? 3 : 1};
	}

	if (FMath::Abs(Normal.Z) > 0.55 || ClosingSpeed <= MinWallSpeed)
	{
		return {};
	}
	return {static_cast<float>(FMath::Clamp((ClosingSpeed - MinWallSpeed) * WallDamagePerSpeed, 0.0, MaximumDamage)),
		ERatDefeatMethod::WallImpact, 2};
}
