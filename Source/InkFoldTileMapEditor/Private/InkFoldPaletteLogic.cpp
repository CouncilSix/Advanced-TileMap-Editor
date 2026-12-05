// InkFold. All Rights Reserved.

#include "InkFoldPaletteLogic.h"

#include "InkFoldEditorState.h"   // FInkFoldBrush
#include "PaperTileSet.h"

bool InkFoldPalette::DeriveSelection(const TArray<int32>& Indices, int32 Width, int32 Height, int32 CountX, int32 CountY, FIntPoint& OutTopLeft, FIntPoint& OutDimensions)
{
	if (Width <= 0 || Height <= 0 || CountX <= 0 || CountY <= 0 || Indices.Num() != Width * Height)
	{
		return false;
	}

	const int32 First = Indices[0];
	if (First < 0 || First >= CountX * CountY)
	{
		return false;
	}

	const int32 TopLeftX = First % CountX;
	const int32 TopLeftY = First / CountX;
	if (TopLeftX + Width > CountX || TopLeftY + Height > CountY)
	{
		return false;
	}

	for (int32 Y = 0; Y < Height; ++Y)
	{
		for (int32 X = 0; X < Width; ++X)
		{
			const int32 Expected = (TopLeftX + X) + (TopLeftY + Y) * CountX;
			if (Indices[Y * Width + X] != Expected)
			{
				return false;
			}
		}
	}

	OutTopLeft = FIntPoint(TopLeftX, TopLeftY);
	OutDimensions = FIntPoint(Width, Height);
	return true;
}

bool InkFoldPalette::DeriveSelectionForBrush(const FInkFoldBrush& Brush, const UPaperTileSet* TileSet, FIntPoint& OutTopLeft, FIntPoint& OutDimensions)
{
	if (!TileSet || !Brush.IsValid())
	{
		return false;
	}

	TArray<int32> Indices;
	Indices.Reserve(Brush.Cells.Num());
	for (const FPaperTileInfo& Cell : Brush.Cells)
	{
		const bool bFromThisSet = Cell.IsValid() && Cell.TileSet.Get() == TileSet;
		Indices.Add(bFromThisSet ? Cell.GetTileIndex() : INDEX_NONE);
	}

	return DeriveSelection(Indices, Brush.Width, Brush.Height, TileSet->GetTileCountX(), TileSet->GetTileCountY(), OutTopLeft, OutDimensions);
}
