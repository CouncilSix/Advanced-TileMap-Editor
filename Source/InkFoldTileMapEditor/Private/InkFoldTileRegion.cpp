// InkFold. All Rights Reserved.

#include "InkFoldTileRegion.h"

void FInkFoldTileRegion::Reset(int32 InWidth, int32 InHeight)
{
	Width = FMath::Max(0, InWidth);
	Height = FMath::Max(0, InHeight);
	NumOccupied = 0;
	SourceOrigin = FIntPoint::ZeroValue;
	Cells.Init(FPaperTileInfo(), Width * Height);
	Occupied.Init(false, Width * Height);
}

void FInkFoldTileRegion::Set(int32 X, int32 Y, const FPaperTileInfo& Info)
{
	if (!InBounds(X, Y))
	{
		return;
	}

	const int32 Index = Y * Width + X;
	if (!Occupied[Index])
	{
		Occupied[Index] = true;
		++NumOccupied;
	}
	Cells[Index] = Info;
}

FInkFoldTileRegion FInkFoldTileRegion::Capture(const FInkFoldTileSelection& Selection, TFunctionRef<FPaperTileInfo(int32, int32)> GetCell)
{
	FInkFoldTileRegion Region;

	FIntRect Bounds;
	if (!Selection.GetBounds(Bounds))
	{
		return Region;
	}

	Region.Reset(Bounds.Width(), Bounds.Height());
	Region.SourceOrigin = Bounds.Min;

	for (int32 Y = Bounds.Min.Y; Y < Bounds.Max.Y; ++Y)
	{
		for (int32 X = Bounds.Min.X; X < Bounds.Max.X; ++X)
		{
			if (Selection.Contains(X, Y))
			{
				Region.Set(X - Bounds.Min.X, Y - Bounds.Min.Y, GetCell(X, Y));
			}
		}
	}
	return Region;
}

void FInkFoldTileRegion::FlipHorizontal()
{
	for (int32 Y = 0; Y < Height; ++Y)
	{
		for (int32 X = 0; X < Width / 2; ++X)
		{
			const int32 Left = Y * Width + X;
			const int32 Right = Y * Width + (Width - 1 - X);
			Swap(Cells[Left], Cells[Right]);
			const bool bLeftOccupied = Occupied[Left];
			Occupied[Left] = Occupied[Right];
			Occupied[Right] = bLeftOccupied;
		}
	}

	// The picture inside each tile flips too. ToggleFlag ignores empty cells.
	for (FPaperTileInfo& Cell : Cells)
	{
		Cell.ToggleFlag(EPaperTileFlags::FlipHorizontal);
	}
}

void FInkFoldTileRegion::FlipVertical()
{
	for (int32 Y = 0; Y < Height / 2; ++Y)
	{
		for (int32 X = 0; X < Width; ++X)
		{
			const int32 Top = Y * Width + X;
			const int32 Bottom = (Height - 1 - Y) * Width + X;
			Swap(Cells[Top], Cells[Bottom]);
			const bool bTopOccupied = Occupied[Top];
			Occupied[Top] = Occupied[Bottom];
			Occupied[Bottom] = bTopOccupied;
		}
	}

	for (FPaperTileInfo& Cell : Cells)
	{
		Cell.ToggleFlag(EPaperTileFlags::FlipVertical);
	}
}

void FInkFoldTileRegion::RotateCW()
{
	Rotate(/*bClockwise=*/ true);
}

void FInkFoldTileRegion::RotateCCW()
{
	Rotate(/*bClockwise=*/ false);
}

void FInkFoldTileRegion::AddReferencedObjects(FReferenceCollector& Collector)
{
	for (FPaperTileInfo& Cell : Cells)
	{
		Collector.AddReferencedObject(Cell.TileSet);
	}
}

void FInkFoldTileRegion::Rotate(bool bClockwise)
{
	// Flag index (H=4, V=2, D=1) after a quarter turn. Same tables as Epic's brush rotation.
	static const uint8 ClockwiseFlags[8] = { 5, 4, 1, 0, 7, 6, 3, 2 };
	static const uint8 CounterclockwiseFlags[8] = { 3, 2, 7, 6, 1, 0, 5, 4 };
	const uint8* FlagTable = bClockwise ? ClockwiseFlags : CounterclockwiseFlags;

	const int32 OldWidth = Width;
	const int32 OldHeight = Height;
	const int32 NewWidth = OldHeight;
	const int32 NewHeight = OldWidth;

	TArray<FPaperTileInfo> NewCells;
	TArray<bool> NewOccupied;
	NewCells.Init(FPaperTileInfo(), NewWidth * NewHeight);
	NewOccupied.Init(false, NewWidth * NewHeight);

	for (int32 NewY = 0; NewY < NewHeight; ++NewY)
	{
		for (int32 NewX = 0; NewX < NewWidth; ++NewX)
		{
			const int32 OldX = bClockwise ? NewY : (OldWidth - 1 - NewY);
			const int32 OldY = bClockwise ? (OldHeight - 1 - NewX) : NewX;
			const int32 OldIndex = OldY * OldWidth + OldX;
			const int32 NewIndex = NewY * NewWidth + NewX;

			FPaperTileInfo Cell = Cells[OldIndex];
			if (Cell.IsValid())
			{
				Cell.SetFlagsAsIndex(FlagTable[Cell.GetFlagsAsIndex()]);
			}
			NewCells[NewIndex] = Cell;
			NewOccupied[NewIndex] = Occupied[OldIndex];
		}
	}

	Cells = MoveTemp(NewCells);
	Occupied = MoveTemp(NewOccupied);
	Width = NewWidth;
	Height = NewHeight;
}
