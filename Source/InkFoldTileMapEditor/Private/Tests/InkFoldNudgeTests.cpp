// InkFold. All Rights Reserved.
//
// F5a: automation tests for moving selected tiles (built from the same helpers the mode uses).
// Run: Automation RunTests InkFold.Edit.Nudge

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InkFoldStroke.h"
#include "InkFoldTileEdit.h"
#include "InkFoldTileRegion.h"
#include "InkFoldTileSelection.h"
#include "PaperTileLayer.h"
#include "PaperTileMap.h"
#include "PaperTileSet.h"
#include "UObject/Package.h"

namespace InkFoldNudgeTests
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
	};

	/** Same decisions as FInkFoldEdMode::NudgeSelection. Returns false if refused (off the map). */
	static bool Nudge(FFixture& F, const FInkFoldTileSelection& Selection, FIntPoint Delta, bool& bOutChangesTiles, bool& bOutChangesSelection, bool bApply)
	{
		const FInkFoldTileRegion Region = FInkFoldTileRegion::Capture(Selection, [&F](int32 X, int32 Y) { return F.Layer->GetCell(X, Y); });
		const FIntPoint Origin = Region.GetSourceOrigin() + Delta;
		if (!InkFoldTileEdit::RegionFitsGrid(Region, Origin, F.Map->MapWidth, F.Map->MapHeight))
		{
			return false;
		}

		bOutChangesTiles = InkFoldTileEdit::WouldTransformChange(F.Layer, Selection, Region, Origin);
		FInkFoldTileSelection Predicted = Selection;
		Predicted.Apply(InkFoldTileEdit::OccupiedCellsAt(Region, Origin), EInkFoldSelectionOp::Replace);
		bOutChangesSelection = !(Predicted == Selection);

		if (bApply && bOutChangesTiles)
		{
			FInkFoldStroke Stroke;
			Stroke.Begin(F.Map, F.Layer, FText::FromString(TEXT("Test nudge")));
			InkFoldTileEdit::ReplaceSelectionContent(Stroke, F.Layer, Selection, Region, Origin);
			Stroke.End(true);
		}
		return true;
	}
}

using namespace InkFoldNudgeTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldNudgeTest, "InkFold.Edit.Nudge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	bool FInkFoldNudgeTest::RunTest(const FString& Parameters)
{
	bool bTiles = false;
	bool bSel = false;

	// Overlapping move: [a b c] at x=1..3 moved +1 -> a b c at x=2..4, x=1 vacated
	{
		FFixture F(6, 1);
		F.Layer->SetCell(1, 0, F.Tile(1));
		F.Layer->SetCell(2, 0, F.Tile(2));
		F.Layer->SetCell(3, 0, F.Tile(3));
		FInkFoldTileSelection Selection(6, 1);
		Selection.ApplyRect(FIntPoint(1, 0), FIntPoint(3, 0), EInkFoldSelectionOp::Replace);

		TestTrue(TEXT("fits"), Nudge(F, Selection, FIntPoint(1, 0), bTiles, bSel, true));
		TestTrue(TEXT("tiles change"), bTiles);
		TestFalse(TEXT("(1,0) vacated"), F.Layer->GetCell(1, 0).IsValid());
		TestEqual(TEXT("(2,0) = 1"), F.Layer->GetCell(2, 0).GetTileIndex(), 1);
		TestEqual(TEXT("(3,0) = 2"), F.Layer->GetCell(3, 0).GetTileIndex(), 2);
		TestEqual(TEXT("(4,0) = 3"), F.Layer->GetCell(4, 0).GetTileIndex(), 3);
	}

	// Off the map is refused
	{
		FFixture F(6, 2);
		F.Layer->SetCell(0, 0, F.Tile(1));
		FInkFoldTileSelection Selection(6, 2);
		Selection.ApplyRect(FIntPoint(0, 0), FIntPoint(1, 0), EInkFoldSelectionOp::Replace);
		TestFalse(TEXT("left edge refused"), Nudge(F, Selection, FIntPoint(-1, 0), bTiles, bSel, false));
		TestFalse(TEXT("top edge refused"), Nudge(F, Selection, FIntPoint(0, -1), bTiles, bSel, false));
		TestTrue(TEXT("down is fine"), Nudge(F, Selection, FIntPoint(0, 1), bTiles, bSel, false));
		TestEqual(TEXT("refused move changed nothing"), F.Layer->GetCell(0, 0).GetTileIndex(), 1);
	}

	// Empty cells moving over empty cells: tiles do not change, the selection does
	{
		FFixture F(6, 1);
		FInkFoldTileSelection Selection(6, 1);
		Selection.ApplyRect(FIntPoint(0, 0), FIntPoint(1, 0), EInkFoldSelectionOp::Replace);
		TestTrue(TEXT("fits"), Nudge(F, Selection, FIntPoint(1, 0), bTiles, bSel, false));
		TestFalse(TEXT("no tile change"), bTiles);
		TestTrue(TEXT("selection moves"), bSel);
	}

	// A gap inside the selection travels; tiles outside the selection are untouched
	{
		FFixture F(6, 1);
		F.Layer->SetCell(1, 0, F.Tile(1));
		F.Layer->SetCell(3, 0, F.Tile(3));   // (2,0) is an empty gap inside the selection
		F.Layer->SetCell(5, 0, F.Tile(9));   // outside the selection
		FInkFoldTileSelection Selection(6, 1);
		Selection.ApplyRect(FIntPoint(1, 0), FIntPoint(3, 0), EInkFoldSelectionOp::Replace);

		TestTrue(TEXT("fits"), Nudge(F, Selection, FIntPoint(1, 0), bTiles, bSel, true));
		TestFalse(TEXT("(1,0) vacated"), F.Layer->GetCell(1, 0).IsValid());
		TestEqual(TEXT("(2,0) = 1"), F.Layer->GetCell(2, 0).GetTileIndex(), 1);
		TestFalse(TEXT("(3,0) is the gap"), F.Layer->GetCell(3, 0).IsValid());
		TestEqual(TEXT("(4,0) = 3"), F.Layer->GetCell(4, 0).GetTileIndex(), 3);
		TestEqual(TEXT("(5,0) untouched"), F.Layer->GetCell(5, 0), F.Tile(9));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS