// InkFold. All Rights Reserved.

#include "InkFoldSettingsLogic.h"

namespace
{
	float SanitizeUnit(float Value, float Fallback)
	{
		return FMath::IsFinite(Value) ? FMath::Clamp(Value, 0.0f, 1.0f) : Fallback;
	}
}

InkFoldLayerLook::FDimSettings InkFoldSettings::SanitizeDim(bool bEnabled, float NonSelectedBrightness, float LockedBrightness)
{
	InkFoldLayerLook::FDimSettings Result;
	Result.bEnabled = bEnabled;
	Result.NonSelectedMultiplier = SanitizeUnit(NonSelectedBrightness, DefaultNonSelectedBrightness);
	Result.LockedMultiplier = SanitizeUnit(LockedBrightness, DefaultLockedBrightness);
	return Result;
}

int32 InkFoldSettings::SanitizeGuideSpacing(int32 Spacing)
{
	return InkFoldGuides::ClampSpacing(Spacing);
}

float InkFoldSettings::SanitizeListHeight(float Height)
{
	return FMath::IsFinite(Height) ? FMath::Clamp(Height, MinLayerListHeight, MaxLayerListHeight) : DefaultLayerListHeight;
}

InkFoldReference::FSettings InkFoldSettings::SanitizeReference(const InkFoldReference::FSettings& Raw)
{
	const InkFoldReference::FSettings Defaults;

	InkFoldReference::FSettings Result;
	Result.bVisible = Raw.bVisible;
	Result.Opacity = FMath::IsFinite(Raw.Opacity) ? InkFoldReference::ClampOpacity(Raw.Opacity) : Defaults.Opacity;
	Result.Scale = FMath::IsFinite(Raw.Scale) ? InkFoldReference::ClampScale(Raw.Scale) : Defaults.Scale;
	Result.OffsetX = FMath::IsFinite(Raw.OffsetX) ? FMath::Clamp(Raw.OffsetX, -InkFoldReference::MaxOffset, InkFoldReference::MaxOffset) : Defaults.OffsetX;
	Result.OffsetY = FMath::IsFinite(Raw.OffsetY) ? FMath::Clamp(Raw.OffsetY, -InkFoldReference::MaxOffset, InkFoldReference::MaxOffset) : Defaults.OffsetY;
	return Result;
}
