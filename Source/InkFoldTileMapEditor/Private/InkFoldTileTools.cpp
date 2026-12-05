// InkFold. All Rights Reserved.

#include "InkFoldTileTools.h"

#include "InkFoldStroke.h"
#include "InkFoldTileSelection.h"   // InkFoldTileSelect::ContiguousMatching (the Magic Wand scan, reused for Fill)
#include "InkFoldTileShapes.h"      // InkFoldTileShapes::Line (gap-free drags)
#include "PaperTileLayer.h"
#include "PaperTileMap.h"

#define LOCTEXT_NAMESPACE "InkFoldTools"

namespace
{
	//////////////////////////////////////////////////////////////////////////
	// Paint

	class FPaintTool : public IInkFoldTool
	{
	public:
		virtual EInkFoldTool GetToolType() const override { return EInkFoldTool::Paint; }
		virtual FText GetDisplayName() const override { return LOCTEXT("PaintName", "Paint"); }
		virtual FText GetStrokeDescription() const override { return LOCTEXT("PaintUndo", "InkFold Paint"); }
		virtual bool NeedsBrush() const override { return true; }

		virtual FIntPoint GetCursorSize(const FInkFoldEditorState& State) const override
		{
			const FInkFoldBrush& Brush = State.GetBrush();
			return Brush.IsValid() ? FIntPoint(Brush.Width, Brush.Height) : FIntPoint(1, 1);
		}

		virtual void OnPress(FInkFoldToolContext& Context, FIntPoint Cell) override
		{
			LastCell = Cell;
			Stamp(Context, Cell);
		}

		virtual void OnDrag(FInkFoldToolContext& Context, FIntPoint Cell) override
		{
			// Walk the line from the previous cell so fast mouse moves leave no gaps.
			const TArray<FIntPoint> Points = InkFoldTileShapes::Line(LastCell, Cell);
			for (int32 i = 1; i < Points.Num(); ++i)
			{
				Stamp(Context, Points[i]);
			}
			LastCell = Cell;
		}

	private:
		void Stamp(FInkFoldToolContext& Context, FIntPoint Cell) const
		{
			const FInkFoldBrush& Brush = Context.State->GetBrush();
			for (int32 Y = 0; Y < Brush.Height; ++Y)
			{
				for (int32 X = 0; X < Brush.Width; ++X)
				{
					const FPaperTileInfo& Tile = Brush.Get(X, Y);
					if (Tile.IsValid())   // empty brush cells are gaps, not erasers
					{
						Context.Stroke->SetCell(Cell.X + X, Cell.Y + Y, Tile);
					}
				}
			}
		}

		FIntPoint LastCell = FIntPoint::ZeroValue;
	};

	//////////////////////////////////////////////////////////////////////////
	// Erase

	class FEraseTool : public IInkFoldTool
	{
	public:
		virtual EInkFoldTool GetToolType() const override { return EInkFoldTool::Erase; }
		virtual FText GetDisplayName() const override { return LOCTEXT("EraseName", "Erase"); }
		virtual FText GetStrokeDescription() const override { return LOCTEXT("EraseUndo", "InkFold Erase"); }

		virtual void OnPress(FInkFoldToolContext& Context, FIntPoint Cell) override
		{
			LastCell = Cell;
			Context.Stroke->SetCell(Cell.X, Cell.Y, FPaperTileInfo());
		}

		virtual void OnDrag(FInkFoldToolContext& Context, FIntPoint Cell) override
		{
			const TArray<FIntPoint> Points = InkFoldTileShapes::Line(LastCell, Cell);
			for (int32 i = 1; i < Points.Num(); ++i)
			{
				Context.Stroke->SetCell(Points[i].X, Points[i].Y, FPaperTileInfo());
			}
			LastCell = Cell;
		}

	private:
		FIntPoint LastCell = FIntPoint::ZeroValue;
	};

	//////////////////////////////////////////////////////////////////////////
	// Fill (paint bucket)

	class FFillTool : public IInkFoldTool
	{
	public:
		virtual EInkFoldTool GetToolType() const override { return EInkFoldTool::Fill; }
		virtual FText GetDisplayName() const override { return LOCTEXT("FillName", "Fill"); }
		virtual FText GetStrokeDescription() const override { return LOCTEXT("FillUndo", "InkFold Fill"); }
		virtual bool NeedsBrush() const override { return true; }

		virtual void OnPress(FInkFoldToolContext& Context, FIntPoint Cell) override
		{
			const FInkFoldBrush& Brush = Context.State->GetBrush();
			UPaperTileLayer* Layer = Context.Layer;
			if (!Brush.IsValid() || !Layer->InBounds(Cell.X, Cell.Y))
			{
				return;
			}

			// With a selection active, filling from outside it does nothing.
			const FInkFoldTileSelection& Selection = Context.State->GetSelection();
			if (!Selection.IsEmpty() && !Selection.Contains(Cell.X, Cell.Y))
			{
				return;
			}

			const TArray<FIntPoint> Region = InkFoldTileSelect::ContiguousMatching(
				Layer->GetLayerWidth(), Layer->GetLayerHeight(),
				[Layer](int32 X, int32 Y) { return Layer->GetCell(X, Y); },
				Cell);

			// The brush pattern repeats across the region, anchored at the clicked cell.
			for (const FIntPoint& P : Region)
			{
				const int32 BX = ((P.X - Cell.X) % Brush.Width + Brush.Width) % Brush.Width;
				const int32 BY = ((P.Y - Cell.Y) % Brush.Height + Brush.Height) % Brush.Height;
				const FPaperTileInfo& Tile = Brush.Get(BX, BY);
				if (Tile.IsValid())   // empty brush cells are gaps, like Paint and the shape tools
				{
					Context.Stroke->SetCell(P.X, P.Y, Tile);
				}
			}
		}
	};

	//////////////////////////////////////////////////////////////////////////
	// Eyedropper

	class FEyeDropperTool : public IInkFoldTool
	{
	public:
		virtual EInkFoldTool GetToolType() const override { return EInkFoldTool::EyeDropper; }
		virtual FText GetDisplayName() const override { return LOCTEXT("PickName", "Pick"); }
		virtual FText GetStrokeDescription() const override { return FText::GetEmpty(); }
		virtual bool ModifiesMap() const override { return false; }

		virtual void OnPress(FInkFoldToolContext& Context, FIntPoint Cell) override
		{
			if (!Context.Layer->InBounds(Cell.X, Cell.Y))
			{
				return;
			}

			const FPaperTileInfo Picked = Context.Layer->GetCell(Cell.X, Cell.Y);
			if (Picked.IsValid())
			{
				FInkFoldBrush Brush;
				Brush.SetSingle(Picked);
				Context.State->SetBrush(Brush);
				Context.State->SetActiveTool(EInkFoldTool::Paint);
			}
		}
	};
}




TUniquePtr<IInkFoldTool> InkFoldMakeTool(EInkFoldTool Type)
{
	switch (Type)
	{
	case EInkFoldTool::Erase:      return MakeUnique<FEraseTool>();
	case EInkFoldTool::Fill:       return MakeUnique<FFillTool>();
	case EInkFoldTool::EyeDropper: return MakeUnique<FEyeDropperTool>();
	case EInkFoldTool::Move:       return InkFoldMakeMoveTool(Type);
	case EInkFoldTool::MarqueeRect:
	case EInkFoldTool::MarqueeEllipse:
	case EInkFoldTool::Wand:	   return InkFoldMakeSelectionTool(Type);
	case EInkFoldTool::Line:
	case EInkFoldTool::Rectangle:
	case EInkFoldTool::Ellipse:    return InkFoldMakeShapeTool(Type);
	case EInkFoldTool::Paint:
	default:                       return MakeUnique<FPaintTool>();
	}
}

#undef LOCTEXT_NAMESPACE
