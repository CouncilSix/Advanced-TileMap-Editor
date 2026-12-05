// InkFold. All Rights Reserved.
//
// Persistent tile selection (a bit mask over the map grid) plus the Magic Wand matching helpers.
// Editor-transient: never serialised into a tile map asset. It IS serialisable into the undo
// buffer (D7): UInkFoldSelectionState calls Serialize() from its own Serialize while transacting.

#pragma once

#include "CoreMinimal.h"
#include "Containers/BitArray.h"
#include "UObject/Object.h"
#include "PaperTileLayer.h" // FPaperTileInfo

/** How a new shape combines with the existing selection (Shift = Add, Alt = Subtract, Ctrl = Intersect). */
enum class EInkFoldSelectionOp : uint8
{
	Replace,
	Add,
	Subtract,
	Intersect
};

class INKFOLDTILEMAPEDITOR_API FInkFoldTileSelection
{
public:
	FInkFoldTileSelection() = default;
	FInkFoldTileSelection(int32 InWidth, int32 InHeight) { Reset(InWidth, InHeight); }

	/** Resizes to the given grid and clears the selection. */
	void Reset(int32 InWidth, int32 InHeight);
	void Clear();

	int32 GetWidth() const { return Width; }
	int32 GetHeight() const { return Height; }
	bool IsEmpty() const { return NumSelected == 0; }
	int32 Num() const { return NumSelected; }

	bool Contains(int32 X, int32 Y) const;

	/** Combines a set of cells with the selection. Cells outside the grid are ignored. */
	void Apply(const TArray<FIntPoint>& Cells, EInkFoldSelectionOp Op);

	/** Convenience: combines the rectangle with opposite corners A and B (inclusive). */
	void ApplyRect(FIntPoint A, FIntPoint B, EInkFoldSelectionOp Op);

	/** Bounds of the selected cells (Min inclusive, Max exclusive). Returns false if empty. */
	bool GetBounds(FIntRect& OutBounds) const;

	/** Selected cells in row-major order. */
	TArray<FIntPoint> GetCells() const;

	/** Flips every cell. */
	void Invert();
	/** Selects every cell in the grid. */
	void SelectAll();
	/** True if this mask matches a W x H grid (stale-mask guard after map resizes). */
	bool IsCompatibleWith(int32 InWidth, int32 InHeight) const { return Width == InWidth && Height == InHeight; }

	/** D7: reads/writes width, height and bits (used by the undo buffer). A loaded mask is re-counted and sanity checked. */
	void Serialize(FArchive& Ar);
	friend FArchive& operator<<(FArchive& Ar, FInkFoldTileSelection& Selection)
	{
		Selection.Serialize(Ar);
		return Ar;
	}

	/** D7: identical grid size and identical bits. EditSelection uses this to detect "nothing changed". */
	bool operator==(const FInkFoldTileSelection& Other) const;
	bool operator!=(const FInkFoldTileSelection& Other) const { return !(*this == Other); }

private:
	int32 Index(int32 X, int32 Y) const { return Y * Width + X; }
	bool InBounds(int32 X, int32 Y) const { return X >= 0 && Y >= 0 && X < Width && Y < Height; }
	void Recount();

	int32 Width = 0;
	int32 Height = 0;
	int32 NumSelected = 0;
	TBitArray<> Bits;
};

namespace InkFoldTileSelect
{
	/** Same rule as Epic's flood fill: equal tiles match, and two empty cells match. */
	INKFOLDTILEMAPEDITOR_API bool TilesMatch(const FPaperTileInfo& A, const FPaperTileInfo& B);

	/** Magic Wand, contiguous mode: 4-connected cells matching the seed cell. Row-major result. */
	INKFOLDTILEMAPEDITOR_API TArray<FIntPoint> ContiguousMatching(int32 Width, int32 Height, TFunctionRef<FPaperTileInfo(int32, int32)> GetCell, FIntPoint Seed);

	/** Magic Wand, global mode: every cell in the grid matching the seed cell. Row-major result. */
	INKFOLDTILEMAPEDITOR_API TArray<FIntPoint> AllMatching(int32 Width, int32 Height, TFunctionRef<FPaperTileInfo(int32, int32)> GetCell, FIntPoint Seed);
}