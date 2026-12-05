// InkFold. All Rights Reserved.
//
// Phase F1: a captured rectangle of tiles (plus a mask saying which cells belong to it) that
// clipboard, floating paste and transforms operate on. Pure data and maths: no UObjects are touched
// except reading FPaperTileInfo values, nothing is written to any layer here, and nothing is saved.
//
// Flip and rotate move the cells AND transform each tile's flip flags (so the picture really turns),
// using the same flag tables Epic's brush rotation uses (handoff Section 9, [V] from EdModeTileMap.cpp).

#pragma once

#include "CoreMinimal.h"
#include "PaperTileLayer.h"   // FPaperTileInfo
#include "InkFoldTileSelection.h"
#include "UObject/UObjectGlobals.h"

class INKFOLDTILEMAPEDITOR_API FInkFoldTileRegion
{
public:
	int32 GetWidth() const { return Width; }
	int32 GetHeight() const { return Height; }

	/** Where the region's top-left cell was in the map when captured (for paste-in-place). */
	FIntPoint GetSourceOrigin() const { return SourceOrigin; }

	/** True if no cell belongs to the region. */
	bool IsEmpty() const { return NumOccupied == 0; }
	int32 NumCells() const { return NumOccupied; }

	/** Resizes to W x H with every cell empty and outside the region. */
	void Reset(int32 InWidth, int32 InHeight);

	bool InBounds(int32 X, int32 Y) const { return X >= 0 && Y >= 0 && X < Width && Y < Height; }
	bool IsOccupied(int32 X, int32 Y) const { return InBounds(X, Y) && Occupied[Y * Width + X]; }
	FPaperTileInfo Get(int32 X, int32 Y) const { return InBounds(X, Y) ? Cells[Y * Width + X] : FPaperTileInfo(); }

	/** Puts a tile (possibly empty) in the cell and marks the cell as part of the region. */
	void Set(int32 X, int32 Y, const FPaperTileInfo& Info);

	/** Captures the bounding box of the selection; cells outside the selection stay outside the region. */
	static FInkFoldTileRegion Capture(const FInkFoldTileSelection& Selection, TFunctionRef<FPaperTileInfo(int32, int32)> GetCell);

	void FlipHorizontal();
	void FlipVertical();
	void RotateCW();
	void RotateCCW();

	/** Reports the tile sets the cells reference so they stay alive while this region is the clipboard. */
	void AddReferencedObjects(FReferenceCollector& Collector);

private:
	void Rotate(bool bClockwise);

	int32 Width = 0;
	int32 Height = 0;
	int32 NumOccupied = 0;
	FIntPoint SourceOrigin = FIntPoint::ZeroValue;
	TArray<FPaperTileInfo> Cells;
	TArray<bool> Occupied;
};
