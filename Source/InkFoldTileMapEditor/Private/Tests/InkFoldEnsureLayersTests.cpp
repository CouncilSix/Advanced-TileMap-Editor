// InkFold. All Rights Reserved.
//
// F6: automation tests for FInkFoldTileMapEditorUtils::EnsureDefaultLayersOnAsset on transient maps
// (previously only checked by hand, V1). Run: Automation RunTests InkFold.Layers
//
// [U] until run: the "tile survives conversion" check relies on CopyPropertiesForUnrelatedObjects carrying
// the private tile data (V1 verified it by hand, N11); the undo/redo check assumes a transient
// RF_Transactional map records its TileLayers array like the selection object does (N26/N28).

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Editor.h"
#include "Editor/Transactor.h"
#include "InkFoldTileLayer.h"
#include "InkFoldTileLayerRole.h"
#include "InkFoldTileMapEditorUtils.h"
#include "PaperTileLayer.h"
#include "PaperTileMap.h"
#include "PaperTileSet.h"
#include "UObject/Package.h"

namespace InkFoldEnsureTests
{
	struct FSpec { const TCHAR* Name; EInkFoldTileLayerRole Role; };

	// Top -> bottom, same as the utility's spec table.
	static const FSpec Expected[10] = {
		{ TEXT("Markers"),      EInkFoldTileLayerRole::Markers },
		{ TEXT("Overhead"),     EInkFoldTileLayerRole::Overhead },
		{ TEXT("Wall_Decor"),   EInkFoldTileLayerRole::WallDecor },
		{ TEXT("Walls"),        EInkFoldTileLayerRole::Walls },
		{ TEXT("Shadows"),      EInkFoldTileLayerRole::Shadows },
		{ TEXT("Foliage"),      EInkFoldTileLayerRole::Foliage },
		{ TEXT("Ground_Decor"), EInkFoldTileLayerRole::GroundDecor },
		{ TEXT("Ground"),       EInkFoldTileLayerRole::Ground },
		{ TEXT("BelowGround"),  EInkFoldTileLayerRole::BelowGround },
		{ TEXT("Background"),   EInkFoldTileLayerRole::Background },
	};

	static UPaperTileMap* MakeMap(int32 W, int32 H)
	{
		UPaperTileMap* Map = NewObject<UPaperTileMap>(GetTransientPackage());
		Map->SetFlags(RF_Transactional);
		Map->MapWidth = W;
		Map->MapHeight = H;
		return Map;
	}

	/** Checks the full expected stack. Returns false (after reporting through Test) on the first problem. */
	static bool CheckStack(FAutomationTestBase& Test, const UPaperTileMap* Map, const TCHAR* Context)
	{
		if (Map->TileLayers.Num() != 10)
		{
			Test.AddError(FString::Printf(TEXT("%s: expected 10 layers, found %d"), Context, Map->TileLayers.Num()));
			return false;
		}
		for (int32 i = 0; i < 10; ++i)
		{
			const UInkFoldTileLayer* Typed = Cast<UInkFoldTileLayer>(Map->TileLayers[i].Get());
			if (!Typed)
			{
				Test.AddError(FString::Printf(TEXT("%s: layer %d is not a UInkFoldTileLayer"), Context, i));
				return false;
			}
			if (Typed->LayerName.ToString() != Expected[i].Name || Typed->LayerRole != Expected[i].Role)
			{
				Test.AddError(FString::Printf(TEXT("%s: layer %d is '%s', expected '%s' (or wrong role)"),
					Context, i, *Typed->LayerName.ToString(), Expected[i].Name));
				return false;
			}
		}
		return true;
	}
}

using namespace InkFoldEnsureTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldEnsureEmptyMapTest, "InkFold.Layers.EnsureEmptyMap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldEnsureEmptyMapTest::RunTest(const FString& Parameters)
{
	if (!GEditor || !GEditor->Trans)
	{
		AddError(TEXT("No editor transaction buffer"));
		return false;
	}

	UPaperTileMap* Map = MakeMap(4, 3);

	const int32 Q0 = GEditor->Trans->GetQueueLength();
	TestTrue(TEXT("first call changes something"), FInkFoldTileMapEditorUtils::EnsureDefaultLayersOnAsset(Map));
	TestEqual(TEXT("one undo entry"), GEditor->Trans->GetQueueLength(), Q0 + 1);
	if (!CheckStack(*this, Map, TEXT("after first call")))
	{
		return true;   // errors already reported
	}

	// Allocated to the map size; collision defaults only on Ground and Walls
	for (const UPaperTileLayer* Layer : Map->TileLayers)
	{
		TestEqual(TEXT("layer width = map width"), Layer->GetLayerWidth(), 4);
		TestEqual(TEXT("layer height = map height"), Layer->GetLayerHeight(), 3);
	}
	TestTrue(TEXT("Walls collides"), Map->TileLayers[3]->GetLayerCollides());
	TestTrue(TEXT("Ground collides"), Map->TileLayers[7]->GetLayerCollides());
	TestFalse(TEXT("Markers does not collide"), Map->TileLayers[0]->GetLayerCollides());
	TestFalse(TEXT("Background does not collide"), Map->TileLayers[9]->GetLayerCollides());

	// Second call: nothing to do, returns false, opens NO transaction
	const int32 Q1 = GEditor->Trans->GetQueueLength();
	TestFalse(TEXT("second call is a no-op"), FInkFoldTileMapEditorUtils::EnsureDefaultLayersOnAsset(Map));
	TestEqual(TEXT("no entry for a no-op"), GEditor->Trans->GetQueueLength(), Q1);
	TestEqual(TEXT("still 10 layers"), Map->TileLayers.Num(), 10);

	// Null map is safe
	TestFalse(TEXT("null map"), FInkFoldTileMapEditorUtils::EnsureDefaultLayersOnAsset(nullptr));

	// Undo removes all ten in one step; redo restores them
	GEditor->UndoTransaction();
	TestEqual(TEXT("undo: layers gone"), Map->TileLayers.Num(), 0);
	GEditor->RedoTransaction();
	TestEqual(TEXT("redo: layers back"), Map->TileLayers.Num(), 10);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldEnsureConvertTest, "InkFold.Layers.EnsureConvertsPlainLayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldEnsureConvertTest::RunTest(const FString& Parameters)
{
	UPaperTileSet* Set = NewObject<UPaperTileSet>(GetTransientPackage());
	UPaperTileMap* Map = MakeMap(4, 4);

	// A plain layer with a default name in a different case, holding one tile, and selected.
	UPaperTileLayer* Plain = NewObject<UPaperTileLayer>(Map);
	Plain->LayerName = FText::FromString(TEXT("ground"));
	Plain->DestructiveAllocateMap(4, 4);
	FPaperTileInfo Tile;
	Tile.TileSet = Set;
	Tile.PackedTileIndex = 5;
	Plain->SetCell(1, 1, Tile);
	Map->TileLayers.Add(Plain);
	Map->SelectedLayerIndex = 0;

	TestTrue(TEXT("changes something"), FInkFoldTileMapEditorUtils::EnsureDefaultLayersOnAsset(Map));
	if (!CheckStack(*this, Map, TEXT("after convert")))
	{
		return true;
	}

	TestFalse(TEXT("plain layer is no longer in the map"), Map->TileLayers.Contains(Plain));

	const UPaperTileLayer* Ground = Map->TileLayers[7];
	TestTrue(TEXT("tile survived the conversion [U until run]"), Ground->GetCell(1, 1) == Tile);
	TestFalse(TEXT("other cells stay empty"), Ground->GetCell(0, 0).IsValid());
	TestEqual(TEXT("selection follows the layer"), Map->SelectedLayerIndex, 7);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldEnsureFixRoleTest, "InkFold.Layers.EnsureFixesRole",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldEnsureFixRoleTest::RunTest(const FString& Parameters)
{
	UPaperTileMap* Map = MakeMap(3, 3);

	// A typed layer with the right name and the wrong role keeps its identity; only the role is corrected.
	UInkFoldTileLayer* Walls = NewObject<UInkFoldTileLayer>(Map);
	Walls->LayerName = FText::FromString(TEXT("Walls"));
	Walls->LayerRole = EInkFoldTileLayerRole::Ground;
	Walls->DestructiveAllocateMap(3, 3);
	Map->TileLayers.Add(Walls);

	TestTrue(TEXT("changes something"), FInkFoldTileMapEditorUtils::EnsureDefaultLayersOnAsset(Map));
	if (!CheckStack(*this, Map, TEXT("after role fix")))
	{
		return true;
	}

	TestTrue(TEXT("same object kept"), Map->TileLayers[3].Get() == Walls);
	TestTrue(TEXT("role corrected"), Walls->LayerRole == EInkFoldTileLayerRole::Walls);

	// A map that is already complete is a no-op
	TestFalse(TEXT("second call no-op"), FInkFoldTileMapEditorUtils::EnsureDefaultLayersOnAsset(Map));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
