// InkFold. All Rights Reserved.

#include "InkFoldToolOptions.h"

#define LOCTEXT_NAMESPACE "InkFoldToolOptions"

uint8 InkFoldToolOptions::GetOptionGroups(EInkFoldTool Tool)
{
	switch (Tool)
	{
	case EInkFoldTool::MarqueeRect:
	case EInkFoldTool::MarqueeEllipse:
		return CombineOps;
	case EInkFoldTool::Wand:
		return CombineOps | WandScope;
	case EInkFoldTool::Rectangle:
	case EInkFoldTool::Ellipse:
		return ShapeFill;
	case EInkFoldTool::Paint:
	case EInkFoldTool::Erase:
	case EInkFoldTool::Fill:
	case EInkFoldTool::EyeDropper:
	case EInkFoldTool::Line:
	case EInkFoldTool::Move:
	default:
		return NoGroups;
	}
}

FText InkFoldToolOptions::GetHint(EInkFoldTool Tool)
{
	switch (Tool)
	{
	case EInkFoldTool::Paint:
		return LOCTEXT("HintPaint", "Paint: drag to place the brush tiles (pick tiles in the palette first). Clipped to the selection.");
	case EInkFoldTool::Erase:
		return LOCTEXT("HintErase", "Erase: drag to remove tiles from the active layer. Clipped to the selection.");
	case EInkFoldTool::Fill:
		return LOCTEXT("HintFill", "Fill: click to fill a connected area with the brush. With a selection active, click inside it.");
	case EInkFoldTool::EyeDropper:
		return LOCTEXT("HintPick", "Pick: click a tile on the map to use it as the brush.");
	case EInkFoldTool::MarqueeRect:
		return LOCTEXT("HintMarquee", "Marquee: drag to select a rectangle. Shift adds, Alt subtracts, Ctrl intersects.");
	case EInkFoldTool::MarqueeEllipse:
		return LOCTEXT("HintEllipse", "Ellipse marquee: drag to select an ellipse. Shift adds, Alt subtracts, Ctrl intersects.");
	case EInkFoldTool::Wand:
		return LOCTEXT("HintWand", "Wand: click a tile to select matching tiles. Shift adds, Alt subtracts, Ctrl intersects.");
	case EInkFoldTool::Line:
		return LOCTEXT("HintLine", "Line: drag. Shift snaps to 45 degrees, Alt draws from the centre.");
	case EInkFoldTool::Rectangle:
		return LOCTEXT("HintRect", "Rectangle: drag. Shift = square, Alt = from the centre.");
	case EInkFoldTool::Ellipse:
		return LOCTEXT("HintOval", "Oval: drag. Shift = circle, Alt = from the centre.");
	case EInkFoldTool::Move:
		return LOCTEXT("HintMove", "Move: press inside the selection and drag. Esc cancels.");
	default:
		return FText::GetEmpty();
	}
}

#undef LOCTEXT_NAMESPACE
