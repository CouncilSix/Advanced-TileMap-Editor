// InkFold. All Rights Reserved.

#include "InkFoldLayerLook.h"

float InkFoldLayerLook::BrightnessMultiplier(bool bIsSelected, bool bIsLocked, const FDimSettings& Settings)
{
	if (!Settings.bEnabled)
	{
		return 1.0f;
	}

	float Multiplier = bIsSelected ? 1.0f : Settings.NonSelectedMultiplier;
	if (bIsLocked)
	{
		Multiplier = FMath::Min(Multiplier, Settings.LockedMultiplier);   // stronger dim wins
	}
	return FMath::Clamp(Multiplier, 0.0f, 1.0f);
}

InkFoldLayerLook::FDimPlan InkFoldLayerLook::BuildDimPlan(int32 SelectedIndex, const TArray<bool>& LockedPerLayer, const FDimSettings& Settings)
{
	FDimPlan Plan;
	Plan.Multipliers.Reserve(LockedPerLayer.Num());

	// With no valid selection nothing counts as "other", so only locks dim.
	const bool bHasSelection = LockedPerLayer.IsValidIndex(SelectedIndex);

	for (int32 Index = 0; Index < LockedPerLayer.Num(); ++Index)
	{
		const bool bTreatAsSelected = !bHasSelection || (Index == SelectedIndex);
		Plan.Multipliers.Add(BrightnessMultiplier(bTreatAsSelected, LockedPerLayer[Index], Settings));
	}
	return Plan;
}

FLinearColor InkFoldLayerLook::ApplyBrightness(const FLinearColor& Base, float Multiplier)
{
	const float M = FMath::Clamp(Multiplier, 0.0f, 1.0f);
	return FLinearColor(Base.R * M, Base.G * M, Base.B * M, Base.A);
}

FLinearColor InkFoldLayerLook::RoleTagColor(EInkFoldTileLayerRole Role)
{
	switch (Role)
	{
	case EInkFoldTileLayerRole::Overhead:    return FLinearColor(0.60f, 0.45f, 0.95f);
	case EInkFoldTileLayerRole::Markers:     return FLinearColor(0.95f, 0.35f, 0.80f);
	case EInkFoldTileLayerRole::Shadows:     return FLinearColor(0.35f, 0.40f, 0.50f);
	case EInkFoldTileLayerRole::WallDecor:   return FLinearColor(0.95f, 0.60f, 0.20f);
	case EInkFoldTileLayerRole::Walls:       return FLinearColor(0.85f, 0.30f, 0.25f);
	case EInkFoldTileLayerRole::Foliage:     return FLinearColor(0.30f, 0.75f, 0.35f);
	case EInkFoldTileLayerRole::GroundDecor: return FLinearColor(0.65f, 0.85f, 0.30f);
	case EInkFoldTileLayerRole::Ground:      return FLinearColor(0.80f, 0.70f, 0.45f);
	case EInkFoldTileLayerRole::BelowGround: return FLinearColor(0.25f, 0.55f, 0.90f);
	case EInkFoldTileLayerRole::Background:  return FLinearColor(0.20f, 0.25f, 0.60f);
	case EInkFoldTileLayerRole::None:
	default:                                 return FLinearColor(0.50f, 0.50f, 0.50f);
	}
}
