// InkFold. All Rights Reserved.

#include "InkFoldIcons.h"

namespace
{
	using namespace InkFoldIcons;

	const FIconSpec GIconSpecs[] = {
		// Tools (32 @2x)
		{ TEXT("Paint"),         TEXT("SelectPaintTool"),          EIconGroup::Tool, 16, true },
		{ TEXT("Erase"),         TEXT("SelectEraseTool"),          EIconGroup::Tool, 16, true },
		{ TEXT("Fill"),          TEXT("SelectFillTool"),           EIconGroup::Tool, 16, true },
		{ TEXT("Pick"),          TEXT("SelectEyeDropperTool"),     EIconGroup::Tool, 16, true },
		{ TEXT("Move"),          TEXT("SelectMoveTool"),           EIconGroup::Tool, 16, true },
		{ TEXT("MarqueeRect"),   TEXT("SelectMarqueeRectTool"),    EIconGroup::Tool, 16, true },
		{ TEXT("MarqueeEllipse"),TEXT("SelectMarqueeEllipseTool"), EIconGroup::Tool, 16, true },
		{ TEXT("Wand"),          TEXT("SelectWandTool"),           EIconGroup::Tool, 16, true },
		{ TEXT("Line"),          TEXT("SelectLineTool"),           EIconGroup::Tool, 16, true },
		{ TEXT("Rectangle"),     TEXT("SelectRectangleTool"),      EIconGroup::Tool, 16, true },
		{ TEXT("Oval"),          TEXT("SelectOvalTool"),           EIconGroup::Tool, 16, true },

		// Layer state (both states of each pair)
		{ TEXT("LayerVisible"),  nullptr, EIconGroup::LayerState, 16, false },
		{ TEXT("LayerHidden"),   nullptr, EIconGroup::LayerState, 16, false },
		{ TEXT("LayerLocked"),   nullptr, EIconGroup::LayerState, 16, false },
		{ TEXT("LayerUnlocked"), nullptr, EIconGroup::LayerState, 16, false },

		// Layer actions
		{ TEXT("LayerAdd"),       nullptr, EIconGroup::LayerAction, 16, false },
		{ TEXT("LayerDuplicate"), nullptr, EIconGroup::LayerAction, 16, false },
		{ TEXT("LayerDelete"),    nullptr, EIconGroup::LayerAction, 16, false },
		{ TEXT("LayerUp"),        nullptr, EIconGroup::LayerAction, 16, false },
		{ TEXT("LayerDown"),      nullptr, EIconGroup::LayerAction, 16, false },
		{ TEXT("LayerRename"),    nullptr, EIconGroup::LayerAction, 16, false },
		{ TEXT("DimLayers"),      nullptr, EIconGroup::LayerAction, 16, false },

		// Selection combine options
		{ TEXT("OpReplace"),   nullptr, EIconGroup::SelectionOp, 16, false },
		{ TEXT("OpAdd"),       nullptr, EIconGroup::SelectionOp, 16, false },
		{ TEXT("OpSubtract"),  nullptr, EIconGroup::SelectionOp, 16, false },
		{ TEXT("OpIntersect"), nullptr, EIconGroup::SelectionOp, 16, false },

		// Shape fill: one icon per tool and state (user-stated: four, not two shared)
		{ TEXT("RectFilled"),  nullptr, EIconGroup::ShapeFill, 16, false },
		{ TEXT("RectOutline"), nullptr, EIconGroup::ShapeFill, 16, false },
		{ TEXT("OvalFilled"),  nullptr, EIconGroup::ShapeFill, 16, false },
		{ TEXT("OvalOutline"), nullptr, EIconGroup::ShapeFill, 16, false },

		// Transform
		{ TEXT("FlipH"),     nullptr, EIconGroup::Transform, 16, false },
		{ TEXT("FlipV"),     nullptr, EIconGroup::Transform, 16, false },
		{ TEXT("RotateCW"),  nullptr, EIconGroup::Transform, 16, false },
		{ TEXT("RotateCCW"), nullptr, EIconGroup::Transform, 16, false },

		// Marker
		{ TEXT("TileTag"), nullptr, EIconGroup::Marker, 8, false },
	};
}

TArrayView<const InkFoldIcons::FIconSpec> InkFoldIcons::GetIconSpecs()
{
	return TArrayView<const FIconSpec>(GIconSpecs);
}

const InkFoldIcons::FIconSpec* InkFoldIcons::FindSpec(const TCHAR* Id)
{
	if (!Id)
	{
		return nullptr;
	}
	for (const FIconSpec& Spec : GIconSpecs)
	{
		if (FCString::Strcmp(Spec.Id, Id) == 0)
		{
			return &Spec;
		}
	}
	return nullptr;
}

FString InkFoldIcons::BrushNameFor(const FIconSpec& Spec)
{
	if (Spec.CommandName)
	{
		return FString(CommandsContextName) + TEXT(".") + Spec.CommandName;
	}
	return FString(IconBrushPrefix) + Spec.Id;
}

FString InkFoldIcons::FileStemFor(const FIconSpec& Spec)
{
	return FString(TEXT("Icons/InkFold_")) + Spec.Id;
}

InkFoldIcons::EIconSource InkFoldIcons::ChooseSource(bool bIconSetHasTexture, bool bPngExists, bool bSvgExists)
{
	if (bIconSetHasTexture) { return EIconSource::IconSet; }
	if (bPngExists)         { return EIconSource::Png; }
	if (bSvgExists)         { return EIconSource::Svg; }
	return EIconSource::None;
}

bool InkFoldIcons::ReadPngSize(TArrayView<const uint8> Bytes, FIntPoint& OutSize)
{
	static const uint8 Signature[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
	if (Bytes.Num() < 24 || FMemory::Memcmp(Bytes.GetData(), Signature, 8) != 0)
	{
		return false;
	}
	if (Bytes[12] != 'I' || Bytes[13] != 'H' || Bytes[14] != 'D' || Bytes[15] != 'R')
	{
		return false;
	}

	auto ReadBigEndian = [&Bytes](int32 Offset) -> uint32
	{
		return (uint32(Bytes[Offset]) << 24) | (uint32(Bytes[Offset + 1]) << 16) | (uint32(Bytes[Offset + 2]) << 8) | uint32(Bytes[Offset + 3]);
	};

	const uint32 PngWidth = ReadBigEndian(16);
	const uint32 PngHeight = ReadBigEndian(20);
	if (PngWidth == 0 || PngHeight == 0 || PngWidth > 65535 || PngHeight > 65535)
	{
		return false;
	}
	OutSize = FIntPoint(static_cast<int32>(PngWidth), static_cast<int32>(PngHeight));
	return true;
}

InkFoldIcons::EFileCheck InkFoldIcons::CheckFile(FIntPoint Expected, bool bExists, bool bSizeKnown, FIntPoint Actual)
{
	if (!bExists)    { return EFileCheck::Missing; }
	if (!bSizeKnown) { return EFileCheck::Unreadable; }
	return (Actual == Expected) ? EFileCheck::Ok : EFileCheck::WrongSize;
}

bool InkFoldIcons::IsAcceptedPngSize(FIntPoint Actual, int32 BaseSize)
{
	return BaseSize > 0 && Actual.X == Actual.Y && (Actual.X == BaseSize || Actual.X == BaseSize * 2);
}

bool InkFoldIcons::TagBadgePosition(float TileX, float TileY, float TileW, float TileH, FVector2f& OutPosition)
{
	const float Badge = static_cast<float>(TagBadgeSize);
	if (TileW < Badge * 1.5f || TileH < Badge * 1.5f)
	{
		return false;
	}
	OutPosition = FVector2f(TileX + TileW - Badge - 1.0f, TileY + 1.0f);
	return true;
}

const TCHAR* InkFoldIcons::ShapeIconId(bool bOval, bool bFilled)
{
	if (bOval)
	{
		return bFilled ? TEXT("OvalFilled") : TEXT("OvalOutline");
	}
	return bFilled ? TEXT("RectFilled") : TEXT("RectOutline");
}
