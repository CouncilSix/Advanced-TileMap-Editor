// InkFold. All Rights Reserved.
//
// F6: automation tests for FInkFoldBrush (previously untested).
// Run: Automation RunTests InkFold.Brush
//
// NOT covered ([U]): the in-range branch of FromTileSet (cells that map to real tiles), because it needs
// a tile set with a tile sheet texture whose GetImportedSize() is non-zero, and building one in a test
// depends on UTexture2D internals not verified on 5.7. Covered here: every guard, the out-of-range
// branch (no sheet means zero tile counts), and SetSingle/IsValid.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InkFoldEditorState.h"
#include "PaperTileLayer.h"
#include "PaperTileSet.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldBrushFromTileSetTest, "InkFold.Brush.FromTileSet",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldBrushFromTileSetTest::RunTest(const FString& Parameters)
{
	UPaperTileSet* Set = NewObject<UPaperTileSet>(GetTransientPackage());

	TestFalse(TEXT("null tile set: invalid"), FInkFoldBrush::FromTileSet(nullptr, FIntPoint(0, 0), FIntPoint(2, 2)).IsValid());
	TestFalse(TEXT("zero width: invalid"), FInkFoldBrush::FromTileSet(Set, FIntPoint(0, 0), FIntPoint(0, 2)).IsValid());
	TestFalse(TEXT("zero height: invalid"), FInkFoldBrush::FromTileSet(Set, FIntPoint(0, 0), FIntPoint(2, 0)).IsValid());
	TestFalse(TEXT("negative size: invalid"), FInkFoldBrush::FromTileSet(Set, FIntPoint(0, 0), FIntPoint(-1, 3)).IsValid());

	// No tile sheet: tile counts are 0, so every requested cell is out of range and stays empty,
	// but the brush keeps the requested rectangle.
	const FInkFoldBrush Brush = FInkFoldBrush::FromTileSet(Set, FIntPoint(1, 1), FIntPoint(2, 3));
	TestEqual(TEXT("width kept"), Brush.Width, 2);
	TestEqual(TEXT("height kept"), Brush.Height, 3);
	TestEqual(TEXT("cell count"), Brush.Cells.Num(), 6);
	TestTrue(TEXT("rectangle is valid"), Brush.IsValid());
	for (const FPaperTileInfo& Cell : Brush.Cells)
	{
		TestFalse(TEXT("out-of-range cells are empty"), Cell.IsValid());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldBrushBasicsTest, "InkFold.Brush.Basics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldBrushBasicsTest::RunTest(const FString& Parameters)
{
	UPaperTileSet* Set = NewObject<UPaperTileSet>(GetTransientPackage());

	FInkFoldBrush Empty;
	TestFalse(TEXT("default brush is invalid"), Empty.IsValid());

	FPaperTileInfo Tile;
	Tile.TileSet = Set;
	Tile.PackedTileIndex = 7;

	FInkFoldBrush Single;
	Single.SetSingle(Tile);
	TestTrue(TEXT("single brush valid"), Single.IsValid());
	TestEqual(TEXT("single width"), Single.Width, 1);
	TestEqual(TEXT("single height"), Single.Height, 1);
	TestTrue(TEXT("single tile stored"), Single.Get(0, 0) == Tile);

	// Calling SetSingle again replaces, never accumulates
	FPaperTileInfo Other = Tile;
	Other.PackedTileIndex = 9;
	Single.SetSingle(Other);
	TestEqual(TEXT("still one cell"), Single.Cells.Num(), 1);
	TestTrue(TEXT("tile replaced"), Single.Get(0, 0) == Other);

	// A cell array that does not match Width x Height is invalid
	FInkFoldBrush Broken;
	Broken.Width = 2;
	Broken.Height = 2;
	Broken.Cells.SetNum(3);
	TestFalse(TEXT("size mismatch: invalid"), Broken.IsValid());
	Broken.Cells.SetNum(4);
	TestTrue(TEXT("size match: valid"), Broken.IsValid());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
