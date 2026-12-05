// InkFold. All Rights Reserved.
//
// F5b: automation tests for the move plan (pure) plus the same commit sequence the Move tool uses.
// Run: Automation RunTests InkFold.Edit.Move

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InkFoldMovePlan.h"
#include "InkFoldStroke.h"
#include "InkFoldTileEdit.h"
#include "InkFoldTileRegion.h"
#include "InkFoldTileSelection.h"
#include "PaperTileLayer.h"
#include "PaperTileMap.h"
#include "PaperTileSet.h"
#include "UObject/Package.h"

namespace InkFoldMoveTests
{
	struct FFixture
	{
		UPaperTileSet* Set = nullptr;
		UPaperTileMap* Map = nullptr;
		UPaperTileLayer* Layer = nullptr;

		FFixture(int32 W, int32 H)
		{
			Set = NewObject<UPaperTileSet>(GetTransientPackage());
			Map = NewObject<UPaperTileMap>(GetTransientPackage());
			Map->SetFlags(RF_Transactional);
			Map->MapWidth = W;
			Map->MapHeight = H;
			Layer = NewObject<UPaperTileLayer>(Map);
			Layer->DestructiveAllocateMap(W, H);
			Map->TileLayers.Add(Layer);
		}

		FPaperTileInfo Tile(int32 Index) const
		{
			FPaperTileInfo Info;
			Info.TileSet = Set;
			Info.PackedTileIndex = Index;
			return Info;
		}

		InkFoldMove::FPlan Plan(const FInkFoldTileSelection& Selection, FIntPoint Delta, FInkFoldTileRegion* OutRegion = nullptr) const
		{
			const FInkFoldTileRegion Region = FInkFoldTileRegion::Capture(Selection, [this](int32 X, int32 Y) { return Layer->GetCell(X, Y); });
			if (OutRegion) { *OutRegion = Region; }
			return InkFoldMove::PlanMove(Layer, Selection, Region, Delta, Map->MapWidth, Map->MapHeight);
		}

		void Apply(const FInkFoldTileSelection& Selection, const FInkFoldTileRegion& Region, const InkFoldMove::FPlan& Plan) const
		{
			FInkFoldStroke Stroke;
			Stroke.Begin(Map, Layer, FText::FromString(TEXT("Test move")));
			InkFoldTileEdit::ReplaceSelectionContent(Stroke, Layer, Selection, Region, Plan.Origin);
			Stroke.End(true);
		}
	};
}

using namespace InkFoldMoveTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldMovePlanTest, "InkFold.Edit.Move",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldMovePlanTest::RunTest(const FString& Parameters)
{
	using InkFoldMove::EOutcome;

	// Overlapping move: [a b c] at x=1..3 moved +1 -> x=2..4; the selection follows
	{
		FFixture F(6, 1);
		F.Layer->SetCell(1, 0, F.Tile(1));
		F.Layer->SetCell(2, 0, F.Tile(2));
		F.Layer->SetCell(3, 0, F.Tile(3));
		FInkFoldTileSelection Selection(6, 1);
		Selection.ApplyRect(FIntPoint(1, 0), FIntPoint(3, 0), EInkFoldSelectionOp::Replace);

		FInkFoldTileRegion Region;
		const InkFoldMove::FPlan Plan = F.Plan(Selection, FIntPoint(1, 0), &Region);
		TestTrue(TEXT("apply"), Plan.Outcome == EOutcome::Apply);
		TestTrue(TEXT("tiles change"), Plan.bChangesTiles);
		TestTrue(TEXT("selection changes"), Plan.bChangesSelection);
		TestEqual(TEXT("origin"), Plan.Origin, FIntPoint(2, 0));
		TestEqual(TEXT("3 new cells"), Plan.NewCells.Num(), 3);
		TestTrue(TEXT("(4,0) in new selection"), Plan.NewCells.Contains(FIntPoint(4, 0)));
		TestFalse(TEXT("(1,0) not in new selection"), Plan.NewCells.Contains(FIntPoint(1, 0)));

		F.Apply(Selection, Region, Plan);
		TestFalse(TEXT("(1,0) vacated"), F.Layer->GetCell(1, 0).IsValid());
		TestEqual(TEXT("(2,0) = 1"), F.Layer->GetCell(2, 0).GetTileIndex(), 1);
		TestEqual(TEXT("(3,0) = 2"), F.Layer->GetCell(3, 0).GetTileIndex(), 2);
		TestEqual(TEXT("(4,0) = 3"), F.Layer->GetCell(4, 0).GetTileIndex(), 3);
	}

	// Zero delta; empty selection
	{
		FFixture F(4, 4);
		F.Layer->SetCell(1, 1, F.Tile(1));
		FInkFoldTileSelection Selection(4, 4);
		Selection.ApplyRect(FIntPoint(1, 1), FIntPoint(1, 1), EInkFoldSelectionOp::Replace);
		TestTrue(TEXT("zero delta"), F.Plan(Selection, FIntPoint(0, 0)).Outcome == EOutcome::NoDelta);

		const FInkFoldTileSelection None(4, 4);
		TestTrue(TEXT("empty selection = no change"), F.Plan(None, FIntPoint(1, 0)).Outcome == EOutcome::NoChange);
	}

	// Off the map is refused (plan and the cheap bounds check agree)
	{
		FFixture F(6, 2);
		F.Layer->SetCell(0, 0, F.Tile(1));
		FInkFoldTileSelection Selection(6, 2);
		Selection.ApplyRect(FIntPoint(0, 0), FIntPoint(1, 0), EInkFoldSelectionOp::Replace);

		TestTrue(TEXT("left refused"), F.Plan(Selection, FIntPoint(-1, 0)).Outcome == EOutcome::OffMap);
		TestTrue(TEXT("up refused"), F.Plan(Selection, FIntPoint(0, -1)).Outcome == EOutcome::OffMap);
		TestTrue(TEXT("right edge refused"), F.Plan(Selection, FIntPoint(5, 0)).Outcome == EOutcome::OffMap);
		TestTrue(TEXT("down ok"), F.Plan(Selection, FIntPoint(0, 1)).Outcome == EOutcome::Apply);
		TestTrue(TEXT("right to the edge ok"), F.Plan(Selection, FIntPoint(4, 0)).Outcome == EOutcome::Apply);

		TestFalse(TEXT("bounds: left"), InkFoldMove::BoundsFitGrid(Selection, FIntPoint(-1, 0), 6, 2));
		TestFalse(TEXT("bounds: right edge"), InkFoldMove::BoundsFitGrid(Selection, FIntPoint(5, 0), 6, 2));
		TestTrue(TEXT("bounds: ok"), InkFoldMove::BoundsFitGrid(Selection, FIntPoint(4, 1), 6, 2));
		TestEqual(TEXT("refusal wrote nothing"), F.Layer->GetCell(0, 0).GetTileIndex(), 1);
	}

	// Empty cells over empty cells: tiles do not change, the selection does
	{
		FFixture F(6, 1);
		FInkFoldTileSelection Selection(6, 1);
		Selection.ApplyRect(FIntPoint(0, 0), FIntPoint(1, 0), EInkFoldSelectionOp::Replace);
		const InkFoldMove::FPlan Plan = F.Plan(Selection, FIntPoint(1, 0));
		TestTrue(TEXT("apply (selection moves)"), Plan.Outcome == EOutcome::Apply);
		TestFalse(TEXT("no tile change"), Plan.bChangesTiles);
		TestTrue(TEXT("selection change"), Plan.bChangesSelection);
	}

	// A gap inside the selection travels; tiles outside are untouched; flip flags survive the move
	{
		FFixture F(6, 1);
		FPaperTileInfo Flipped = F.Tile(1);
		Flipped.ToggleFlag(EPaperTileFlags::FlipHorizontal);
		F.Layer->SetCell(1, 0, Flipped);
		F.Layer->SetCell(3, 0, F.Tile(3));   // (2,0) is an empty gap inside the selection
		F.Layer->SetCell(5, 0, F.Tile(9));   // outside the selection
		FInkFoldTileSelection Selection(6, 1);
		Selection.ApplyRect(FIntPoint(1, 0), FIntPoint(3, 0), EInkFoldSelectionOp::Replace);

		FInkFoldTileRegion Region;
		const InkFoldMove::FPlan Plan = F.Plan(Selection, FIntPoint(1, 0), &Region);
		F.Apply(Selection, Region, Plan);

		TestFalse(TEXT("(1,0) vacated"), F.Layer->GetCell(1, 0).IsValid());
		TestEqual(TEXT("(2,0) keeps its flip flag"), F.Layer->GetCell(2, 0), Flipped);
		TestFalse(TEXT("(3,0) is the gap"), F.Layer->GetCell(3, 0).IsValid());
		TestEqual(TEXT("(4,0) = 3"), F.Layer->GetCell(4, 0).GetTileIndex(), 3);
		TestEqual(TEXT("(5,0) untouched"), F.Layer->GetCell(5, 0), F.Tile(9));
	}

	// Diagonal move of a 2x2 block
	{
		FFixture F(5, 5);
		F.Layer->SetCell(0, 0, F.Tile(1));
		F.Layer->SetCell(1, 1, F.Tile(2));
		FInkFoldTileSelection Selection(5, 5);
		Selection.ApplyRect(FIntPoint(0, 0), FIntPoint(1, 1), EInkFoldSelectionOp::Replace);

		FInkFoldTileRegion Region;
		const InkFoldMove::FPlan Plan = F.Plan(Selection, FIntPoint(2, 2), &Region);
		TestTrue(TEXT("apply"), Plan.Outcome == EOutcome::Apply);
		F.Apply(Selection, Region, Plan);
		TestFalse(TEXT("(0,0) vacated"), F.Layer->GetCell(0, 0).IsValid());
		TestEqual(TEXT("(2,2) = 1"), F.Layer->GetCell(2, 2).GetTileIndex(), 1);
		TestEqual(TEXT("(3,3) = 2"), F.Layer->GetCell(3, 3).GetTileIndex(), 2);
		TestEqual(TEXT("4 new cells"), Plan.NewCells.Num(), 4);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
