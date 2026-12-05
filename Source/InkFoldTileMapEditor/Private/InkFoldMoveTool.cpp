// InkFold. All Rights Reserved.
//
// F5b: Move tool (V). Press INSIDE the selection, drag, release: the selected tiles of the active
// layer (and the selection) move by the drag delta, in whole tiles.
//
// Pattern (convention 18): nothing is written while dragging. The tool only remembers the press cell
// and shows an outline of where the selection would land (green = fits, red = would leave the map).
// On release it re-captures the region (nothing was written mid-drag, so the selection and layer are
// unchanged) and commits ONE outer transaction wrapping the tile replace and the selection move.
// Because the region is captured on release, the tool holds no tile pointers (no GC reporting needed).
//
// ModifiesMap() is false: the mode opens no stroke at press. The commit opens its own stroke INSIDE the
// outer transaction, and only when the plan says tiles will change (convention 20).

#include "InkFoldTileTools.h"

#include "InkFoldMovePlan.h"
#include "InkFoldStroke.h"
#include "InkFoldTileEdit.h"
#include "InkFoldTileRegion.h"
#include "InkFoldTileSelection.h"
#include "PaperTileLayer.h"
#include "PaperTileMap.h"
#include "ScopedTransaction.h"

#define LOCTEXT_NAMESPACE "InkFoldMoveTool"

namespace
{
	class FMoveTool : public IInkFoldTool
	{
	public:
		virtual EInkFoldTool GetToolType() const override { return EInkFoldTool::Move; }
		virtual FText GetDisplayName() const override { return LOCTEXT("MoveName", "Move"); }
		virtual FText GetStrokeDescription() const override { return LOCTEXT("MoveStrokeName", "InkFold Move"); }
		virtual bool ModifiesMap() const override { return false; }
		virtual bool WritesTiles() const override { return true; }
		virtual bool TracksDrag() const override { return true; }
		// AllowsCombineModifiers() stays false: Alt/Ctrl + LMB remain camera gestures.

		virtual void OnPress(FInkFoldToolContext& Context, FIntPoint Cell) override
		{
			bActive = false;

			const FInkFoldEditorState* State = Context.State;
			if (!State || !Context.Map || !Context.Layer)
			{
				return;
			}

			const FInkFoldTileSelection& Selection = State->GetSelection();
			if (Selection.IsEmpty() || !Selection.IsCompatibleWith(Context.Map->MapWidth, Context.Map->MapHeight))
			{
				Context.ShowToast(LOCTEXT("NothingSelected", "Nothing selected"));
				return;
			}
			if (!Selection.Contains(Cell.X, Cell.Y))
			{
				Context.ShowToast(LOCTEXT("PressInside", "Press inside the selection to move it"));
				return;
			}

			PressCell = Cell;
			CurrentCell = Cell;
			bActive = true;
		}

		virtual void OnDrag(FInkFoldToolContext& Context, FIntPoint Cell) override
		{
			if (bActive)
			{
				CurrentCell = Cell;
			}
		}

		virtual void OnCancel(FInkFoldToolContext& Context) override
		{
			bActive = false;   // nothing was written
		}

		virtual void GetPreview(const FInkFoldToolContext& Context, FInkFoldToolPreview& OutPreview) const override
		{
			if (!bActive || !Context.State || !Context.Map)
			{
				return;
			}

			const FInkFoldTileSelection& Selection = Context.State->GetSelection();
			const FIntPoint Delta = CurrentCell - PressCell;
			const bool bFits = InkFoldMove::BoundsFitGrid(Selection, Delta, Context.Map->MapWidth, Context.Map->MapHeight);
			OutPreview.Color = bFits ? FLinearColor(0.3f, 1.0f, 0.5f) : FLinearColor(1.0f, 0.3f, 0.2f);

			const TArray<FIntPoint> Cells = Selection.GetCells();
			OutPreview.Cells.Reserve(Cells.Num());
			for (const FIntPoint& C : Cells)
			{
				OutPreview.Cells.Add(C + Delta);
			}
		}

		virtual void OnRelease(FInkFoldToolContext& Context, FIntPoint Cell) override
		{
			if (!bActive)
			{
				return;
			}
			bActive = false;

			FInkFoldEditorState* State = Context.State;
			UPaperTileMap* Map = Context.Map;
			UPaperTileLayer* Layer = Context.Layer;
			if (!State || !Map || !Layer)
			{
				return;
			}

			// Copy: the selection object is edited below, after the tiles are written.
			const FInkFoldTileSelection OldSelection = State->GetSelection();
			if (OldSelection.IsEmpty() || !OldSelection.IsCompatibleWith(Map->MapWidth, Map->MapHeight))
			{
				return;
			}

			const FIntPoint Delta = Cell - PressCell;
			const FInkFoldTileRegion Region = FInkFoldTileRegion::Capture(OldSelection,
				[Layer](int32 X, int32 Y) { return Layer->GetCell(X, Y); });

			const InkFoldMove::FPlan Plan = InkFoldMove::PlanMove(Layer, OldSelection, Region, Delta, Map->MapWidth, Map->MapHeight);

			switch (Plan.Outcome)
			{
			case InkFoldMove::EOutcome::OffMap:
				Context.ShowToast(LOCTEXT("MoveOffMap", "Move would leave the map"));
				return;
			case InkFoldMove::EOutcome::NoDelta:
			case InkFoldMove::EOutcome::NoChange:
				Context.ShowToast(LOCTEXT("MoveNoChange", "Nothing changed"));
				return;
			case InkFoldMove::EOutcome::Apply:
				break;
			}

			// ONE undo step: the tiles and the selection that follows them.
			{
				const FScopedTransaction MoveTransaction(LOCTEXT("MoveUndo", "InkFold Move"));

				if (Plan.bChangesTiles && Context.Stroke
					&& Context.Stroke->Begin(Map, Layer, LOCTEXT("MoveTilesUndo", "InkFold Move Tiles")))
				{
					InkFoldTileEdit::ReplaceSelectionContent(*Context.Stroke, Layer, OldSelection, Region, Plan.Origin);
					Context.Stroke->End(/*bCommit=*/ true);
				}

				State->EditSelection(LOCTEXT("MoveSelectUndo", "InkFold Move Selection"),
					[&Plan](FInkFoldTileSelection& Candidate) { Candidate.Apply(Plan.NewCells, EInkFoldSelectionOp::Replace); });
			}

			Context.ShowToast(FText::Format(LOCTEXT("Moved", "Moved {0} tiles"), FText::AsNumber(Region.NumCells())));
		}

	private:
		bool bActive = false;
		FIntPoint PressCell = FIntPoint::ZeroValue;
		FIntPoint CurrentCell = FIntPoint::ZeroValue;
	};
}

TUniquePtr<IInkFoldTool> InkFoldMakeMoveTool(EInkFoldTool Type)
{
	return (Type == EInkFoldTool::Move) ? MakeUnique<FMoveTool>() : nullptr;
}

#undef LOCTEXT_NAMESPACE