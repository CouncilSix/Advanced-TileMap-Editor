// InkFold. All Rights Reserved.
//
// F4: automation tests for the transform helpers and the in-place replace.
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

namespace InkFoldTransformTests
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

	/** Captures the selection, transforms it, resolves the new origin, as the mode does. */
	static FInkFoldTileRegion CaptureAndTransform(const FFixture& F, const FInkFoldTileSelection& Selection, EInkFoldTransform Transform, FIntPoint& OutOrigin)
	{
		FInkFoldTileRegion Region = FInkFoldTileRegion::Capture(Selection, [&F](int32 X, int32 Y) { return F.Layer->GetCell(X, Y); });
		const int32 OldW = Region.GetWidth();
		const int32 OldH = Region.GetHeight();
		const FIntPoint SourceOrigin = Region.GetSourceOrigin();
		InkFoldTileEdit::ApplyTransform(Region, Transform);
		OutOrigin = InkFoldTileEdit::TransformedOrigin(SourceOrigin, OldW, OldH, Region.GetWidth(), Region.GetHeight());
		return Region;
	}
}

using namespace InkFoldTransformTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldTransformOriginTest, "InkFold.Edit.TransformOrigin",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	bool FInkFoldTransformOriginTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldTileEdit;

	TestEqual(TEXT("same size keeps origin"), TransformedOrigin(FIntPoint(3, 4), 5, 2, 5, 2), FIntPoint(3, 4));
	TestEqual(TEXT("2x1 -> 1x2"), TransformedOrigin(FIntPoint(1, 1), 2, 1, 1, 2), FIntPoint(1, 1));
	TestEqual(TEXT("1x2 -> 2x1"), TransformedOrigin(FIntPoint(1, 0), 1, 2, 2, 1), FIntPoint(1, 0));
	TestEqual(TEXT("3x1 -> 1x3"), TransformedOrigin(FIntPoint(5, 5), 3, 1, 1, 3), FIntPoint(6, 4));
	TestEqual(TEXT("1x3 -> 3x1 (inverse)"), TransformedOrigin(FIntPoint(6, 4), 1, 3, 3, 1), FIntPoint(5, 5));
	TestEqual(TEXT("4x2 -> 2x4 (even differences)"), TransformedOrigin(FIntPoint(10, 10), 4, 2, 2, 4), FIntPoint(11, 9));

	// Two rotations of the same box return to the same origin
	const FIntPoint Once = TransformedOrigin(FIntPoint(6, 6), 5, 2, 2, 5);
	const FIntPoint Twice = TransformedOrigin(Once, 2, 5, 5, 2);
	TestEqual(TEXT("round trip origin"), Twice, FIntPoint(6, 6));

	// Fit checks
	FInkFoldTileRegion R;
	R.Reset(2, 2);
	R.Set(0, 0, FPaperTileInfo());
	R.Set(1, 1, FPaperTileInfo());
	TestTrue(TEXT("fits"), RegionFitsGrid(R, FIntPoint(0, 0), 2, 2));
	TestFalse(TEXT("off the right"), RegionFitsGrid(R, FIntPoint(1, 0), 2, 2));
	TestFalse(TEXT("off the top"), RegionFitsGrid(R, FIntPoint(0, -1), 5, 5));
	TestTrue(TEXT("unoccupied corner may hang off: only occupied cells count"), RegionFitsGrid(R, FIntPoint(0, -1), 5, 5) == false && RegionFitsGrid(R, FIntPoint(-1, 0), 5, 5) == false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldTransformInPlaceTest, "InkFold.Edit.TransformInPlace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	bool FInkFoldTransformInPlaceTest::RunTest(const FString& Parameters)
{
	// Flip horizontal: [a b] at (1,1),(2,1) -> [b' a'] with the horizontal flag toggled
	{
		FFixture F(4, 4);
		F.Layer->SetCell(1, 1, F.Tile(1));
		F.Layer->SetCell(2, 1, F.Tile(2));
		FInkFoldTileSelection Selection(4, 4);
		Selection.ApplyRect(FIntPoint(1, 1), FIntPoint(2, 1), EInkFoldSelectionOp::Replace);

		FIntPoint Origin;
		const FInkFoldTileRegion Region = CaptureAndTransform(F, Selection, EInkFoldTransform::FlipHorizontal, Origin);
		TestEqual(TEXT("flip keeps origin"), Origin, FIntPoint(1, 1));
		TestTrue(TEXT("fits"), InkFoldTileEdit::RegionFitsGrid(Region, Origin, 4, 4));
		TestTrue(TEXT("would change"), InkFoldTileEdit::WouldTransformChange(F.Layer, Selection, Region, Origin));

		FInkFoldStroke Stroke;
		Stroke.Begin(F.Map, F.Layer, FText::FromString(TEXT("Test flip")));
		InkFoldTileEdit::ReplaceSelectionContent(Stroke, F.Layer, Selection, Region, Origin);
		Stroke.End(true);

		TestEqual(TEXT("(1,1) now tile 2"), F.Layer->GetCell(1, 1).GetTileIndex(), 2);
		TestEqual(TEXT("(2,1) now tile 1"), F.Layer->GetCell(2, 1).GetTileIndex(), 1);
		TestTrue(TEXT("flip flag set"), F.Layer->GetCell(1, 1).HasFlag(EPaperTileFlags::FlipHorizontal));
	}

	// Rotate clockwise: [a b] at (1,1),(2,1) -> vertical [a;b] at (1,0),(1,1); (2,1) is vacated
	{
		FFixture F(4, 4);
		F.Layer->SetCell(1, 1, F.Tile(1));
		F.Layer->SetCell(2, 1, F.Tile(2));
		FInkFoldTileSelection Selection(4, 4);
		Selection.ApplyRect(FIntPoint(1, 1), FIntPoint(2, 1), EInkFoldSelectionOp::Replace);

		FIntPoint Origin;
		const FInkFoldTileRegion Region = CaptureAndTransform(F, Selection, EInkFoldTransform::RotateCW, Origin);
		TestEqual(TEXT("rotated origin"), Origin, FIntPoint(1, 1));
		TestEqual(TEXT("region is 1x2"), FIntPoint(Region.GetWidth(), Region.GetHeight()), FIntPoint(1, 2));
		TestTrue(TEXT("fits"), InkFoldTileEdit::RegionFitsGrid(Region, Origin, 4, 4));

		FInkFoldStroke Stroke;
		Stroke.Begin(F.Map, F.Layer, FText::FromString(TEXT("Test rotate")));
		InkFoldTileEdit::ReplaceSelectionContent(Stroke, F.Layer, Selection, Region, Origin);
		Stroke.End(true);

		TestEqual(TEXT("(1,1) = a"), F.Layer->GetCell(1, 1).GetTileIndex(), 1);
		TestEqual(TEXT("(1,2) = b"), F.Layer->GetCell(1, 2).GetTileIndex(), 2);
		TestFalse(TEXT("(2,1) vacated"), F.Layer->GetCell(2, 1).IsValid());
	}

	// A rotation that leaves the map is detected (the mode refuses it)
	{
		FFixture F(4, 4);
		F.Layer->SetCell(0, 0, F.Tile(1));
		F.Layer->SetCell(1, 0, F.Tile(2));
		F.Layer->SetCell(2, 0, F.Tile(3));
		FInkFoldTileSelection Selection(4, 4);
		Selection.ApplyRect(FIntPoint(0, 0), FIntPoint(2, 0), EInkFoldSelectionOp::Replace);

		FIntPoint Origin;
		const FInkFoldTileRegion Region = CaptureAndTransform(F, Selection, EInkFoldTransform::RotateCW, Origin);
		TestEqual(TEXT("origin above the map"), Origin, FIntPoint(1, -1));
		TestFalse(TEXT("does not fit"), InkFoldTileEdit::RegionFitsGrid(Region, Origin, 4, 4));
	}

	// Empty selected cells travel as empties and flipping empties changes nothing
	{
		FFixture F(4, 4);
		FInkFoldTileSelection Selection(4, 4);
		Selection.ApplyRect(FIntPoint(0, 0), FIntPoint(1, 0), EInkFoldSelectionOp::Replace);

		FIntPoint Origin;
		const FInkFoldTileRegion Region = CaptureAndTransform(F, Selection, EInkFoldTransform::FlipHorizontal, Origin);
		TestFalse(TEXT("flipping empty cells is not a change"), InkFoldTileEdit::WouldTransformChange(F.Layer, Selection, Region, Origin));
	}

	// An asymmetric selection with an inner empty gap: the gap travels, nothing outside the selection is touched
	{
		FFixture F(5, 1);
		F.Layer->SetCell(0, 0, F.Tile(1));
		F.Layer->SetCell(2, 0, F.Tile(3));   // (1,0) is an empty gap inside the selection
		F.Layer->SetCell(4, 0, F.Tile(7));   // outside the selection
		FInkFoldTileSelection Selection(5, 1);
		Selection.ApplyRect(FIntPoint(0, 0), FIntPoint(2, 0), EInkFoldSelectionOp::Replace);

		FIntPoint Origin;
		const FInkFoldTileRegion Region = CaptureAndTransform(F, Selection, EInkFoldTransform::FlipHorizontal, Origin);

		FInkFoldStroke Stroke;
		Stroke.Begin(F.Map, F.Layer, FText::FromString(TEXT("Test gap")));
		InkFoldTileEdit::ReplaceSelectionContent(Stroke, F.Layer, Selection, Region, Origin);
		Stroke.End(true);

		TestEqual(TEXT("(0,0) = tile 3"), F.Layer->GetCell(0, 0).GetTileIndex(), 3);
		TestFalse(TEXT("(1,0) still an empty gap"), F.Layer->GetCell(1, 0).IsValid());
		TestEqual(TEXT("(2,0) = tile 1"), F.Layer->GetCell(2, 0).GetTileIndex(), 1);
		TestEqual(TEXT("(4,0) untouched"), F.Layer->GetCell(4, 0), F.Tile(7));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS