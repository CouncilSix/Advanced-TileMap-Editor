// InkFold. All Rights Reserved.
//
// Phase D3: selection tools. None of them writes tiles (ModifiesMap() == false, so no stroke): they
// change the editor-transient selection through FInkFoldEditorState::EditSelection, which makes each
// change ONE undo step (D7) and makes a change that alters nothing a non-event. How a new shape
// combines with the existing selection comes from Context.SelectionOp (modifiers at press override
// the toolbar choice).

#include "InkFoldTileTools.h"

#include "InkFoldTileSelection.h"
#include "InkFoldTileShapes.h"
#include "PaperTileLayer.h"
#include "PaperTileMap.h"

#define LOCTEXT_NAMESPACE "InkFoldSelectionTools"

namespace
{
	//////////////////////////////////////////////////////////////////////////
	// Marquee (rectangle / ellipse)

	class FMarqueeTool : public IInkFoldTool
	{
	public:
		explicit FMarqueeTool(bool bInEllipse) : bEllipse(bInEllipse) {}

		virtual EInkFoldTool GetToolType() const override
		{
			return bEllipse ? EInkFoldTool::MarqueeEllipse : EInkFoldTool::MarqueeRect;
		}

		virtual FText GetDisplayName() const override
		{
			return bEllipse ? LOCTEXT("EllipseMarqueeName", "Ellipse Marquee") : LOCTEXT("MarqueeName", "Marquee");
		}

		virtual FText GetStrokeDescription() const override { return FText::GetEmpty(); }
		virtual bool ModifiesMap() const override { return false; }
		virtual bool TracksDrag() const override { return true; }
		virtual bool AllowsCombineModifiers() const override { return true; }

		virtual void OnPress(FInkFoldToolContext& Context, FIntPoint Cell) override
		{
			Start = Cell;
			Current = Cell;
		}

		virtual void OnDrag(FInkFoldToolContext& Context, FIntPoint Cell) override
		{
			Current = Cell;
		}

		virtual void OnRelease(FInkFoldToolContext& Context, FIntPoint Cell) override
		{
			Current = Cell;

			FInkFoldEditorState* State = Context.State;
			if (!State)
			{
				return;
			}

			// A plain click without dragging deselects (same as most paint programs); with Add/Subtract/
			// Intersect a click still acts on its single cell. ClearSelection is a no-op (no undo entry)
			// when nothing was selected.
			if (Start == Current && Context.SelectionOp == EInkFoldSelectionOp::Replace)
			{
				State->ClearSelection();
				return;
			}

			const TArray<FIntPoint> Cells = bEllipse
				? InkFoldTileShapes::EllipseFilled(Start, Current)
				: InkFoldTileShapes::RectangleFilled(Start, Current);

			const EInkFoldSelectionOp Op = Context.SelectionOp;
			State->EditSelection(LOCTEXT("MarqueeUndo", "InkFold Select"),
				[&Cells, Op](FInkFoldTileSelection& Selection) { Selection.Apply(Cells, Op); });
		}

		virtual void GetPreview(const FInkFoldToolContext& Context, FInkFoldToolPreview& OutPreview) const override
		{
			OutPreview.Color = FLinearColor(1.0f, 0.85f, 0.2f);
			OutPreview.Cells = bEllipse
				? InkFoldTileShapes::EllipseOutline(Start, Current)
				: InkFoldTileShapes::RectangleOutline(Start, Current);
		}

	private:
		bool bEllipse = false;
		FIntPoint Start = FIntPoint::ZeroValue;
		FIntPoint Current = FIntPoint::ZeroValue;
	};

	//////////////////////////////////////////////////////////////////////////
	// Magic wand

	class FWandTool : public IInkFoldTool
	{
	public:
		virtual EInkFoldTool GetToolType() const override { return EInkFoldTool::Wand; }
		virtual FText GetDisplayName() const override { return LOCTEXT("WandName", "Magic Wand"); }
		virtual FText GetStrokeDescription() const override { return FText::GetEmpty(); }
		virtual bool ModifiesMap() const override { return false; }
		virtual bool TracksDrag() const override { return false; }   // acts on press
		virtual bool AllowsCombineModifiers() const override { return true; }

		virtual void OnPress(FInkFoldToolContext& Context, FIntPoint Cell) override
		{
			UPaperTileLayer* Layer = Context.Layer;
			FInkFoldEditorState* State = Context.State;

			// A seed outside the grid does nothing (the existing selection is left alone).
			if (!Layer || !State || !Layer->InBounds(Cell.X, Cell.Y))
			{
				return;
			}

			const int32 Width = Layer->GetLayerWidth();
			const int32 Height = Layer->GetLayerHeight();
			auto GetCell = [Layer](int32 X, int32 Y) { return Layer->GetCell(X, Y); };

			// Same matching rule as Fill: the exact packed tile (including flip flags) must match,
			// and two empty cells match each other.
			const TArray<FIntPoint> Cells = Context.bWandGlobal
				? InkFoldTileSelect::AllMatching(Width, Height, GetCell, Cell)
				: InkFoldTileSelect::ContiguousMatching(Width, Height, GetCell, Cell);

			const EInkFoldSelectionOp Op = Context.SelectionOp;
			State->EditSelection(LOCTEXT("WandUndo", "InkFold Magic Wand"),
				[&Cells, Op](FInkFoldTileSelection& Selection) { Selection.Apply(Cells, Op); });
		}
	};
}

TUniquePtr<IInkFoldTool> InkFoldMakeSelectionTool(EInkFoldTool Type)
{
	switch (Type)
	{
	case EInkFoldTool::MarqueeRect:    return MakeUnique<FMarqueeTool>(/*bEllipse=*/ false);
	case EInkFoldTool::MarqueeEllipse: return MakeUnique<FMarqueeTool>(/*bEllipse=*/ true);
	case EInkFoldTool::Wand:           return MakeUnique<FWandTool>();
	default:                           return nullptr;
	}
}

#undef LOCTEXT_NAMESPACE