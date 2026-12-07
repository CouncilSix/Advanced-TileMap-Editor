// InkFold. All Rights Reserved.
//
// Phase H2: PURE logic behind the three view aids. No UObjects, no rendering, no transactions.
//   H2a  InkFoldGuides    chunk guide lines every N tiles
//   H2b  InkFoldFrame     which tile rectangle "Frame map" / "Frame selection" should fit
//   H2c  InkFoldReference reference image placement maths (map pixels -> tile units)
// All of it is VIEW-ONLY state (convention 26): transient, per window, never saved into the asset.

#pragma once

#include "CoreMinimal.h"

class FInkFoldTileSelection;

namespace InkFoldGuides
{
	constexpr int32 MinSpacing = 1;
	constexpr int32 MaxSpacing = 1024;
	constexpr int32 DefaultSpacing = 10;

	INKFOLDTILEMAPEDITOR_API int32 ClampSpacing(int32 Spacing);

	/**
	 * Corner coordinates (0..Extent inclusive) of the guide lines along one axis: every multiple of the
	 * spacing, starting at 0. Extent <= 0 gives nothing. Spacing is clamped to MinSpacing..MaxSpacing.
	 */
	INKFOLDTILEMAPEDITOR_API TArray<int32> LinePositions(int32 Extent, int32 Spacing);
}

namespace InkFoldFrame
{
	/** The whole map as a tile rectangle (Min inclusive, Max exclusive). */
	INKFOLDTILEMAPEDITOR_API FIntRect RectForMap(int32 MapWidth, int32 MapHeight);

	/** Bounds of the selection. False if it is empty or its size does not match the map (stale mask). */
	INKFOLDTILEMAPEDITOR_API bool RectForSelection(const FInkFoldTileSelection& Selection, int32 MapWidth, int32 MapHeight, FIntRect& OutRect);
}

namespace InkFoldReference
{
	constexpr float MinScale = 0.01f;
	constexpr float MaxScale = 5.0f;        // scale never needs to exceed 5 (user-stated)
	constexpr float MaxOffset = 1000.0f;    // map pixels, either direction (user-stated)

	struct FSettings
	{
		bool bVisible = true;
		float Opacity = 0.5f;     // 0..1
		float OffsetX = 0.0f;     // map pixels from the map's top-left corner
		float OffsetY = 0.0f;
		float Scale = 1.0f;       // 1 = one image pixel per map pixel
	};

	/** Placement in TILE units (fractions allowed) relative to the map's top-left corner. */
	struct FTileRect
	{
		float X = 0.0f;
		float Y = 0.0f;
		float Width = 0.0f;
		float Height = 0.0f;
	};

	INKFOLDTILEMAPEDITOR_API float ClampOpacity(float Opacity);
	INKFOLDTILEMAPEDITOR_API float ClampScale(float Scale);

	/** Image size and offset are in map pixels; tile sizes below 1 are treated as 1. */
	INKFOLDTILEMAPEDITOR_API FTileRect ComputeTileRect(int32 TexWidth, int32 TexHeight, int32 TileWidth, int32 TileHeight, float OffsetX, float OffsetY, float Scale);

	/** Scale that makes the whole image fit inside the map (aspect kept). Any non-positive size gives 1. */
	INKFOLDTILEMAPEDITOR_API float FitScale(int32 TexWidth, int32 TexHeight, int32 MapPixelWidth, int32 MapPixelHeight);
}
