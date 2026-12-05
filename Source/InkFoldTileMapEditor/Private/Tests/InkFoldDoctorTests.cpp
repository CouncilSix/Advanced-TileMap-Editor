// InkFold. All Rights Reserved.
//
// Phase H1: automation tests for the Map Doctor (read-only lint). Run: Automation RunTests InkFold.Doctor
// [U] until run: SetCell storing a "dangling" cell (index but no tile set) unchanged; TArray::StableSort ordering.
// Not covered (UI glue, manual checklist): the Toolbox list, click-to-select-layer, Output Log lines.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InkFoldMapDoctor.h"
#include "InkFoldTileLayer.h"
#include "InkFoldTileLayerRole.h"
#include "InkFoldTileMapEditorUtils.h"
#include "PaperTileLayer.h"
#include "PaperTileMap.h"
#include "PaperTileSet.h"
#include "UObject/Package.h"

namespace InkFoldDoctorTests
{
	static UPaperTileMap* MakeMap(int32 W, int32 H)
	{
		UPaperTileMap* Map = NewObject<UPaperTileMap>(GetTransientPackage());
		Map->SetFlags(RF_Transactional);
		Map->MapWidth = W;
		Map->MapHeight = H;
		return Map;
	}

	static UPaperTileLayer* AddPlainLayer(UPaperTileMap* Map, const TCHAR* Name, int32 W, int32 H)
	{
		UPaperTileLayer* Layer = NewObject<UPaperTileLayer>(Map);
		Layer->LayerName = FText::FromString(Name);
		Layer->DestructiveAllocateMap(W, H);
		Map->TileLayers.Add(Layer);
		return Layer;
	}

	static int32 CountCode(const TArray<FInkFoldDoctorIssue>& Issues, EInkFoldDoctorCode Code)
	{
		int32 Num = 0;
		for (const FInkFoldDoctorIssue& Issue : Issues)
		{
			Num += (Issue.Code == Code) ? 1 : 0;
		}
		return Num;
	}

	static const FInkFoldDoctorIssue* FindCode(const TArray<FInkFoldDoctorIssue>& Issues, EInkFoldDoctorCode Code)
	{
		return Issues.FindByPredicate([Code](const FInkFoldDoctorIssue& Issue) { return Issue.Code == Code; });
	}

	static int32 CountSeverity(const TArray<FInkFoldDoctorIssue>& Issues, EInkFoldDoctorSeverity Severity)
	{
		int32 Num = 0;
		for (const FInkFoldDoctorIssue& Issue : Issues)
		{
			Num += (Issue.Severity == Severity) ? 1 : 0;
		}
		return Num;
	}
}

using namespace InkFoldDoctorTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldDoctorBasicsTest, "InkFold.Doctor.Basics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldDoctorBasicsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("null map: no issues"), InkFoldDoctor::Run(nullptr).Num(), 0);

	UPaperTileMap* Empty = MakeMap(4, 4);
	const TArray<FInkFoldDoctorIssue> Issues = InkFoldDoctor::Run(Empty);
	TestEqual(TEXT("no layers: exactly one issue"), Issues.Num(), 1);
	TestEqual(TEXT("no layers: its code"), CountCode(Issues, EInkFoldDoctorCode::NoLayers), 1);

	// Describe never returns empty text for a real issue
	TestFalse(TEXT("describe NoLayers"), InkFoldDoctor::Describe(Issues[0]).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldDoctorStandardStackTest, "InkFold.Doctor.StandardStack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldDoctorStandardStackTest::RunTest(const FString& Parameters)
{
	UPaperTileMap* Map = MakeMap(4, 3);
	FInkFoldTileMapEditorUtils::EnsureDefaultLayersOnAsset(Map);

	// Drift guard: the Doctor's table must equal what Ensure Default Layers builds
	const TArrayView<const InkFoldDoctor::FStandardLayer> Standard = InkFoldDoctor::GetStandardLayers();
	if (!TestEqual(TEXT("standard table size = layers Ensure created"), Standard.Num(), Map->TileLayers.Num()))
	{
		return true;
	}
	for (int32 Index = 0; Index < Standard.Num(); ++Index)
	{
		const UInkFoldTileLayer* Typed = Cast<UInkFoldTileLayer>(Map->TileLayers[Index].Get());
		if (!Typed || Typed->LayerName.ToString() != Standard[Index].Name || Typed->LayerRole != Standard[Index].Role)
		{
			AddError(FString::Printf(TEXT("standard table differs from Ensure Default Layers at index %d"), Index));
			return true;
		}
	}

	// A fresh, complete map has notes only: 8 plain empties + Ground/Walls "collide but empty"
	const TArray<FInkFoldDoctorIssue> Issues = InkFoldDoctor::Run(Map);
	TestEqual(TEXT("no errors"), CountSeverity(Issues, EInkFoldDoctorSeverity::Error), 0);
	TestEqual(TEXT("no warnings"), CountSeverity(Issues, EInkFoldDoctorSeverity::Warning), 0);
	TestEqual(TEXT("8 empty layers"), CountCode(Issues, EInkFoldDoctorCode::EmptyLayer), 8);
	TestEqual(TEXT("2 collide-but-empty layers"), CountCode(Issues, EInkFoldDoctorCode::CollidesButEmpty), 2);
	TestEqual(TEXT("nothing else"), Issues.Num(), 10);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldDoctorStandardProblemsTest, "InkFold.Doctor.StandardProblems",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldDoctorStandardProblemsTest::RunTest(const FString& Parameters)
{
	// Missing layer
	{
		UPaperTileMap* Map = MakeMap(3, 3);
		FInkFoldTileMapEditorUtils::EnsureDefaultLayersOnAsset(Map);
		const int32 Foliage = 5;
		Map->TileLayers.RemoveAt(Foliage);
		const TArray<FInkFoldDoctorIssue> Issues = InkFoldDoctor::Run(Map);
		TestEqual(TEXT("one missing layer"), CountCode(Issues, EInkFoldDoctorCode::MissingStandardLayer), 1);
		const FInkFoldDoctorIssue* Missing = FindCode(Issues, EInkFoldDoctorCode::MissingStandardLayer);
		if (Missing)
		{
			TestEqual(TEXT("it is Foliage"), Missing->LayerName, FString(TEXT("Foliage")));
			TestEqual(TEXT("no layer index for a missing layer"), Missing->LayerIndex, (int32)INDEX_NONE);
		}
		TestEqual(TEXT("removal of one layer is not an order problem"), CountCode(Issues, EInkFoldDoctorCode::LayersOutOfOrder), 0);
	}

	// Plain layer with a standard name (different case); the other nine are missing
	{
		UPaperTileMap* Map = MakeMap(3, 3);
		AddPlainLayer(Map, TEXT("ground"), 3, 3);
		const TArray<FInkFoldDoctorIssue> Issues = InkFoldDoctor::Run(Map);
		TestEqual(TEXT("plain standard layer"), CountCode(Issues, EInkFoldDoctorCode::PlainStandardLayer), 1);
		TestEqual(TEXT("nine missing"), CountCode(Issues, EInkFoldDoctorCode::MissingStandardLayer), 9);
	}

	// Wrong role
	{
		UPaperTileMap* Map = MakeMap(3, 3);
		UInkFoldTileLayer* Walls = NewObject<UInkFoldTileLayer>(Map);
		Walls->LayerName = FText::FromString(TEXT("Walls"));
		Walls->LayerRole = EInkFoldTileLayerRole::Ground;
		Walls->DestructiveAllocateMap(3, 3);
		Map->TileLayers.Add(Walls);
		TestEqual(TEXT("wrong role"), CountCode(InkFoldDoctor::Run(Map), EInkFoldDoctorCode::WrongRole), 1);
	}

	// Order: swap Walls (3) and Ground (7); the first inversion is Shadows (index 4) which should be below Walls
	{
		UPaperTileMap* Map = MakeMap(3, 3);
		FInkFoldTileMapEditorUtils::EnsureDefaultLayersOnAsset(Map);
		Map->TileLayers.Swap(3, 7);
		const TArray<FInkFoldDoctorIssue> Issues = InkFoldDoctor::Run(Map);
		TestEqual(TEXT("exactly one order issue (first inversion only)"), CountCode(Issues, EInkFoldDoctorCode::LayersOutOfOrder), 1);
		const FInkFoldDoctorIssue* Order = FindCode(Issues, EInkFoldDoctorCode::LayersOutOfOrder);
		if (Order)
		{
			TestEqual(TEXT("layer index"), Order->LayerIndex, 4);
			TestEqual(TEXT("layer name"), Order->LayerName, FString(TEXT("Shadows")));
			TestEqual(TEXT("other name"), Order->OtherName, FString(TEXT("Walls")));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldDoctorContentTest, "InkFold.Doctor.Content",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldDoctorContentTest::RunTest(const FString& Parameters)
{
	// Size mismatch: an error, sorted first, and the layer's content is not scanned
	{
		UPaperTileMap* Map = MakeMap(4, 4);
		AddPlainLayer(Map, TEXT("A"), 3, 3);
		const TArray<FInkFoldDoctorIssue> Issues = InkFoldDoctor::Run(Map);
		const FInkFoldDoctorIssue* Mismatch = FindCode(Issues, EInkFoldDoctorCode::LayerSizeMismatch);
		if (TestNotNull(TEXT("size mismatch reported"), Mismatch))
		{
			TestEqual(TEXT("layer size"), Mismatch->LayerSize, FIntPoint(3, 3));
			TestEqual(TEXT("map size"), Mismatch->MapSize, FIntPoint(4, 4));
			TestTrue(TEXT("is an error"), Mismatch->Severity == EInkFoldDoctorSeverity::Error);
		}
		TestTrue(TEXT("errors are listed first"), Issues[0].Severity == EInkFoldDoctorSeverity::Error);
		TestEqual(TEXT("no empty-layer note for a skipped layer"), CountCode(Issues, EInkFoldDoctorCode::EmptyLayer), 0);
	}

	// Dangling tile set: tile index without a tile set
	{
		UPaperTileMap* Map = MakeMap(4, 4);
		UPaperTileLayer* Layer = AddPlainLayer(Map, TEXT("A"), 4, 4);
		FPaperTileInfo Dangling;
		Dangling.PackedTileIndex = 3;
		Layer->SetCell(2, 1, Dangling);
		const TArray<FInkFoldDoctorIssue> Issues = InkFoldDoctor::Run(Map);
		const FInkFoldDoctorIssue* Issue = FindCode(Issues, EInkFoldDoctorCode::DanglingTileSet);
		if (TestNotNull(TEXT("dangling reported [U until run]"), Issue))
		{
			TestEqual(TEXT("count"), Issue->Count, 1);
			TestEqual(TEXT("first cell"), Issue->FirstCell, FIntPoint(2, 1));
			TestTrue(TEXT("is an error"), Issue->Severity == EInkFoldDoctorSeverity::Error);
		}
		TestEqual(TEXT("a layer holding only dangling tiles is not 'empty'"), CountCode(Issues, EInkFoldDoctorCode::EmptyLayer), 0);
	}

	// Tile index outside its tile set (a transient set has no sheet, so every index is out of range)
	{
		UPaperTileSet* Set = NewObject<UPaperTileSet>(GetTransientPackage());
		UPaperTileMap* Map = MakeMap(4, 4);
		UPaperTileLayer* Layer = AddPlainLayer(Map, TEXT("A"), 4, 4);
		FPaperTileInfo Tile;
		Tile.TileSet = Set;
		Tile.PackedTileIndex = 5;
		Layer->SetCell(0, 0, Tile);
		Layer->SetCell(1, 0, Tile);
		const TArray<FInkFoldDoctorIssue> Issues = InkFoldDoctor::Run(Map);
		const FInkFoldDoctorIssue* Issue = FindCode(Issues, EInkFoldDoctorCode::TileOutOfRange);
		if (TestNotNull(TEXT("out of range reported"), Issue))
		{
			TestEqual(TEXT("count"), Issue->Count, 2);
			TestEqual(TEXT("first cell (row-major)"), Issue->FirstCell, FIntPoint(0, 0));
			TestTrue(TEXT("is a warning"), Issue->Severity == EInkFoldDoctorSeverity::Warning);
		}
		TestEqual(TEXT("layer has tiles: not empty"), CountCode(Issues, EInkFoldDoctorCode::EmptyLayer), 0);
	}

	// Collision with no tiles replaces the plain empty note
	{
		UPaperTileMap* Map = MakeMap(3, 3);
		AddPlainLayer(Map, TEXT("A"), 3, 3)->SetLayerCollides(true);
		const TArray<FInkFoldDoctorIssue> Issues = InkFoldDoctor::Run(Map);
		TestEqual(TEXT("collides but empty"), CountCode(Issues, EInkFoldDoctorCode::CollidesButEmpty), 1);
		TestEqual(TEXT("no duplicate empty note"), CountCode(Issues, EInkFoldDoctorCode::EmptyLayer), 0);
	}

	// Read-only: running the Doctor changes nothing
	{
		UPaperTileMap* Map = MakeMap(3, 3);
		AddPlainLayer(Map, TEXT("A"), 3, 3);
		const int32 Before = Map->TileLayers.Num();
		InkFoldDoctor::Run(Map);
		TestEqual(TEXT("layer count unchanged"), Map->TileLayers.Num(), Before);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
