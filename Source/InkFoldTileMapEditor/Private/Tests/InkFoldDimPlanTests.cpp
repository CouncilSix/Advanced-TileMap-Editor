// InkFold. All Rights Reserved.
//
// Phase G3 (retuned in G3b: 50% dim for non-selected layers, 75% dim for locked layers).
// Automation tests for the dim PLAN (pure). Put in Private/Tests/ (replaces the G3 file of the same name).
// Run: Automation RunTests InkFold.Layers
// Not covered (visual, manual checklist): that the dim shows in the viewport, and that the asset's real layer
// colours are restored after every proxy build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InkFoldLayerLook.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldDimPlanTest, "InkFold.Layers.DimPlan",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	bool FInkFoldDimPlanTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldLayerLook;

	auto Near = [](float A, float B) { return FMath::IsNearlyEqual(A, B, 1e-4f); };
	const FDimSettings Defaults;

	// The user's chosen defaults (G3b): 50% dim = brightness 0.5; 75% dim = brightness 0.25
	TestTrue(TEXT("default: dim enabled"), Defaults.bEnabled);
	TestTrue(TEXT("default: non-selected brightness 0.5 (50% dim)"), Near(Defaults.NonSelectedMultiplier, 0.5f));
	TestTrue(TEXT("default: locked brightness 0.25 (75% dim)"), Near(Defaults.LockedMultiplier, 0.25f));

	// Three layers, middle one selected, none locked: others 50% dim
	{
		const FDimPlan Plan = BuildDimPlan(1, { false, false, false }, Defaults);
		TestEqual(TEXT("one multiplier per layer"), Plan.Multipliers.Num(), 3);
		TestTrue(TEXT("layer 0 dimmed 50%"), Near(Plan.Multipliers[0], 0.5f));
		TestTrue(TEXT("selected layer full"), Near(Plan.Multipliers[1], 1.0f));
		TestTrue(TEXT("layer 2 dimmed 50%"), Near(Plan.Multipliers[2], 0.5f));
		TestFalse(TEXT("not an identity"), Plan.IsIdentity());
	}

	// Locks: locked dims to 75% (stronger wins, not 87.5% stacked), including the selected layer
	{
		const FDimPlan Plan = BuildDimPlan(1, { true, true, false }, Defaults);
		TestTrue(TEXT("locked, not selected: 75% dim, no stacking"), Near(Plan.Multipliers[0], 0.25f));
		TestTrue(TEXT("locked AND selected: 75% dim"), Near(Plan.Multipliers[1], 0.25f));
		TestTrue(TEXT("unlocked, not selected: 50% dim"), Near(Plan.Multipliers[2], 0.5f));
	}

	// Disabled: all 1 and an identity, whatever is locked
	{
		FDimSettings Off;
		Off.bEnabled = false;
		const FDimPlan Plan = BuildDimPlan(0, { true, false, true }, Off);
		TestEqual(TEXT("disabled keeps the layer count"), Plan.Multipliers.Num(), 3);
		TestTrue(TEXT("disabled is an identity"), Plan.IsIdentity());
	}

	// No valid selection: only locks dim
	{
		const FDimPlan None = BuildDimPlan(INDEX_NONE, { false, true, false }, Defaults);
		TestTrue(TEXT("no selection, unlocked: left alone"), Near(None.Multipliers[0], 1.0f));
		TestTrue(TEXT("no selection, locked: 75% dim"), Near(None.Multipliers[1], 0.25f));
		const FDimPlan TooHigh = BuildDimPlan(9, { false, false }, Defaults);
		TestTrue(TEXT("index past the end: identity"), TooHigh.IsIdentity());
	}

	// Single layer and empty map
	TestTrue(TEXT("single selected layer: identity"), BuildDimPlan(0, { false }, Defaults).IsIdentity());
	TestTrue(TEXT("empty map: identity"), BuildDimPlan(0, {}, Defaults).IsIdentity());

	// Change detection (what the viewport compares): equal when nothing changed, different when anything did
	{
		const FDimPlan Base = BuildDimPlan(1, { false, false, false }, Defaults);
		TestTrue(TEXT("same inputs: equal"), Base == BuildDimPlan(1, { false, false, false }, Defaults));
		TestTrue(TEXT("selection moved: different"), Base != BuildDimPlan(2, { false, false, false }, Defaults));
		TestTrue(TEXT("a lock changed: different"), Base != BuildDimPlan(1, { false, true, false }, Defaults));
		TestTrue(TEXT("a layer was added: different"), Base != BuildDimPlan(1, { false, false, false, false }, Defaults));
		FDimSettings Off;
		Off.bEnabled = false;
		TestTrue(TEXT("dim toggled off: different"), Base != BuildDimPlan(1, { false, false, false }, Off));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS