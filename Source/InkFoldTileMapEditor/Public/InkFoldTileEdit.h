// InkFold. All Rights Reserved.
//
// Reusable edit primitives. They write through an open FInkFoldStroke, so the caller decides what
// one undo step is. The query helpers are pure (they read, never write) so callers can decide
// BEFORE opening a transaction whether an operation would change anything (a stroke that changes
// nothing cancels its transaction, which must never happen inside an outer one).

#pragma once

#include "CoreMinimal.h"

class FInkFoldStroke;
class FInkFoldTileSelection;
class UPaperTileLayer;
class FInkFoldTileRegion;

/** Region/selection transforms (F4). */
enum class EInkFoldTransform : uint8
{
	FlipHorizontal,
	FlipVertical,
	RotateCW,
	RotateCCW
};

namespace InkFoldTileEdit
{
	/** Empties every selected cell of the layer. Returns how many cells actually changed. */
	INKFOLDTILEMAPEDITOR_API int32 ClearCells(FInkFoldStroke& Stroke, const UPaperTileLayer* Layer, const FInkFoldTileSelection& Selection);

	/**
	 * Writes the region into the stroke's layer with the region's top-left cell landing on Origin.
	 * Cells outside the region are skipped; empty tiles are skipped too unless bWriteEmptyTiles.
	 * The stroke clips to map bounds and (if it has one) its clip mask. Returns how many cells changed.
	 */
	INKFOLDTILEMAPEDITOR_API int32 StampRegion(FInkFoldStroke& Stroke, const FInkFoldTileRegion& Region, FIntPoint Origin, bool bWriteEmptyTiles = false);

	/** True if StampRegion(Region, Origin) (with no clip mask) would change at least one in-bounds cell of the layer. */
	INKFOLDTILEMAPEDITOR_API bool WouldStampChange(const UPaperTileLayer* Layer, const FInkFoldTileRegion& Region, FIntPoint Origin, bool bWriteEmptyTiles = false);

	/** Map cells covered by the region's occupied cells when its top-left sits on Origin (not clipped to the map). */
	INKFOLDTILEMAPEDITOR_API TArray<FIntPoint> OccupiedCellsAt(const FInkFoldTileRegion& Region, FIntPoint Origin);

	//////////////////////////////////////////////////////////////////////////
	// F4: transforms

	/** Applies the transform to the region (cells, mask and each tile's flip flags). */
	INKFOLDTILEMAPEDITOR_API void ApplyTransform(FInkFoldTileRegion& Region, EInkFoldTransform Transform);

	/**
	 * Where a region's top-left should land after its size changed from OldW x OldH to NewW x NewH so
	 * that it stays centred on the same point (truncating division on odd differences). Same size = Origin.
	 */
	INKFOLDTILEMAPEDITOR_API FIntPoint TransformedOrigin(FIntPoint Origin, int32 OldW, int32 OldH, int32 NewW, int32 NewH);

	/** True if every occupied cell of the region lands inside a GridW x GridH grid when its top-left is on Origin. */
	INKFOLDTILEMAPEDITOR_API bool RegionFitsGrid(const FInkFoldTileRegion& Region, FIntPoint Origin, int32 GridW, int32 GridH);

	/**
	 * Would replacing the content of OldSelection with NewRegion at NewOrigin change any in-bounds cell?
	 * Final content is: NewRegion's tile (empties included) on its occupied cells; empty on old
	 * selection cells the region no longer covers; unchanged everywhere else.
	 */
	INKFOLDTILEMAPEDITOR_API bool WouldTransformChange(const UPaperTileLayer* Layer, const FInkFoldTileSelection& OldSelection, const FInkFoldTileRegion& NewRegion, FIntPoint NewOrigin);

	/**
	 * Performs that replacement through the stroke: clears every old selection cell, then stamps the
	 * region (empty tiles included, so empties travel with the picture). Returns the number of cell
	 * writes that changed something (a cell cleared and re-stamped counts twice; informational only).
	 */
	INKFOLDTILEMAPEDITOR_API int32 ReplaceSelectionContent(FInkFoldStroke& Stroke, const UPaperTileLayer* Layer, const FInkFoldTileSelection& OldSelection, const FInkFoldTileRegion& NewRegion, FIntPoint NewOrigin);
}