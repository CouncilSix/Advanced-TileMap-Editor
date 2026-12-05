// InkFold. All Rights Reserved.
//
// Phase F1: automation tests for FInkFoldTileRegion (capture, flip, rotate).
// Put in Private/Tests/. Run: Automation RunTests InkFold.Region
// [U] Not yet built on 5.7.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InkFoldTileRegion.h"
#include "InkFoldTileSelection.h"
#include "PaperTileLayer.h"
#include "PaperTileSet.h"
#include "UObject/Package.h"

namespace InkFoldRegionTests
{
	static FPaperTileInfo MakeTile(UPaperTileSet* Set, int32 Index, int32 FlagIndex = 0)
	{
		FPaperTileInfo Info;
		Info.TileSet = Set;
		Info.PackedTileIndex = Index;
		Info.SetFlagsAsIndex(static_cast<uint8>(FlagIndex));
		return Info;
	}

	/** 3x2 region:  a b c / d e f  with tile indices 0..5, all unflipped. */
	static FInkFoldTileRegion MakeAbcdef(UPaperTileSet* Set)
	{
		FInkFoldTileRegion R;
		R.Reset(3, 2);
		for (int32 Y = 0; Y < 2; ++Y)
		{
			for (int32 X = 0; X < 3; ++X)
			{
				R.Set(X, Y, MakeTile(Set, Y * 3 + X));
			}
		}
		return R;
	}

	static bool SameRegion(const FInkFoldTileRegion& A, const FInkFoldTileRegion& B)
	{
		if (A.GetWidth() != B.GetWidth() || A.GetHeight() != B.GetHeight())
		{
			return false;
		}
		for (int32 Y = 0; Y < A.GetHeight(); ++Y)
		{
			for (int32 X = 0; X < A.GetWidth(); ++X)
			{
				if (A.IsOccupied(X, Y) != B.IsOccupied(X, Y) || A.Get(X, Y) != B.Get(X, Y))
				{
					return false;
				}
			}
		}
		return true;
	}
}

using namespace InkFoldRegionTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldRegionCaptureTest, "InkFold.Region.Capture",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldRegionCaptureTest::RunTest(const FString& Parameters)
{
	UPaperTileSet* Set = NewObject<UPaperTileSet>(GetTransientPackage());

	// L-shaped selection in a 4x3 map: (1,0) (2,0) (1,1)
	FInkFoldTileSelection Selection(4, 3);
	Selection.Apply({ FIntPoint(1, 0), FIntPoint(2, 0), FIntPoint(1, 1) }, EInkFoldSelectionOp::Add);

	auto GetCell = [Set](int32 X, int32 Y) { return MakeTile(Set, X + Y * 10); };
	const FInkFoldTileRegion R = FInkFoldTileRegion::Capture(Selection, GetCell);

	TestEqual(TEXT("width"), R.GetWidth(), 2);
	TestEqual(TEXT("height"), R.GetHeight(), 2);
	TestEqual(TEXT("source origin"), R.GetSourceOrigin(), FIntPoint(1, 0));
	TestEqual(TEXT("cell count"), R.NumCells(), 3);
	TestTrue(TEXT("(0,0) in region"), R.IsOccupied(0, 0));
	TestTrue(TEXT("(1,0) in region"), R.IsOccupied(1, 0));
	TestTrue(TEXT("(0,1) in region"), R.IsOccupied(0, 1));
	TestFalse(TEXT("(1,1) outside region"), R.IsOccupied(1, 1));
	TestEqual(TEXT("tile at (1,0) is map (2,0)"), R.Get(1, 0).GetTileIndex(), 2);
	TestEqual(TEXT("tile at (0,1) is map (1,1)"), R.Get(0, 1).GetTileIndex(), 11);

	// Empty selection gives an empty region
	const FInkFoldTileSelection None(4, 3);
	TestTrue(TEXT("empty selection -> empty region"), FInkFoldTileRegion::Capture(None, GetCell).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldRegionFlipTest, "InkFold.Region.Flip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldRegionFlipTest::RunTest(const FString& Parameters)
{
	UPaperTileSet* Set = NewObject<UPaperTileSet>(GetTransientPackage());

	// Horizontal: c b a / f e d, each tile gains the horizontal flag
	{
		FInkFoldTileRegion R = MakeAbcdef(Set);
		R.FlipHorizontal();
		TestEqual(TEXT("H: (0,0) is c"), R.Get(0, 0).GetTileIndex(), 2);
		TestEqual(TEXT("H: (2,0) is a"), R.Get(2, 0).GetTileIndex(), 0);
		TestEqual(TEXT("H: (0,1) is f"), R.Get(0, 1).GetTileIndex(), 5);
		TestTrue(TEXT("H: flag set"), R.Get(1, 0).HasFlag(EPaperTileFlags::FlipHorizontal));
		TestFalse(TEXT("H: no vertical flag"), R.Get(1, 0).HasFlag(EPaperTileFlags::FlipVertical));

		R.FlipHorizontal();
		TestTrue(TEXT("H twice = identity"), SameRegion(R, MakeAbcdef(Set)));
	}

	// Vertical: d e f / a b c
	{
		FInkFoldTileRegion R = MakeAbcdef(Set);
		R.FlipVertical();
		TestEqual(TEXT("V: (0,0) is d"), R.Get(0, 0).GetTileIndex(), 3);
		TestEqual(TEXT("V: (2,1) is c"), R.Get(2, 1).GetTileIndex(), 2);
		TestTrue(TEXT("V: flag set"), R.Get(0, 0).HasFlag(EPaperTileFlags::FlipVertical));

		R.FlipVertical();
		TestTrue(TEXT("V twice = identity"), SameRegion(R, MakeAbcdef(Set)));
	}

	// Mask moves with the cells; empty cells get no flag
	{
		FInkFoldTileRegion R;
		R.Reset(3, 1);
		R.Set(0, 0, MakeTile(Set, 7));
		R.Set(1, 0, FPaperTileInfo());   // selected but empty
		R.FlipHorizontal();
		TestTrue(TEXT("mask mirrored: (2,0) occupied"), R.IsOccupied(2, 0));
		TestTrue(TEXT("mask mirrored: (1,0) occupied (empty cell)"), R.IsOccupied(1, 0));
		TestFalse(TEXT("mask mirrored: (0,0) outside"), R.IsOccupied(0, 0));
		TestFalse(TEXT("empty cell stays empty"), R.Get(1, 0).IsValid());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldRegionRotateTest, "InkFold.Region.Rotate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldRegionRotateTest::RunTest(const FString& Parameters)
{
	UPaperTileSet* Set = NewObject<UPaperTileSet>(GetTransientPackage());

	// Clockwise: a b c / d e f  ->  d a / e b / f c
	{
		FInkFoldTileRegion R = MakeAbcdef(Set);
		R.RotateCW();
		TestEqual(TEXT("CW width"), R.GetWidth(), 2);
		TestEqual(TEXT("CW height"), R.GetHeight(), 3);
		TestEqual(TEXT("CW (0,0) is d"), R.Get(0, 0).GetTileIndex(), 3);
		TestEqual(TEXT("CW (1,0) is a"), R.Get(1, 0).GetTileIndex(), 0);
		TestEqual(TEXT("CW (0,1) is e"), R.Get(0, 1).GetTileIndex(), 4);
		TestEqual(TEXT("CW (1,2) is c"), R.Get(1, 2).GetTileIndex(), 2);
		// Flag table: unflipped (0) becomes index 5 = horizontal + diagonal
		TestEqual(TEXT("CW flag index"), R.Get(0, 0).GetFlagsAsIndex(), 5);
	}

	// Counter-clockwise: a b c / d e f  ->  c f / b e / a d
	{
		FInkFoldTileRegion R = MakeAbcdef(Set);
		R.RotateCCW();
		TestEqual(TEXT("CCW (0,0) is c"), R.Get(0, 0).GetTileIndex(), 2);
		TestEqual(TEXT("CCW (1,0) is f"), R.Get(1, 0).GetTileIndex(), 5);
		TestEqual(TEXT("CCW (0,2) is a"), R.Get(0, 2).GetTileIndex(), 0);
		TestEqual(TEXT("CCW (1,2) is d"), R.Get(1, 2).GetTileIndex(), 3);
		TestEqual(TEXT("CCW flag index"), R.Get(0, 0).GetFlagsAsIndex(), 3);
	}

	// Four quarter turns, and CW then CCW, restore everything for every starting flag combination
	{
		FInkFoldTileRegion Start;
		Start.Reset(3, 2);
		for (int32 Y = 0; Y < 2; ++Y)
		{
			for (int32 X = 0; X < 3; ++X)
			{
				if (X == 2 && Y == 1)
				{
					Start.Set(X, Y, FPaperTileInfo());   // an empty-but-selected cell
				}
				else
				{
					Start.Set(X, Y, MakeTile(Set, Y * 3 + X, (Y * 3 + X) % 8));
				}
			}
		}

		FInkFoldTileRegion R = Start;
		for (int32 i = 0; i < 4; ++i) { R.RotateCW(); }
		TestTrue(TEXT("4 x CW = identity"), SameRegion(R, Start));

		R = Start;
		for (int32 i = 0; i < 4; ++i) { R.RotateCCW(); }
		TestTrue(TEXT("4 x CCW = identity"), SameRegion(R, Start));

		R = Start;
		R.RotateCW();
		R.RotateCCW();
		TestTrue(TEXT("CW then CCW = identity"), SameRegion(R, Start));

		// Two quarter turns equal flipping both ways
		FInkFoldTileRegion Turned = Start;
		Turned.RotateCW();
		Turned.RotateCW();
		FInkFoldTileRegion Flipped = Start;
		Flipped.FlipHorizontal();
		Flipped.FlipVertical();
		TestTrue(TEXT("2 x CW = flip H + flip V"), SameRegion(Turned, Flipped));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
