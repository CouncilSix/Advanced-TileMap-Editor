// InkFold. All Rights Reserved.

#include "InkFoldTileShapes.h"

namespace
{
	void Normalize(FIntPoint A, FIntPoint B, FIntPoint& OutMin, FIntPoint& OutMax)
	{
		OutMin = FIntPoint(FMath::Min(A.X, B.X), FMath::Min(A.Y, B.Y));
		OutMax = FIntPoint(FMath::Max(A.X, B.X), FMath::Max(A.Y, B.Y));
	}

	/** -1 for negative, +1 for zero or positive (a zero delta keeps the "forward" direction). */
	int32 SignOrPositive(int32 Value)
	{
		return Value < 0 ? -1 : 1;
	}
}

TArray<FIntPoint> InkFoldTileShapes::Line(FIntPoint A, FIntPoint B)
{
	TArray<FIntPoint> Out;

	int32 X = A.X;
	int32 Y = A.Y;
	const int32 DX = FMath::Abs(B.X - A.X);
	const int32 SX = (A.X < B.X) ? 1 : -1;
	const int32 DY = -FMath::Abs(B.Y - A.Y);
	const int32 SY = (A.Y < B.Y) ? 1 : -1;
	int32 Err = DX + DY;

	for (;;)
	{
		Out.Add(FIntPoint(X, Y));
		if (X == B.X && Y == B.Y)
		{
			break;
		}

		const int32 E2 = 2 * Err;
		if (E2 >= DY)
		{
			Err += DY;
			X += SX;
		}
		if (E2 <= DX)
		{
			Err += DX;
			Y += SY;
		}
	}

	return Out;
}

TArray<FIntPoint> InkFoldTileShapes::RectangleFilled(FIntPoint A, FIntPoint B)
{
	FIntPoint Min, Max;
	Normalize(A, B, Min, Max);

	TArray<FIntPoint> Out;
	Out.Reserve((Max.X - Min.X + 1) * (Max.Y - Min.Y + 1));
	for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
	{
		for (int32 X = Min.X; X <= Max.X; ++X)
		{
			Out.Add(FIntPoint(X, Y));
		}
	}
	return Out;
}

TArray<FIntPoint> InkFoldTileShapes::RectangleOutline(FIntPoint A, FIntPoint B)
{
	FIntPoint Min, Max;
	Normalize(A, B, Min, Max);

	TArray<FIntPoint> Out;
	for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
	{
		for (int32 X = Min.X; X <= Max.X; ++X)
		{
			if (X == Min.X || X == Max.X || Y == Min.Y || Y == Max.Y)
			{
				Out.Add(FIntPoint(X, Y));
			}
		}
	}
	return Out;
}

TArray<FIntPoint> InkFoldTileShapes::EllipseFilled(FIntPoint A, FIntPoint B)
{
	FIntPoint Min, Max;
	Normalize(A, B, Min, Max);

	const double Rx = (Max.X - Min.X + 1) * 0.5;
	const double Ry = (Max.Y - Min.Y + 1) * 0.5;
	const double Cx = Min.X + Rx;
	const double Cy = Min.Y + Ry;

	TArray<FIntPoint> Out;
	for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
	{
		for (int32 X = Min.X; X <= Max.X; ++X)
		{
			const double Dx = (X + 0.5 - Cx) / Rx;
			const double Dy = (Y + 0.5 - Cy) / Ry;
			if (Dx * Dx + Dy * Dy <= 1.0 + 1e-9)
			{
				Out.Add(FIntPoint(X, Y));
			}
		}
	}
	return Out;
}

TArray<FIntPoint> InkFoldTileShapes::EllipseOutline(FIntPoint A, FIntPoint B)
{
	FIntPoint Min, Max;
	Normalize(A, B, Min, Max);

	const int32 W = Max.X - Min.X + 1;
	const int32 H = Max.Y - Min.Y + 1;

	TArray<bool> Inside;
	Inside.Init(false, W * H);

	const TArray<FIntPoint> Filled = EllipseFilled(A, B);
	for (const FIntPoint& P : Filled)
	{
		Inside[(P.Y - Min.Y) * W + (P.X - Min.X)] = true;
	}

	auto IsInside = [&](int32 X, int32 Y)
	{
		return X >= Min.X && X <= Max.X && Y >= Min.Y && Y <= Max.Y && Inside[(Y - Min.Y) * W + (X - Min.X)];
	};

	TArray<FIntPoint> Out;
	for (const FIntPoint& P : Filled)
	{
		if (!IsInside(P.X - 1, P.Y) || !IsInside(P.X + 1, P.Y) || !IsInside(P.X, P.Y - 1) || !IsInside(P.X, P.Y + 1))
		{
			Out.Add(P);
		}
	}
	return Out;
}

//////////////////////////////////////////////////////////////////////////
// Drag modifiers (Phase E1)

FIntPoint InkFoldTileShapes::ConstrainSquare(FIntPoint Anchor, FIntPoint Cursor)
{
	const int32 DX = Cursor.X - Anchor.X;
	const int32 DY = Cursor.Y - Anchor.Y;
	const int32 Side = FMath::Max(FMath::Abs(DX), FMath::Abs(DY));
	return FIntPoint(Anchor.X + SignOrPositive(DX) * Side, Anchor.Y + SignOrPositive(DY) * Side);
}

FIntPoint InkFoldTileShapes::Constrain45(FIntPoint Anchor, FIntPoint Cursor)
{
	const int32 DX = Cursor.X - Anchor.X;
	const int32 DY = Cursor.Y - Anchor.Y;
	const int32 AX = FMath::Abs(DX);
	const int32 AY = FMath::Abs(DY);

	if (2 * AY < AX)
	{
		return FIntPoint(Cursor.X, Anchor.Y);   // horizontal
	}
	if (2 * AX < AY)
	{
		return FIntPoint(Anchor.X, Cursor.Y);   // vertical
	}

	const int32 Length = FMath::Max(AX, AY);     // diagonal
	return FIntPoint(Anchor.X + SignOrPositive(DX) * Length, Anchor.Y + SignOrPositive(DY) * Length);
}

void InkFoldTileShapes::FromCentre(FIntPoint Centre, FIntPoint Cursor, FIntPoint& OutA, FIntPoint& OutB)
{
	const int32 ExtentX = FMath::Abs(Cursor.X - Centre.X);
	const int32 ExtentY = FMath::Abs(Cursor.Y - Centre.Y);
	OutA = FIntPoint(Centre.X - ExtentX, Centre.Y - ExtentY);
	OutB = FIntPoint(Centre.X + ExtentX, Centre.Y + ExtentY);
}

void InkFoldTileShapes::ResolveDragBox(FIntPoint Anchor, FIntPoint Cursor, bool bConstrain, bool bFromCentre, FIntPoint& OutA, FIntPoint& OutB)
{
	const FIntPoint Target = bConstrain ? ConstrainSquare(Anchor, Cursor) : Cursor;
	if (bFromCentre)
	{
		FromCentre(Anchor, Target, OutA, OutB);
	}
	else
	{
		OutA = Anchor;
		OutB = Target;
	}
}

void InkFoldTileShapes::ResolveLineEnds(FIntPoint Anchor, FIntPoint Cursor, bool bConstrain, bool bFromCentre, FIntPoint& OutA, FIntPoint& OutB)
{
	const FIntPoint Target = bConstrain ? Constrain45(Anchor, Cursor) : Cursor;
	if (bFromCentre)
	{
		// Anchor is the midpoint: mirror the target about it.
		OutA = FIntPoint(2 * Anchor.X - Target.X, 2 * Anchor.Y - Target.Y);
		OutB = Target;
	}
	else
	{
		OutA = Anchor;
		OutB = Target;
	}
}
