// InkFold. All Rights Reserved.
//
// Phase E3: Line, Rectangle and Oval (ellipse) tools.
//
// Pattern ("modifies the map, but writes only on release"): press opens the stroke (so the one
// transaction exists) and records the anchor; drag only moves the cursor cell; release writes every
// shape cell through the stroke and the mode commits. Esc/cancel therefore has nothing to roll back.
//
// Modifiers DURING the drag (Context.CurrentModifiers): Shift = constrain (square / circle / 45-degree
// line), Alt = draw from the centre. Edits are clipped to the selection by the stroke's clip mask.
// The brush pattern repeats across the shape, anchored at the press cell (single-tile brushes just fill).

#include "InkFoldTileTools.h"

#include "InkFoldStroke.h"
#include "InkFoldTileShapes.h"
#include "PaperTileLayer.h"

#define LOCTEXT_NAMESPACE "InkFoldShapeTools"

namespace
{
	class FShapeTool : public IInkFoldTool
	{
	public:
		explicit FShapeTool(EInkFoldTool InType) : Type(InType) {}

		virtual EInkFoldTool GetToolType() const override { return Type; }

		virtual FText GetDisplayName() const override
		{
			switch (Type)
			{
			case EInkFoldTool::Line:      return LOCTEXT("LineName", "Line");
			case EInkFoldTool::Rectangle: return LOCTEXT("RectName", "Rectangle");
			default:                      return LOCTEXT("OvalName", "Oval");
			}
		}

		virtual FText GetStrokeDescription() const override
		{
			switch (Type)
			{
			case EInkFoldTool::Line:      return LOCTEXT("LineUndo", "InkFold Line");
			case EInkFoldTool::Rectangle: return LOCTEXT("RectUndo", "InkFold Rectangle");
			default:                      return LOCTEXT("OvalUndo", "InkFold Oval");
			}
		}

		virtual bool NeedsBrush() const override { return true; }
		// ModifiesMap() and TracksDrag() keep their defaults (true).

		virtual void OnPress(FInkFoldToolContext& Context, FIntPoint Cell) override
		{
			Anchor = Cell;
			Current = Cell;
		}

		virtual void OnDrag(FInkFoldToolContext& Context, FIntPoint Cell) override
		{
			Current = Cell;
		}

		virtual void OnRelease(FInkFoldToolContext& Context, FIntPoint Cell) override
		{
			Current = Cell;

			const FInkFoldBrush& Brush = Context.State->GetBrush();
			if (!Context.Stroke || !Brush.IsValid())
			{
				return;
			}

			FIntPoint A, B;
			ResolveEnds(Context, A, B);

			for (const FIntPoint& P : CommitCells(Context, A, B))
			{
				const int32 BX = ((P.X - Anchor.X) % Brush.Width + Brush.Width) % Brush.Width;
				const int32 BY = ((P.Y - Anchor.Y) % Brush.Height + Brush.Height) % Brush.Height;
				const FPaperTileInfo& Tile = Brush.Get(BX, BY);
				if (Tile.IsValid())   // empty brush cells are gaps, not erasers
				{
					Context.Stroke->SetCell(P.X, P.Y, Tile);   // clipped to map bounds and selection by the stroke
				}
			}
		}

		virtual void GetPreview(const FInkFoldToolContext& Context, FInkFoldToolPreview& OutPreview) const override
		{
			OutPreview.Color = FLinearColor(0.3f, 0.9f, 1.0f);

			FIntPoint A, B;
			ResolveEnds(Context, A, B);

			// Outline of the region for both outline and filled shapes (decision E7).
			switch (Type)
			{
			case EInkFoldTool::Line:      OutPreview.Cells = InkFoldTileShapes::Line(A, B); break;
			case EInkFoldTool::Rectangle: OutPreview.Cells = InkFoldTileShapes::RectangleOutline(A, B); break;
			default:                      OutPreview.Cells = InkFoldTileShapes::EllipseOutline(A, B); break;
			}
		}

	private:
		void ResolveEnds(const FInkFoldToolContext& Context, FIntPoint& OutA, FIntPoint& OutB) const
		{
			const bool bConstrain = Context.CurrentModifiers.bShift;
			const bool bFromCentre = Context.CurrentModifiers.bAlt;

			if (Type == EInkFoldTool::Line)
			{
				InkFoldTileShapes::ResolveLineEnds(Anchor, Current, bConstrain, bFromCentre, OutA, OutB);
			}
			else
			{
				InkFoldTileShapes::ResolveDragBox(Anchor, Current, bConstrain, bFromCentre, OutA, OutB);
			}
		}

		TArray<FIntPoint> CommitCells(const FInkFoldToolContext& Context, FIntPoint A, FIntPoint B) const
		{
			const bool bFilled = Context.State && Context.State->IsShapeFilled();
			switch (Type)
			{
			case EInkFoldTool::Line:      return InkFoldTileShapes::Line(A, B);
			case EInkFoldTool::Rectangle: return bFilled ? InkFoldTileShapes::RectangleFilled(A, B) : InkFoldTileShapes::RectangleOutline(A, B);
			default:                      return bFilled ? InkFoldTileShapes::EllipseFilled(A, B) : InkFoldTileShapes::EllipseOutline(A, B);
			}
		}

		EInkFoldTool Type;
		FIntPoint Anchor = FIntPoint::ZeroValue;
		FIntPoint Current = FIntPoint::ZeroValue;
	};
}

TUniquePtr<IInkFoldTool> InkFoldMakeShapeTool(EInkFoldTool Type)
{
	switch (Type)
	{
	case EInkFoldTool::Line:
	case EInkFoldTool::Rectangle:
	case EInkFoldTool::Ellipse:
		return MakeUnique<FShapeTool>(Type);
	default:
		return nullptr;
	}
}

#undef LOCTEXT_NAMESPACE
