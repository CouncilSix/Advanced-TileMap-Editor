// InkFold. All Rights Reserved.
//
// Phase D1: automation tests for the pure shape / selection / wand logic.
// Run: Session Frontend > Automation > filter "InkFold", or console: Automation RunTests InkFold
// [U] Flag spelling (EditorContext | EngineFilter) is 5.x-style; if 5.7 rejects it, try ProductFilter.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InkFoldTileShapes.h"
#include "InkFoldTileSelection.h"
#include "PaperTileLayer.h"
#include "PaperTileSet.h"
#include "UObject/Package.h"

namespace InkFoldTests
{
	static TSet<FIntPoint> ToSet(const TArray<FIntPoint>& In)
	{
		TSet<FIntPoint> Out;
		for (const FIntPoint& P : In) { Out.Add(P); }
		return Out;
	}

	static bool SameCells(const TArray<FIntPoint>& A, const TArray<FIntPoint>& B)
	{
		return A.Num() == B.Num() && ToSet(A).Includes(ToSet(B));
	}

	/** Tiny grid of tile infos for wand tests. */
	struct FTestGrid
	{
		int32 W, H;
		TArray<FPaperTileInfo> Cells;
		FTestGrid(int32 InW, int32 InH) : W(InW), H(InH) { Cells.SetNum(W * H); }
		void Set(int32 X, int32 Y, UPaperTileSet* Set, int32 Index)
		{
			Cells[Y * W + X].TileSet = Set;
			Cells[Y * W + X].PackedTileIndex = Index;
		}
		FPaperTileInfo Get(int32 X, int32 Y) const { return Cells[Y * W + X]; }
	};
}

using namespace InkFoldTests;

//////////////////////////////////////////////////////////////////////////
// Shapes

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldLineTest, "InkFold.Shapes.Line",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldLineTest::RunTest(const FString& Parameters)
{
	// Single point
	{
		const TArray<FIntPoint> L = InkFoldTileShapes::Line(FIntPoint(3, 4), FIntPoint(3, 4));
		TestEqual(TEXT("single point count"), L.Num(), 1);
	}
	// Horizontal: N cells, endpoints, order A->B
	{
		const TArray<FIntPoint> L = InkFoldTileShapes::Line(FIntPoint(0, 2), FIntPoint(5, 2));
		TestEqual(TEXT("horizontal count"), L.Num(), 6);
		TestEqual(TEXT("horizontal first"), L[0], FIntPoint(0, 2));
		TestEqual(TEXT("horizontal last"), L.Last(), FIntPoint(5, 2));
	}
	// Pure diagonal
	{
		const TArray<FIntPoint> L = InkFoldTileShapes::Line(FIntPoint(0, 0), FIntPoint(4, 4));
		TestEqual(TEXT("diagonal count"), L.Num(), 5);
		for (int32 i = 0; i < L.Num(); ++i)
		{
			TestEqual(FString::Printf(TEXT("diagonal cell %d"), i), L[i], FIntPoint(i, i));
		}
	}
	// Reverse direction keeps endpoints in call order and is gap-free (8-connected)
	{
		const TArray<FIntPoint> L = InkFoldTileShapes::Line(FIntPoint(7, -3), FIntPoint(-2, 5));
		TestEqual(TEXT("reverse first"), L[0], FIntPoint(7, -3));
		TestEqual(TEXT("reverse last"), L.Last(), FIntPoint(-2, 5));
		bool bConnected = true;
		for (int32 i = 1; i < L.Num(); ++i)
		{
			const FIntPoint D = L[i] - L[i - 1];
			bConnected &= (FMath::Abs(D.X) <= 1 && FMath::Abs(D.Y) <= 1 && (D.X != 0 || D.Y != 0));
		}
		TestTrue(TEXT("line is gap-free"), bConnected);
		TestEqual(TEXT("count = max(dx,dy)+1"), L.Num(), 10);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldRectTest, "InkFold.Shapes.Rectangle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldRectTest::RunTest(const FString& Parameters)
{
	// 5x4 filled / outline counts
	{
		const FIntPoint A(1, 1), B(5, 4);
		TestEqual(TEXT("filled count"), InkFoldTileShapes::RectangleFilled(A, B).Num(), 20);
		TestEqual(TEXT("outline count"), InkFoldTileShapes::RectangleOutline(A, B).Num(), 20 - 3 * 2);
	}
	// Corner order must not matter
	TestTrue(TEXT("corner order independent"),
		SameCells(InkFoldTileShapes::RectangleFilled(FIntPoint(5, 4), FIntPoint(1, 1)),
		          InkFoldTileShapes::RectangleFilled(FIntPoint(1, 1), FIntPoint(5, 4))));
	// 1x1
	TestEqual(TEXT("1x1 filled"), InkFoldTileShapes::RectangleFilled(FIntPoint(2, 2), FIntPoint(2, 2)).Num(), 1);
	TestEqual(TEXT("1x1 outline"), InkFoldTileShapes::RectangleOutline(FIntPoint(2, 2), FIntPoint(2, 2)).Num(), 1);
	// 1-wide: outline == filled
	TestTrue(TEXT("1-wide outline == filled"),
		SameCells(InkFoldTileShapes::RectangleOutline(FIntPoint(0, 0), FIntPoint(0, 5)),
		          InkFoldTileShapes::RectangleFilled(FIntPoint(0, 0), FIntPoint(0, 5))));
	// 2x2: outline == filled
	TestEqual(TEXT("2x2 outline"), InkFoldTileShapes::RectangleOutline(FIntPoint(0, 0), FIntPoint(1, 1)).Num(), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldEllipseTest, "InkFold.Shapes.Ellipse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldEllipseTest::RunTest(const FString& Parameters)
{
	// 1x1 is a single cell
	TestEqual(TEXT("1x1 filled"), InkFoldTileShapes::EllipseFilled(FIntPoint(3, 3), FIntPoint(3, 3)).Num(), 1);

	const FIntPoint Boxes[][2] = {
		{ FIntPoint(0, 0), FIntPoint(5, 3) },
		{ FIntPoint(2, 2), FIntPoint(10, 10) },
		{ FIntPoint(0, 0), FIntPoint(6, 6) },
		{ FIntPoint(0, 0), FIntPoint(1, 7) },
	};

	for (const FIntPoint (&Box)[2] : Boxes)
	{
		const TArray<FIntPoint> Filled = InkFoldTileShapes::EllipseFilled(Box[0], Box[1]);
		const TArray<FIntPoint> Outline = InkFoldTileShapes::EllipseOutline(Box[0], Box[1]);
		const TSet<FIntPoint> FilledSet = ToSet(Filled);

		TestTrue(TEXT("filled not empty"), Filled.Num() > 0);
		TestTrue(TEXT("outline subset of filled"), FilledSet.Includes(ToSet(Outline)));
		TestTrue(TEXT("outline not larger than filled"), Outline.Num() <= Filled.Num());

		// Mirror symmetry in X and Y about the box centre
		const FIntPoint Min(FMath::Min(Box[0].X, Box[1].X), FMath::Min(Box[0].Y, Box[1].Y));
		const FIntPoint Max(FMath::Max(Box[0].X, Box[1].X), FMath::Max(Box[0].Y, Box[1].Y));
		bool bSymX = true, bSymY = true;
		for (const FIntPoint& P : Filled)
		{
			bSymX &= FilledSet.Contains(FIntPoint(Min.X + Max.X - P.X, P.Y));
			bSymY &= FilledSet.Contains(FIntPoint(P.X, Min.Y + Max.Y - P.Y));
		}
		TestTrue(TEXT("X symmetric"), bSymX);
		TestTrue(TEXT("Y symmetric"), bSymY);

		// All cells inside the bounding box
		for (const FIntPoint& P : Filled)
		{
			TestTrue(TEXT("inside box"), P.X >= Min.X && P.X <= Max.X && P.Y >= Min.Y && P.Y <= Max.Y);
		}
	}
	return true;
}

//////////////////////////////////////////////////////////////////////////
// Selection

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldSelectionOpsTest, "InkFold.Selection.Ops",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldSelectionOpsTest::RunTest(const FString& Parameters)
{
	FInkFoldTileSelection S(8, 8);
	TestTrue(TEXT("starts empty"), S.IsEmpty());

	// Replace
	S.ApplyRect(FIntPoint(1, 1), FIntPoint(3, 3), EInkFoldSelectionOp::Replace);
	TestEqual(TEXT("replace 3x3"), S.Num(), 9);

	// Add overlapping rect: union = 9 + 9 - 4 overlap = 14
	S.ApplyRect(FIntPoint(2, 2), FIntPoint(4, 4), EInkFoldSelectionOp::Add);
	TestEqual(TEXT("add union"), S.Num(), 14);

	// Idempotence of Add
	S.ApplyRect(FIntPoint(2, 2), FIntPoint(4, 4), EInkFoldSelectionOp::Add);
	TestEqual(TEXT("add idempotent"), S.Num(), 14);

	// Subtract the overlap region (2..3 x 2..3 = 4 cells, all selected)
	S.ApplyRect(FIntPoint(2, 2), FIntPoint(3, 3), EInkFoldSelectionOp::Subtract);
	TestEqual(TEXT("subtract"), S.Num(), 10);
	TestFalse(TEXT("subtracted cell gone"), S.Contains(2, 2));
	TestTrue(TEXT("untouched cell stays"), S.Contains(1, 1));

	// Intersect with a rect covering part of the selection: keep cells with x<=1
	S.ApplyRect(FIntPoint(0, 0), FIntPoint(1, 7), EInkFoldSelectionOp::Intersect);
	for (const FIntPoint& P : S.GetCells())
	{
		TestTrue(TEXT("intersect keeps only x<=1"), P.X <= 1);
	}
	TestEqual(TEXT("intersect count"), S.Num(), 3); // (1,1),(1,2),(1,3)

	// Intersect with a disjoint rect -> empty
	S.ApplyRect(FIntPoint(6, 6), FIntPoint(7, 7), EInkFoldSelectionOp::Intersect);
	TestTrue(TEXT("disjoint intersect empties"), S.IsEmpty());

	// Out-of-bounds clipping
	S.ApplyRect(FIntPoint(-5, -5), FIntPoint(100, 100), EInkFoldSelectionOp::Replace);
	TestEqual(TEXT("clipped to grid"), S.Num(), 64);
	S.Clear();
	S.Apply({ FIntPoint(-1, 0), FIntPoint(0, 99), FIntPoint(2, 2) }, EInkFoldSelectionOp::Add);
	TestEqual(TEXT("OOB cells ignored"), S.Num(), 1);

	// Bounds
	S.Clear();
	S.ApplyRect(FIntPoint(2, 3), FIntPoint(4, 6), EInkFoldSelectionOp::Replace);
	FIntRect Bounds;
	TestTrue(TEXT("bounds valid"), S.GetBounds(Bounds));
	TestEqual(TEXT("bounds min"), Bounds.Min, FIntPoint(2, 3));
	TestEqual(TEXT("bounds max (exclusive)"), Bounds.Max, FIntPoint(5, 7));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldSelectionInvertTest, "InkFold.Selection.InvertSelectAll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldSelectionInvertTest::RunTest(const FString& Parameters)
{
	FInkFoldTileSelection S(5, 4);

	S.SelectAll();
	TestEqual(TEXT("select all"), S.Num(), 20);

	S.Clear();
	S.ApplyRect(FIntPoint(1, 1), FIntPoint(2, 2), EInkFoldSelectionOp::Replace);
	const TArray<FIntPoint> Before = S.GetCells();

	S.Invert();
	TestEqual(TEXT("invert count"), S.Num(), 20 - 4);
	TestFalse(TEXT("inverted: old cell off"), S.Contains(1, 1));
	TestTrue(TEXT("inverted: other cell on"), S.Contains(0, 0));

	S.Invert();
	TestTrue(TEXT("invert twice = identity"), SameCells(Before, S.GetCells()));
	TestEqual(TEXT("count restored"), S.Num(), 4);

	// Compatibility check (stale-mask guard)
	TestTrue(TEXT("compatible same size"), S.IsCompatibleWith(5, 4));
	TestFalse(TEXT("incompatible width"), S.IsCompatibleWith(6, 4));
	TestFalse(TEXT("incompatible height"), S.IsCompatibleWith(5, 5));
	return true;
}

//////////////////////////////////////////////////////////////////////////
// Magic wand

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldWandTest, "InkFold.Selection.Wand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldWandTest::RunTest(const FString& Parameters)
{
	UPaperTileSet* Set = NewObject<UPaperTileSet>(GetTransientPackage());

	// 5x3 grid:
	//   A A . B B
	//   A . . B A
	//   . . A A A      (A = tile 1, B = tile 2, . = empty)
	FTestGrid G(5, 3);
	G.Set(0, 0, Set, 1); G.Set(1, 0, Set, 1); G.Set(3, 0, Set, 2); G.Set(4, 0, Set, 2);
	G.Set(0, 1, Set, 1);                      G.Set(3, 1, Set, 2); G.Set(4, 1, Set, 1);
	G.Set(2, 2, Set, 1); G.Set(3, 2, Set, 1); G.Set(4, 2, Set, 1);

	auto GetCell = [&G](int32 X, int32 Y) { return G.Get(X, Y); };

	// Contiguous A from (0,0): (0,0),(1,0),(0,1)
	{
		const TArray<FIntPoint> R = InkFoldTileSelect::ContiguousMatching(G.W, G.H, GetCell, FIntPoint(0, 0));
		TestEqual(TEXT("contiguous A count"), R.Num(), 3);
	}
	// Global A: 3 (top-left group) + (4,1) + (2,2),(3,2),(4,2) = 7
	{
		const TArray<FIntPoint> R = InkFoldTileSelect::AllMatching(G.W, G.H, GetCell, FIntPoint(0, 0));
		TestEqual(TEXT("global A count"), R.Num(), 7);
	}
	// Contiguous A from (4,2): (4,2),(3,2),(2,2),(4,1) = 4 (not the top-left group)
	{
		const TArray<FIntPoint> R = InkFoldTileSelect::ContiguousMatching(G.W, G.H, GetCell, FIntPoint(4, 2));
		TestEqual(TEXT("contiguous A (second group)"), R.Num(), 4);
	}
	// Empty seed: empties are (2,0),(1,1),(2,1),(0,2),(1,2) all connected = 5 contiguous
	{
		const TArray<FIntPoint> R = InkFoldTileSelect::ContiguousMatching(G.W, G.H, GetCell, FIntPoint(2, 0));
		TestEqual(TEXT("contiguous empty count"), R.Num(), 5);
		const TArray<FIntPoint> All = InkFoldTileSelect::AllMatching(G.W, G.H, GetCell, FIntPoint(2, 0));
		TestEqual(TEXT("global empty count"), All.Num(), 5);
	}
	// Different tile (B) does not leak into A
	{
		const TArray<FIntPoint> R = InkFoldTileSelect::ContiguousMatching(G.W, G.H, GetCell, FIntPoint(3, 0));
		TestEqual(TEXT("contiguous B count"), R.Num(), 3);
	}
	// Flip-flag mismatch: same index with a flip flag is a different tile (exact packed-index rule, decision D6)
	{
		FPaperTileInfo Flipped = G.Get(0, 0);
		Flipped.ToggleFlag(EPaperTileFlags::FlipHorizontal);
		TestFalse(TEXT("flipped tile != unflipped"), InkFoldTileSelect::TilesMatch(Flipped, G.Get(0, 0)));
	}
	TestTrue(TEXT("two empties match"), InkFoldTileSelect::TilesMatch(FPaperTileInfo(), FPaperTileInfo()));

	// Seed outside grid -> empty result
	TestEqual(TEXT("seed OOB contiguous"), InkFoldTileSelect::ContiguousMatching(G.W, G.H, GetCell, FIntPoint(-1, 0)).Num(), 0);
	TestEqual(TEXT("seed OOB global"), InkFoldTileSelect::AllMatching(G.W, G.H, GetCell, FIntPoint(9, 9)).Num(), 0);

	// Result is row-major
	{
		const TArray<FIntPoint> R = InkFoldTileSelect::ContiguousMatching(G.W, G.H, GetCell, FIntPoint(4, 2));
		bool bSorted = true;
		for (int32 i = 1; i < R.Num(); ++i)
		{
			bSorted &= (R[i - 1].Y < R[i].Y) || (R[i - 1].Y == R[i].Y && R[i - 1].X < R[i].X);
		}
		TestTrue(TEXT("row-major order"), bSorted);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
