// InkFold. All Rights Reserved.
//
// Phase E1: automation tests for the drag-modifier geometry (constrain / from-centre).
// Put next to InkFoldTileLogicTests.cpp (Private/Tests/). Run: Automation RunTests InkFold.Shapes
// [U] Flag spelling matches the existing tests; not yet built on 5.7.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InkFoldTileShapes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldConstrainSquareTest, "InkFold.Shapes.ConstrainSquare",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldConstrainSquareTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldTileShapes;

	TestEqual(TEXT("wide drag right/down"), ConstrainSquare(FIntPoint(2, 2), FIntPoint(6, 4)), FIntPoint(6, 6));
	TestEqual(TEXT("tall drag right/up"), ConstrainSquare(FIntPoint(2, 2), FIntPoint(3, -4)), FIntPoint(8, -4));
	TestEqual(TEXT("left/down quadrant"), ConstrainSquare(FIntPoint(2, 2), FIntPoint(-1, 3)), FIntPoint(-1, 5));
	TestEqual(TEXT("left/up quadrant"), ConstrainSquare(FIntPoint(0, 0), FIntPoint(-2, -5)), FIntPoint(-5, -5));
	TestEqual(TEXT("no drag"), ConstrainSquare(FIntPoint(3, 3), FIntPoint(3, 3)), FIntPoint(3, 3));
	TestEqual(TEXT("zero dx counts positive"), ConstrainSquare(FIntPoint(0, 0), FIntPoint(0, -3)), FIntPoint(3, -3));

	// Result is always square
	for (int32 DX = -6; DX <= 6; ++DX)
	{
		for (int32 DY = -6; DY <= 6; ++DY)
		{
			const FIntPoint R = ConstrainSquare(FIntPoint(1, 1), FIntPoint(1 + DX, 1 + DY));
			TestEqual(TEXT("square sides equal"), FMath::Abs(R.X - 1), FMath::Abs(R.Y - 1));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldConstrain45Test, "InkFold.Shapes.Constrain45",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldConstrain45Test::RunTest(const FString& Parameters)
{
	using namespace InkFoldTileShapes;
	const FIntPoint O(0, 0);

	TestEqual(TEXT("shallow -> horizontal"), Constrain45(O, FIntPoint(10, 2)), FIntPoint(10, 0));
	TestEqual(TEXT("just under 22.5deg -> horizontal"), Constrain45(O, FIntPoint(10, 4)), FIntPoint(10, 0));
	TestEqual(TEXT("steep -> vertical"), Constrain45(O, FIntPoint(2, 10)), FIntPoint(0, 10));
	TestEqual(TEXT("near 45 -> diagonal"), Constrain45(O, FIntPoint(6, 5)), FIntPoint(6, 6));
	TestEqual(TEXT("boundary ratio 2:1 -> diagonal"), Constrain45(O, FIntPoint(4, 2)), FIntPoint(4, 4));
	TestEqual(TEXT("diagonal other quadrant"), Constrain45(O, FIntPoint(-6, 5)), FIntPoint(-6, 6));
	TestEqual(TEXT("negative horizontal"), Constrain45(O, FIntPoint(-9, -1)), FIntPoint(-9, 0));
	TestEqual(TEXT("no drag"), Constrain45(FIntPoint(4, 4), FIntPoint(4, 4)), FIntPoint(4, 4));

	// The constrained line is always one of the 8 directions
	for (int32 DX = -8; DX <= 8; ++DX)
	{
		for (int32 DY = -8; DY <= 8; ++DY)
		{
			const FIntPoint R = Constrain45(O, FIntPoint(DX, DY));
			const bool bOk = (R.X == 0) || (R.Y == 0) || (FMath::Abs(R.X) == FMath::Abs(R.Y));
			TestTrue(TEXT("one of 8 directions"), bOk);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldFromCentreTest, "InkFold.Shapes.FromCentre",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldFromCentreTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldTileShapes;
	FIntPoint A, B;

	FromCentre(FIntPoint(5, 5), FIntPoint(8, 6), A, B);
	TestEqual(TEXT("corner A"), A, FIntPoint(2, 4));
	TestEqual(TEXT("corner B"), B, FIntPoint(8, 6));

	// Negative direction gives the same box
	FromCentre(FIntPoint(5, 5), FIntPoint(2, 4), A, B);
	TestEqual(TEXT("mirrored A"), A, FIntPoint(2, 4));
	TestEqual(TEXT("mirrored B"), B, FIntPoint(8, 6));

	// Degenerate: cursor on centre = 1x1
	FromCentre(FIntPoint(3, -2), FIntPoint(3, -2), A, B);
	TestEqual(TEXT("1x1 A"), A, FIntPoint(3, -2));
	TestEqual(TEXT("1x1 B"), B, FIntPoint(3, -2));

	// Symmetric about the centre, odd sizeesol
	FromCentre(FIntPoint(0, 0), FIntPoint(-3, 2), A, B);
	TestEqual(TEXT("symmetric X"), A.X, -B.X);
	TestEqual(TEXT("symmetric Y"), A.Y, -B.Y);
	TestEqual(TEXT("odd width cells"), InkFoldTileShapes::RectangleFilled(A, B).Num(), 7 * 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldResolveShapeTest, "InkFold.Shapes.ResolveDrag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldResolveShapeTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldTileShapes;
	FIntPoint A, B;

	// No modifiers: unchanged
	ResolveDragBox(FIntPoint(1, 2), FIntPoint(7, 4), false, false, A, B);
	TestEqual(TEXT("plain A"), A, FIntPoint(1, 2));
	TestEqual(TEXT("plain B"), B, FIntPoint(7, 4));

	// Constrain only
	ResolveDragBox(FIntPoint(1, 2), FIntPoint(7, 4), true, false, A, B);
	TestEqual(TEXT("constrain A"), A, FIntPoint(1, 2));
	TestEqual(TEXT("constrain B"), B, FIntPoint(7, 8));

	// From centre only
	ResolveDragBox(FIntPoint(5, 5), FIntPoint(8, 6), false, true, A, B);
	TestEqual(TEXT("centre A"), A, FIntPoint(2, 4));
	TestEqual(TEXT("centre B"), B, FIntPoint(8, 6));

	// Both: square about the centre
	ResolveDragBox(FIntPoint(5, 5), FIntPoint(8, 6), true, true, A, B);
	TestEqual(TEXT("both A"), A, FIntPoint(2, 2));
	TestEqual(TEXT("both B"), B, FIntPoint(8, 8));
	TestEqual(TEXT("both is 7x7"), RectangleFilled(A, B).Num(), 49);

	// Lines
	ResolveLineEnds(FIntPoint(0, 0), FIntPoint(10, 2), false, false, A, B);
	TestEqual(TEXT("line plain B"), B, FIntPoint(10, 2));
	ResolveLineEnds(FIntPoint(0, 0), FIntPoint(10, 2), true, false, A, B);
	TestEqual(TEXT("line constrained B"), B, FIntPoint(10, 0));
	ResolveLineEnds(FIntPoint(5, 5), FIntPoint(8, 7), true, true, A, B);
	TestEqual(TEXT("line centre+constrain B"), B, FIntPoint(8, 8));
	TestEqual(TEXT("line centre+constrain A"), A, FIntPoint(2, 2));
	TestEqual(TEXT("line from centre is odd length"), Line(A, B).Num(), 7);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
