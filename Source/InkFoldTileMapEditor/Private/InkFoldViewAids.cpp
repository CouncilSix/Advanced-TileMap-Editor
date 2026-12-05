// InkFold. All Rights Reserved.

#include "InkFoldViewAids.h"

#include "InkFoldTileSelection.h"

//////////////////////////////////////////////////////////////////////////
// H2a: guides

int32 InkFoldGuides::ClampSpacing(int32 Spacing)
{
	return FMath::Clamp(Spacing, MinSpacing, MaxSpacing);
}

TArray<int32> InkFoldGuides::LinePositions(int32 Extent, int32 Spacing)
{
	TArray<int32> Out;
	if (Extent <= 0)
	{
		return Out;
	}

	const int32 Step = ClampSpacing(Spacing);
	Out.Reserve(Extent / Step + 1);
	for (int32 Position = 0; Position <= Extent; Position += Step)
	{
		Out.Add(Position);
	}
	return Out;
}

//////////////////////////////////////////////////////////////////////////
// H2b: framing

FIntRect InkFoldFrame::RectForMap(int32 MapWidth, int32 MapHeight)
{
	return FIntRect(0, 0, FMath::Max(0, MapWidth), FMath::Max(0, MapHeight));
}

bool InkFoldFrame::RectForSelection(const FInkFoldTileSelection& Selection, int32 MapWidth, int32 MapHeight, FIntRect& OutRect)
{
	if (Selection.IsEmpty() || !Selection.IsCompatibleWith(MapWidth, MapHeight))
	{
		return false;
	}
	return Selection.GetBounds(OutRect);
}

//////////////////////////////////////////////////////////////////////////
// H2c: reference image

float InkFoldReference::ClampOpacity(float Opacity)
{
	return FMath::Clamp(Opacity, 0.0f, 1.0f);
}

float InkFoldReference::ClampScale(float Scale)
{
	return FMath::Clamp(Scale, MinScale, MaxScale);
}

InkFoldReference::FTileRect InkFoldReference::ComputeTileRect(int32 TexWidth, int32 TexHeight, int32 TileWidth, int32 TileHeight, float OffsetX, float OffsetY, float Scale)
{
	const float TileW = static_cast<float>(FMath::Max(1, TileWidth));
	const float TileH = static_cast<float>(FMath::Max(1, TileHeight));
	const float S = ClampScale(Scale);

	FTileRect Rect;
	Rect.X = OffsetX / TileW;
	Rect.Y = OffsetY / TileH;
	Rect.Width = static_cast<float>(FMath::Max(0, TexWidth)) * S / TileW;
	Rect.Height = static_cast<float>(FMath::Max(0, TexHeight)) * S / TileH;
	return Rect;
}

float InkFoldReference::FitScale(int32 TexWidth, int32 TexHeight, int32 MapPixelWidth, int32 MapPixelHeight)
{
	if (TexWidth <= 0 || TexHeight <= 0 || MapPixelWidth <= 0 || MapPixelHeight <= 0)
	{
		return 1.0f;
	}
	return ClampScale(FMath::Min(static_cast<float>(MapPixelWidth) / TexWidth, static_cast<float>(MapPixelHeight) / TexHeight));
}
