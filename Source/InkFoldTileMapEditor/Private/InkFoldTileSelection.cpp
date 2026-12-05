// InkFold. All Rights Reserved.

#include "InkFoldTileSelection.h"

void FInkFoldTileSelection::Reset(int32 InWidth, int32 InHeight)
{
	Width = FMath::Max(0, InWidth);
	Height = FMath::Max(0, InHeight);
	Bits.Init(false, Width * Height);
	NumSelected = 0;
}

void FInkFoldTileSelection::Clear()
{
	Bits.Init(false, Width * Height);
	NumSelected = 0;
}

bool FInkFoldTileSelection::Contains(int32 X, int32 Y) const
{
	return InBounds(X, Y) && Bits[Index(X, Y)];
}

void FInkFoldTileSelection::Recount()
{
	NumSelected = 0;
	for (int32 i = 0; i < Bits.Num(); ++i)
	{
		if (Bits[i])
		{
			++NumSelected;
		}
	}
}

void FInkFoldTileSelection::Apply(const TArray<FIntPoint>& Cells, EInkFoldSelectionOp Op)
{
	if (Op == EInkFoldSelectionOp::Replace)
	{
		Clear();
		Op = EInkFoldSelectionOp::Add;
	}

	if (Op == EInkFoldSelectionOp::Intersect)
	{
		TBitArray<> Mask;
		Mask.Init(false, Width * Height);
		for (const FIntPoint& P : Cells)
		{
			if (InBounds(P.X, P.Y))
			{
				Mask[Index(P.X, P.Y)] = true;
			}
		}
		for (int32 i = 0; i < Bits.Num(); ++i)
		{
			Bits[i] = Bits[i] && Mask[i];
		}
	}
	else
	{
		const bool bValue = (Op == EInkFoldSelectionOp::Add);
		for (const FIntPoint& P : Cells)
		{
			if (InBounds(P.X, P.Y))
			{
				Bits[Index(P.X, P.Y)] = bValue;
			}
		}
	}

	Recount();
}

void FInkFoldTileSelection::ApplyRect(FIntPoint A, FIntPoint B, EInkFoldSelectionOp Op)
{
	const int32 MinX = FMath::Max(0, FMath::Min(A.X, B.X));
	const int32 MinY = FMath::Max(0, FMath::Min(A.Y, B.Y));
	const int32 MaxX = FMath::Min(Width - 1, FMath::Max(A.X, B.X));
	const int32 MaxY = FMath::Min(Height - 1, FMath::Max(A.Y, B.Y));

	TArray<FIntPoint> Cells;
	for (int32 Y = MinY; Y <= MaxY; ++Y)
	{
		for (int32 X = MinX; X <= MaxX; ++X)
		{
			Cells.Add(FIntPoint(X, Y));
		}
	}
	Apply(Cells, Op);
}

bool FInkFoldTileSelection::GetBounds(FIntRect& OutBounds) const
{
	if (NumSelected == 0)
	{
		return false;
	}

	int32 MinX = MAX_int32, MinY = MAX_int32, MaxX = MIN_int32, MaxY = MIN_int32;
	for (int32 Y = 0; Y < Height; ++Y)
	{
		for (int32 X = 0; X < Width; ++X)
		{
			if (Bits[Index(X, Y)])
			{
				MinX = FMath::Min(MinX, X);
				MinY = FMath::Min(MinY, Y);
				MaxX = FMath::Max(MaxX, X);
				MaxY = FMath::Max(MaxY, Y);
			}
		}
	}

	OutBounds = FIntRect(MinX, MinY, MaxX + 1, MaxY + 1);
	return true;
}

TArray<FIntPoint> FInkFoldTileSelection::GetCells() const
{
	TArray<FIntPoint> Out;
	Out.Reserve(NumSelected);
	for (int32 Y = 0; Y < Height; ++Y)
	{
		for (int32 X = 0; X < Width; ++X)
		{
			if (Bits[Index(X, Y)])
			{
				Out.Add(FIntPoint(X, Y));
			}
		}
	}
	return Out;
}

void FInkFoldTileSelection::Invert()
{
	for (int32 i = 0; i < Bits.Num(); ++i)
	{
		Bits[i] = !Bits[i];
	}
	NumSelected = Width * Height - NumSelected;
}

void FInkFoldTileSelection::SelectAll()
{
	Bits.Init(true, Width * Height);
	NumSelected = Width * Height;
}

void FInkFoldTileSelection::Serialize(FArchive& Ar)
{
	Ar << Width << Height << Bits;

	if (Ar.IsLoading())
	{
		// Never trust loaded sizes: a mismatch becomes an empty, consistent mask.
		if (Width < 0 || Height < 0 || Bits.Num() != Width * Height)
		{
			Reset(FMath::Max(0, Width), FMath::Max(0, Height));
		}
		else
		{
			Recount();
		}
	}
}

bool FInkFoldTileSelection::operator==(const FInkFoldTileSelection& Other) const
{
	if (Width != Other.Width || Height != Other.Height || NumSelected != Other.NumSelected || Bits.Num() != Other.Bits.Num())
	{
		return false;
	}
	for (int32 i = 0; i < Bits.Num(); ++i)
	{
		if (static_cast<bool>(Bits[i]) != static_cast<bool>(Other.Bits[i]))
		{
			return false;
		}
	}
	return true;
}

bool InkFoldTileSelect::TilesMatch(const FPaperTileInfo& A, const FPaperTileInfo& B)
{
	return (A == B) || (!A.IsValid() && !B.IsValid());
}

TArray<FIntPoint> InkFoldTileSelect::ContiguousMatching(int32 Width, int32 Height, TFunctionRef<FPaperTileInfo(int32, int32)> GetCell, FIntPoint Seed)
{
	TArray<FIntPoint> Out;
	if (Seed.X < 0 || Seed.Y < 0 || Seed.X >= Width || Seed.Y >= Height)
	{
		return Out;
	}

	const FPaperTileInfo Target = GetCell(Seed.X, Seed.Y);

	TBitArray<> Visited;
	Visited.Init(false, Width * Height);

	TArray<FIntPoint> Stack;
	Stack.Add(Seed);
	Visited[Seed.Y * Width + Seed.X] = true;

	while (Stack.Num() > 0)
	{
		const FIntPoint P = Stack.Pop(EAllowShrinking::No);
		Out.Add(P);

		static const FIntPoint Offsets[4] = { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) };
		for (const FIntPoint& Offset : Offsets)
		{
			const int32 NX = P.X + Offset.X;
			const int32 NY = P.Y + Offset.Y;
			if (NX < 0 || NY < 0 || NX >= Width || NY >= Height || Visited[NY * Width + NX])
			{
				continue;
			}
			if (TilesMatch(GetCell(NX, NY), Target))
			{
				Visited[NY * Width + NX] = true;
				Stack.Add(FIntPoint(NX, NY));
			}
		}
	}

	Out.Sort([](const FIntPoint& L, const FIntPoint& R) { return (L.Y != R.Y) ? (L.Y < R.Y) : (L.X < R.X); });
	return Out;
}

TArray<FIntPoint> InkFoldTileSelect::AllMatching(int32 Width, int32 Height, TFunctionRef<FPaperTileInfo(int32, int32)> GetCell, FIntPoint Seed)
{
	TArray<FIntPoint> Out;
	if (Seed.X < 0 || Seed.Y < 0 || Seed.X >= Width || Seed.Y >= Height)
	{
		return Out;
	}

	const FPaperTileInfo Target = GetCell(Seed.X, Seed.Y);
	for (int32 Y = 0; Y < Height; ++Y)
	{
		for (int32 X = 0; X < Width; ++X)
		{
			if (TilesMatch(GetCell(X, Y), Target))
			{
				Out.Add(FIntPoint(X, Y));
			}
		}
	}
	return Out;
}
