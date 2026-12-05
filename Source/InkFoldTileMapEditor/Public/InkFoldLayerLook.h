// InkFold. All Rights Reserved.
//
// Phase G1/G3 (decisions G-3 dim and G-5 role badge): the PURE numbers behind how layers look.
// No UObjects, no rendering. How the dim reaches the viewport is InkFoldPreviewTileMapComponent (G3).
//
// Dim rule (user: "dim non-selected layers by 50%, locked layers by 75%"):
//   brightness = 1 for the selected layer, NonSelectedMultiplier (0.5) for the others;
//   a locked layer is at most LockedMultiplier (0.25): the STRONGER dim wins, they do not stack.
// Only RGB is scaled; alpha is kept. [U] whether the stock tile material shows RGB scaling as a visible dim.
//
// G3 adds FDimPlan: one multiplier per layer. It is the single source of truth for BOTH the render
// (the preview component applies it while building its proxy) and the change detection (the viewport
// rebuilds only when the plan differs from the last one), so the two can never disagree.

#pragma once

#include "CoreMinimal.h"
#include "InkFoldTileLayerRole.h"

namespace InkFoldLayerLook
{
	struct FDimSettings
	{
		bool bEnabled = true;
		float NonSelectedMultiplier = 0.5f;   // 50% dim
		float LockedMultiplier = 0.25f;       // 75% dim
	};

	/** One brightness multiplier per layer, same order as the map's TileLayers. */
	struct FDimPlan
	{
		TArray<float> Multipliers;

		/** True if no layer is dimmed (nothing to apply). An empty plan is an identity. */
		bool IsIdentity() const
		{
			for (const float Multiplier : Multipliers)
			{
				if (!FMath::IsNearlyEqual(Multiplier, 1.0f))
				{
					return false;
				}
			}
			return true;
		}

		bool operator==(const FDimPlan& Other) const { return Multipliers == Other.Multipliers; }
		bool operator!=(const FDimPlan& Other) const { return !(*this == Other); }
	};

	/** 0..1. Always 1 when dimming is disabled. Out-of-range settings are clamped. */
	INKFOLDTILEMAPEDITOR_API float BrightnessMultiplier(bool bIsSelected, bool bIsLocked, const FDimSettings& Settings);

	/**
	 * Plan for a map with LockedPerLayer.Num() layers. SelectedIndex out of range = no layer is "selected",
	 * so unlocked layers are left alone (only locks dim). Disabled settings give an all-1 plan.
	 */
	INKFOLDTILEMAPEDITOR_API FDimPlan BuildDimPlan(int32 SelectedIndex, const TArray<bool>& LockedPerLayer, const FDimSettings& Settings);

	/** Scales RGB by Multiplier (clamped to 0..1); alpha is unchanged. */
	INKFOLDTILEMAPEDITOR_API FLinearColor ApplyBrightness(const FLinearColor& Base, float Multiplier);

	/** Colour of the small role tag in a layer row. Every role has its own colour; None is neutral grey. */
	INKFOLDTILEMAPEDITOR_API FLinearColor RoleTagColor(EInkFoldTileLayerRole Role);
}
