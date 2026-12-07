// InkFold. All Rights Reserved.
//
// Phase H11: automation tests for the collision overlay planning and the editor-state toggle.
// Put in Private/Tests/. Run: Automation RunTests InkFold.Collision
// Not covered (needs a tile sheet texture or UI, manual checklist): a tile that REALLY carries collision shapes
// (UPaperTileSet::PerTileData is only allocated when the set has a tile sheet), the canvas draw, the cache,
// the View aids toggle.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InkFoldCollisionOverlay.h"
#include "InkFoldEditorState.h"
#include "PaperTileLayer.h"
#include "PaperTileSet.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldCollisionRunsTest, "InkFold.Collision.Runs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldCollisionRunsTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldCollision;

	// 5x2 grid:   X X . X X
	//             . . X . .
	auto Hit = [](int32 X, int32 Y)
	{
		return (Y == 0 && X != 2) || (Y == 1 && X == 2);
	};

	{
		const TArray<FRun> Runs = PlanRuns(5, 2, true, Hit);
		if (TestEqual(TEXT("three runs"), Runs.Num(), 3))
		{
			TestEqual(TEXT("run 0 row"), Runs[0].Y, 0);
			TestEqual(TEXT("run 0 start"), Runs[0].X0, 0);
			TestEqual(TEXT("run 0 end (exclusive)"), Runs[0].X1, 2);
			TestEqual(TEXT("run 1 start (a gap splits runs)"), Runs[1].X0, 3);
			TestEqual(TEXT("run 1 end reaches the right edge"), Runs[1].X1, 5);
			TestEqual(TEXT("run 2 row"), Runs[2].Y, 1);
			TestEqual(TEXT("run 2 start"), Runs[2].X0, 2);
			TestEqual(TEXT("run 2 end"), Runs[2].X1, 3);
		}
	}

	TestEqual(TEXT("a layer that does not collide plans nothing"), PlanRuns(5, 2, false, Hit).Num(), 0);
	TestEqual(TEXT("zero width"), PlanRuns(0, 2, true, Hit).Num(), 0);
	TestEqual(TEXT("zero height"), PlanRuns(5, 0, true, Hit).Num(), 0);
	TestEqual(TEXT("negative size"), PlanRuns(-3, -3, true, Hit).Num(), 0);

	{
		const TArray<FRun> Full = PlanRuns(4, 3, true, [](int32, int32) { return true; });
		if (TestEqual(TEXT("a full grid is one run per row"), Full.Num(), 3))
		{
			TestEqual(TEXT("full row start"), Full[0].X0, 0);
			TestEqual(TEXT("full row end"), Full[0].X1, 4);
		}
	}
	TestEqual(TEXT("no hits, no runs"), PlanRuns(4, 3, true, [](int32, int32) { return false; }).Num(), 0);

	// The lookup is never asked about a cell outside the grid
	bool bOutOfBounds = false;
	PlanRuns(3, 2, true, [&bOutOfBounds](int32 X, int32 Y)
		{
			bOutOfBounds |= (X < 0 || Y < 0 || X >= 3 || Y >= 2);
			return true;
		});
	TestFalse(TEXT("lookup stays inside the grid"), bOutOfBounds);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldCollisionLayerTest, "InkFold.Collision.Layer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldCollisionLayerTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldCollision;

	TestFalse(TEXT("empty cell has no collision"), TileHasCollision(FPaperTileInfo()));

	// A transient tile set has no tile sheet, so it has no per-tile data: no tile can carry collision [I]
	UPaperTileSet* Set = NewObject<UPaperTileSet>(GetTransientPackage());
	FPaperTileInfo Tile;
	Tile.TileSet = Set;
	Tile.PackedTileIndex = 3;
	TestFalse(TEXT("tile without metadata"), TileHasCollision(Tile));
	Tile.ToggleFlag(EPaperTileFlags::FlipHorizontal);
	TestFalse(TEXT("flip flags do not break the lookup"), TileHasCollision(Tile));

	FPaperTileInfo Dangling;
	Dangling.PackedTileIndex = 3;
	TestFalse(TEXT("tile index without a tile set"), TileHasCollision(Dangling));

	TestEqual(TEXT("null layer plans nothing"), PlanForLayer(nullptr).Num(), 0);

	UPaperTileLayer* Layer = NewObject<UPaperTileLayer>(GetTransientPackage());
	Layer->DestructiveAllocateMap(4, 4);
	Layer->SetLayerCollides(true);
	Layer->SetCell(1, 1, Tile);
	TestEqual(TEXT("colliding layer, but its only tile has no collision shapes"), PlanForLayer(Layer).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldCollisionStateTest, "InkFold.Collision.State",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldCollisionStateTest::RunTest(const FString& Parameters)
{
	FInkFoldEditorState State;
	int32 NumNotifications = 0;
	State.OnChanged.AddLambda([&NumNotifications]() { ++NumNotifications; });

	TestFalse(TEXT("off by default"), State.IsCollisionOverlayEnabled());

	State.SetCollisionOverlayEnabled(true);
	TestTrue(TEXT("on"), State.IsCollisionOverlayEnabled());
	TestEqual(TEXT("one notification"), NumNotifications, 1);

	State.SetCollisionOverlayEnabled(true);
	TestEqual(TEXT("same value: no notification"), NumNotifications, 1);

	State.SetCollisionOverlayEnabled(false);
	TestFalse(TEXT("off again"), State.IsCollisionOverlayEnabled());
	TestEqual(TEXT("two notifications"), NumNotifications, 2);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
