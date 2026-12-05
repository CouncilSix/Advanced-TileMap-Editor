// InkFold. All Rights Reserved.
//
// Phase H5: PURE validation of the values read from Editor Preferences (UInkFoldEditorSettings).
// No UObjects, no editor state, no transactions. The settings class only stores raw numbers; everything
// that decides what an out-of-range or NaN value turns into lives here, so tests need no editor.
// The default constants live here too (one place), and the settings class constructor uses them.
//
// H10 (replaces the H5 file whole): adds SanitizeReference, used when a remembered reference image is restored.

#pragma once

#include "CoreMinimal.h"
#include "InkFoldLayerLook.h"
#include "InkFoldViewAids.h"

namespace InkFoldSettings
{
	constexpr bool DefaultDimEnabled = true;
	constexpr float DefaultNonSelectedBrightness = 0.5f;    // 50% dim (user-stated, G3b)
	constexpr float DefaultLockedBrightness = 0.25f;        // 75% dim (user-stated, G3b)
	constexpr int32 DefaultGuideSpacing = InkFoldGuides::DefaultSpacing;

	constexpr float MinLayerListHeight = 60.0f;
	constexpr float MaxLayerListHeight = 1200.0f;
	constexpr float DefaultLayerListHeight = 180.0f;

	/** Brightness values are clamped to 0..1; a non-finite value falls back to the default for that field. */
	INKFOLDTILEMAPEDITOR_API InkFoldLayerLook::FDimSettings SanitizeDim(bool bEnabled, float NonSelectedBrightness, float LockedBrightness);

	/** Clamped to InkFoldGuides::MinSpacing..MaxSpacing. */
	INKFOLDTILEMAPEDITOR_API int32 SanitizeGuideSpacing(int32 Spacing);

	/** Clamped to MinLayerListHeight..MaxLayerListHeight; a non-finite value gives DefaultLayerListHeight. */
	INKFOLDTILEMAPEDITOR_API float SanitizeListHeight(float Height);

	/**
	 * H10: opacity 0..1, scale MinScale..MaxScale, offsets +-MaxOffset (the limits of the view aids). A non-finite
	 * value falls back to the default of that field (InkFoldReference::FSettings). bVisible is kept as given.
	 */
	INKFOLDTILEMAPEDITOR_API InkFoldReference::FSettings SanitizeReference(const InkFoldReference::FSettings& Raw);
}
