// InkFold. All Rights Reserved.

#include "InkFoldTileEdit.h"

#include "InkFoldStroke.h"
#include "InkFoldTileRegion.h"
#include "InkFoldTileSelection.h"
#include "PaperTileLayer.h"

int32 InkFoldTileEdit::ClearCells(FInkFoldStroke& Stroke, const UPaperTileLayer* Layer, const FInkFoldTileSelection& Selection)
{
	if (!Layer || Selection.IsEmpty())
	{
		return 0;
	}

	const FPaperTileInfo Empty;
	int32 NumChanged = 0;

	for (const FIntPoint& Cell : Selection.GetCells())
	{
		if (Stroke.SetCell(Cell.X, Cell.Y, Empty))
		{
			++NumChanged;
		}
	}
	return NumChanged;
}

int32 InkFoldTileEdit::StampRegion(FInkFoldStroke& Stroke, const FInkFoldTileRegion& Region, FIntPoint Origin, bool bWriteEmptyTiles)
{
	int32 NumChanged = 0;
	for (int32 Y = 0; Y < Region.GetHeight(); ++Y)
	{
		for (int32 X = 0; X < Region.GetWidth(); ++X)
		{
			if (!Region.IsOccupied(X, Y))
			{
				continue;
			}

			const FPaperTileInfo Tile = Region.Get(X, Y);
			if (!Tile.IsValid() && !bWriteEmptyTiles)
			{
				continue;
			}

			if (Stroke.SetCell(Origin.X + X, Origin.Y + Y, Tile))
			{
				++NumChanged;
			}
		}
	}
	return NumChanged;
}

bool InkFoldTileEdit::WouldStampChange(const UPaperTileLayer* Layer, const FInkFoldTileRegion& Region, FIntPoint Origin, bool bWriteEmptyTiles)
{
	if (!Layer)
	{
		return false;
	}

	for (int32 Y = 0; Y < Region.GetHeight(); ++Y)
	{
		for (int32 X = 0; X < Region.GetWidth(); ++X)
		{
			if (!Region.IsOccupied(X, Y))
			{
				continue;
			}

			const FPaperTileInfo Tile = Region.Get(X, Y);
			if (!Tile.IsValid() && !bWriteEmptyTiles)
			{
				continue;
			}

			const int32 MapX = Origin.X + X;
			const int32 MapY = Origin.Y + Y;
			if (Layer->InBounds(MapX, MapY) && Layer->GetCell(MapX, MapY) != Tile)
			{
				return true;
			}
		}
	}
	return false;
}

TArray<FIntPoint> InkFoldTileEdit::OccupiedCellsAt(const FInkFoldTileRegion& Region, FIntPoint Origin)
{
	TArray<FIntPoint> Out;
	Out.Reserve(Region.NumCells());
	for (int32 Y = 0; Y < Region.GetHeight(); ++Y)
	{
		for (int32 X = 0; X < Region.GetWidth(); ++X)
		{
			if (Region.IsOccupied(X, Y))
			{
				Out.Add(FIntPoint(Origin.X + X, Origin.Y + Y));
			}
		}
	}
	return Out;
}

//////////////////////////////////////////////////////////////////////////
// F4: transforms

void InkFoldTileEdit::ApplyTransform(FInkFoldTileRegion& Region, EInkFoldTransform Transform)
{
	switch (Transform)
	{
	case EInkFoldTransform::FlipHorizontal: Region.FlipHorizontal(); break;
	case EInkFoldTransform::FlipVertical:   Region.FlipVertical();   break;
	case EInkFoldTransform::RotateCW:       Region.RotateCW();       break;
	case EInkFoldTransform::RotateCCW:      Region.RotateCCW();      break;
	}
}

FIntPoint InkFoldTileEdit::TransformedOrigin(FIntPoint Origin, int32 OldW, int32 OldH, int32 NewW, int32 NewH)
{
	// Plain integer division truncates toward zero. Deliberate: CW and CCW are exact inverses and four
	// quarter turns are an identity (a floor would drift by one cell every two turns).
	return FIntPoint(
		Origin.X + (OldW - NewW) / 2,
		Origin.Y + (OldH - NewH) / 2);
}

bool InkFoldTileEdit::RegionFitsGrid(const FInkFoldTileRegion& Region, FIntPoint Origin, int32 GridW, int32 GridH)
{
	for (int32 Y = 0; Y < Region.GetHeight(); ++Y)
	{
		for (int32 X = 0; X < Region.GetWidth(); ++X)
		{
			if (!Region.IsOccupied(X, Y))
			{
				continue;
			}

			const int32 MapX = Origin.X + X;
			const int32 MapY = Origin.Y + Y;
			if (MapX < 0 || MapY < 0 || MapX >= GridW || MapY >= GridH)
			{
				return false;
			}
		}
	}
	return true;
}

bool InkFoldTileEdit::WouldTransformChange(const UPaperTileLayer* Layer, const FInkFoldTileSelection& OldSelection, const FInkFoldTileRegion& NewRegion, FIntPoint NewOrigin)
{
	if (!Layer)
	{
		return false;
	}

	// Cells that receive the region's content (empties included).
	for (int32 Y = 0; Y < NewRegion.GetHeight(); ++Y)
	{
		for (int32 X = 0; X < NewRegion.GetWidth(); ++X)
		{
			if (!NewRegion.IsOccupied(X, Y))
			{
				continue;
			}

			const int32 MapX = NewOrigin.X + X;
			const int32 MapY = NewOrigin.Y + Y;
			if (Layer->InBounds(MapX, MapY) && Layer->GetCell(MapX, MapY) != NewRegion.Get(X, Y))
			{
				return true;
			}
		}
	}

	// Old selection cells the region no longer covers become empty.
	for (const FIntPoint& Cell : OldSelection.GetCells())
	{
		const bool bCovered = NewRegion.IsOccupied(Cell.X - NewOrigin.X, Cell.Y - NewOrigin.Y);
		if (!bCovered && Layer->InBounds(Cell.X, Cell.Y) && Layer->GetCell(Cell.X, Cell.Y).IsValid())
		{
			return true;
		}
	}
	return false;
}

int32 InkFoldTileEdit::ReplaceSelectionContent(FInkFoldStroke& Stroke, const UPaperTileLayer* Layer, const FInkFoldTileSelection& OldSelection, const FInkFoldTileRegion& NewRegion, FIntPoint NewOrigin)
{
	int32 NumChanged = ClearCells(Stroke, Layer, OldSelection);
	NumChanged += StampRegion(Stroke, NewRegion, NewOrigin, /*bWriteEmptyTiles=*/ true);
	return NumChanged;
}