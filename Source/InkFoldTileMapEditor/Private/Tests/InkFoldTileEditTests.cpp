// InkFold. All Rights Reserved.
//
// F3: automation tests for the edit primitives (this also covers FInkFoldStroke clipping, previously untested).
// Run: Automation RunTests InkFold.Edit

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

namespace InkFoldEditTests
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

	/** 2x2 region: (0,0)=T1, (1,0)=occupied but EMPTY, (0,1)=T2, (1,1)=outside the region. */
	static FInkFoldTileRegion MakeRegion(const FFixture& F)
	{
		FInkFoldTileRegion R;
		R.Reset(2, 2);
		R.Set(0, 0, F.Tile(1));
		R.Set(1, 0, FPaperTileInfo());
		R.Set(0, 1, F.Tile(2));
		return R;
	}
}

using namespace InkFoldEditTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldStampRegionTest, "InkFold.Edit.StampRegion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	bool FInkFoldStampRegionTest::RunTest(const FString& Parameters)
{
	FFixture F(4, 4);
	const FInkFoldTileRegion Region = MakeRegion(F);
	F.Layer->SetCell(2, 1, F.Tile(9));   // where the region's occupied-but-empty cell will land (origin 1,1)

	// Default: empty tiles are skipped, unoccupied cells untouched
	{
		FInkFoldStroke Stroke;
		TestTrue(TEXT("begin"), Stroke.Begin(F.Map, F.Layer, FText::FromString(TEXT("Test stamp"))));
		TestEqual(TEXT("two cells written"), InkFoldTileEdit::StampRegion(Stroke, Region, FIntPoint(1, 1)), 2);
		Stroke.End(true);
	}
	TestEqual(TEXT("(1,1) = T1"), F.Layer->GetCell(1, 1), F.Tile(1));
	TestEqual(TEXT("(1,2) = T2"), F.Layer->GetCell(1, 2), F.Tile(2));
	TestEqual(TEXT("empty region tile skipped: (2,1) keeps T9"), F.Layer->GetCell(2, 1), F.Tile(9));
	TestFalse(TEXT("unoccupied (2,2) untouched"), F.Layer->GetCell(2, 2).IsValid());

	// bWriteEmptyTiles erases under occupied-empty cells
	{
		FInkFoldStroke Stroke;
		Stroke.Begin(F.Map, F.Layer, FText::FromString(TEXT("Test stamp 2")));
		InkFoldTileEdit::StampRegion(Stroke, Region, FIntPoint(1, 1), /*bWriteEmptyTiles=*/ true);
		Stroke.End(true);
	}
	TestFalse(TEXT("(2,1) erased when empty tiles are written"), F.Layer->GetCell(2, 1).IsValid());

	// Clipped at the map edge: only the top-left cell lands at (3,3)
	{
		FInkFoldStroke Stroke;
		Stroke.Begin(F.Map, F.Layer, FText::FromString(TEXT("Test stamp edge")));
		TestEqual(TEXT("edge clip writes one cell"), InkFoldTileEdit::StampRegion(Stroke, Region, FIntPoint(3, 3)), 1);
		Stroke.End(true);
	}
	TestEqual(TEXT("(3,3) = T1"), F.Layer->GetCell(3, 3), F.Tile(1));

	// The stroke clip mask restricts writes (what Paint/Fill rely on); a stroke WITHOUT one (paste) does not
	{
		FInkFoldTileSelection Mask(4, 4);
		Mask.ApplyRect(FIntPoint(0, 0), FIntPoint(0, 0), EInkFoldSelectionOp::Replace);

		FInkFoldStroke Stroke;
		Stroke.Begin(F.Map, F.Layer, FText::FromString(TEXT("Test clip")));
		Stroke.SetClipMask(&Mask);
		TestEqual(TEXT("clipped stamp outside the mask writes nothing"), InkFoldTileEdit::StampRegion(Stroke, Region, FIntPoint(0, 2)), 0);
		Stroke.End(true);   // unchanged: cancels, no undo entry
	}
	{
		FInkFoldStroke Stroke;
		Stroke.Begin(F.Map, F.Layer, FText::FromString(TEXT("Test no clip")));
		TestEqual(TEXT("unclipped stamp writes"), InkFoldTileEdit::StampRegion(Stroke, Region, FIntPoint(0, 2)), 2);
		Stroke.End(true);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldClearCellsTest, "InkFold.Edit.ClearCells",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	bool FInkFoldClearCellsTest::RunTest(const FString& Parameters)
{
	FFixture F(4, 4);
	F.Layer->SetCell(0, 0, F.Tile(1));
	F.Layer->SetCell(1, 0, F.Tile(2));
	F.Layer->SetCell(3, 3, F.Tile(3));

	FInkFoldTileSelection Selection(4, 4);
	Selection.Apply({ FIntPoint(0, 0), FIntPoint(1, 0), FIntPoint(2, 2) }, EInkFoldSelectionOp::Add);   // (2,2) already empty

	FInkFoldStroke Stroke;
	Stroke.Begin(F.Map, F.Layer, FText::FromString(TEXT("Test clear")));
	TestEqual(TEXT("only cells that held tiles count"), InkFoldTileEdit::ClearCells(Stroke, F.Layer, Selection), 2);
	Stroke.End(true);

	TestFalse(TEXT("(0,0) cleared"), F.Layer->GetCell(0, 0).IsValid());
	TestFalse(TEXT("(1,0) cleared"), F.Layer->GetCell(1, 0).IsValid());
	TestEqual(TEXT("(3,3) untouched"), F.Layer->GetCell(3, 3), F.Tile(3));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldStampQueriesTest, "InkFold.Edit.StampQueries",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	bool FInkFoldStampQueriesTest::RunTest(const FString& Parameters)
{
	FFixture F(4, 4);
	const FInkFoldTileRegion Region = MakeRegion(F);

	TestTrue(TEXT("changes an empty layer"), InkFoldTileEdit::WouldStampChange(F.Layer, Region, FIntPoint(0, 0)));

	F.Layer->SetCell(1, 1, F.Tile(1));
	F.Layer->SetCell(1, 2, F.Tile(2));   // region at origin (1,1) is now already there
	TestFalse(TEXT("identical content: no change"), InkFoldTileEdit::WouldStampChange(F.Layer, Region, FIntPoint(1, 1)));

	F.Layer->SetCell(2, 1, F.Tile(9));   // under the occupied-empty cell
	TestFalse(TEXT("empty tiles skipped by default: still no change"), InkFoldTileEdit::WouldStampChange(F.Layer, Region, FIntPoint(1, 1)));
	TestTrue(TEXT("but changes when empty tiles are written"), InkFoldTileEdit::WouldStampChange(F.Layer, Region, FIntPoint(1, 1), true));

	TestFalse(TEXT("entirely off the map: no change"), InkFoldTileEdit::WouldStampChange(F.Layer, Region, FIntPoint(10, 10)));
	TestFalse(TEXT("null layer"), InkFoldTileEdit::WouldStampChange(nullptr, Region, FIntPoint(0, 0)));

	const TArray<FIntPoint> Cells = InkFoldTileEdit::OccupiedCellsAt(Region, FIntPoint(5, 7));
	TestEqual(TEXT("3 occupied cells"), Cells.Num(), 3);
	TestTrue(TEXT("(5,7)"), Cells.Contains(FIntPoint(5, 7)));
	TestTrue(TEXT("(6,7) occupied-empty counts"), Cells.Contains(FIntPoint(6, 7)));
	TestTrue(TEXT("(5,8)"), Cells.Contains(FIntPoint(5, 8)));
	TestFalse(TEXT("(6,8) unoccupied"), Cells.Contains(FIntPoint(6, 8)));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS