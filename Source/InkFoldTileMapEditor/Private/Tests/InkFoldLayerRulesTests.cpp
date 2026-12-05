// InkFold. All Rights Reserved.
//
// Phase G1: automation tests for layer locks and the pure look numbers.
// Put in Private/Tests/. Run: Automation RunTests InkFold.Layers
// Not covered (no logic yet): lock enforcement in the mode, the layer-list UI, applying the dim in the viewport.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InkFoldLayerLocks.h"
#include "InkFoldLayerLook.h"
#include "InkFoldTileLayerRole.h"
#include "PaperTileLayer.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldLayerLocksTest, "InkFold.Layers.Locks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	bool FInkFoldLayerLocksTest::RunTest(const FString& Parameters)
{
	UPaperTileLayer* A = NewObject<UPaperTileLayer>(GetTransientPackage());
	UPaperTileLayer* B = NewObject<UPaperTileLayer>(GetTransientPackage());

	FInkFoldLayerLocks Locks;
	TestFalse(TEXT("unlocked by default"), Locks.IsLocked(A));

	TestTrue(TEXT("locking reports a change"), Locks.SetLocked(A, true));
	TestTrue(TEXT("A locked"), Locks.IsLocked(A));
	TestFalse(TEXT("locking again is not a change"), Locks.SetLocked(A, true));
	TestFalse(TEXT("B unaffected"), Locks.IsLocked(B));

	TestTrue(TEXT("unlocking reports a change"), Locks.SetLocked(A, false));
	TestFalse(TEXT("A unlocked"), Locks.IsLocked(A));
	TestFalse(TEXT("unlocking again is not a change"), Locks.SetLocked(A, false));

	TestTrue(TEXT("toggle returns the new state (locked)"), Locks.Toggle(B));
	TestTrue(TEXT("B locked"), Locks.IsLocked(B));
	TestFalse(TEXT("toggle returns the new state (unlocked)"), Locks.Toggle(B));
	TestFalse(TEXT("B unlocked"), Locks.IsLocked(B));

	// Two layers are independent
	Locks.SetLocked(A, true);
	Locks.SetLocked(B, true);
	Locks.SetLocked(A, false);
	TestFalse(TEXT("A unlocked"), Locks.IsLocked(A));
	TestTrue(TEXT("B still locked"), Locks.IsLocked(B));

	// Null is safe everywhere
	TestFalse(TEXT("null not locked"), Locks.IsLocked(nullptr));
	TestFalse(TEXT("null SetLocked is not a change"), Locks.SetLocked(nullptr, true));
	TestFalse(TEXT("null toggle"), Locks.Toggle(nullptr));

	Locks.Reset();
	TestFalse(TEXT("reset forgets B"), Locks.IsLocked(B));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldLayerLookTest, "InkFold.Layers.Look",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	bool FInkFoldLayerLookTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldLayerLook;

	auto Near = [](float A, float B) { return FMath::IsNearlyEqual(A, B, 1e-4f); };

	const FDimSettings Defaults;
	TestTrue(TEXT("selected, unlocked: full"), Near(BrightnessMultiplier(true, false, Defaults), 1.0f));
	TestTrue(TEXT("not selected: 50% dim"), Near(BrightnessMultiplier(false, false, Defaults), 0.5f));
	TestTrue(TEXT("selected but locked: 75% dim"), Near(BrightnessMultiplier(true, true, Defaults), 0.25f));
	TestTrue(TEXT("locked and not selected: stronger dim wins, no stacking"), Near(BrightnessMultiplier(false, true, Defaults), 0.25f));

	// Disabled: nothing is dimmed, locked or not
	FDimSettings Off;
	Off.bEnabled = false;
	for (bool bSel : { false, true })
	{
		for (bool bLock : { false, true })
		{
			TestTrue(TEXT("disabled: always 1"), Near(BrightnessMultiplier(bSel, bLock, Off), 1.0f));
		}
	}

	// Out-of-range settings are clamped
	FDimSettings Wild;
	Wild.NonSelectedMultiplier = 1.5f;
	Wild.LockedMultiplier = -0.3f;
	TestTrue(TEXT("above 1 clamps to 1"), Near(BrightnessMultiplier(false, false, Wild), 1.0f));
	TestTrue(TEXT("below 0 clamps to 0"), Near(BrightnessMultiplier(true, true, Wild), 0.0f));

	// Scaling keeps alpha, scales RGB, clamps the multiplier
	const FLinearColor Base(1.0f, 0.5f, 0.25f, 0.8f);
	const FLinearColor Half = ApplyBrightness(Base, 0.5f);
	TestTrue(TEXT("R halved"), Near(Half.R, 0.5f));
	TestTrue(TEXT("G halved"), Near(Half.G, 0.25f));
	TestTrue(TEXT("B halved"), Near(Half.B, 0.125f));
	TestTrue(TEXT("alpha kept"), Near(Half.A, 0.8f));
	TestTrue(TEXT("multiplier 1 is identity"), ApplyBrightness(Base, 1.0f) == Base);
	TestTrue(TEXT("multiplier above 1 is clamped (no brightening)"), ApplyBrightness(Base, 3.0f) == Base);
	TestTrue(TEXT("multiplier 0 is black with alpha kept"), Near(ApplyBrightness(Base, 0.0f).R, 0.0f) && Near(ApplyBrightness(Base, 0.0f).A, 0.8f));

	// Role tag colours: every role has its own opaque colour (a new role without a colour falls back to
	// the None grey and fails the distinctness check below, which is the reminder to add one)
	const UEnum* RoleEnum = StaticEnum<EInkFoldTileLayerRole>();
	if (!RoleEnum)
	{
		AddError(TEXT("EInkFoldTileLayerRole enum not found"));
		return false;
	}

	TArray<FLinearColor> Seen;
	for (int32 Index = 0; Index < RoleEnum->NumEnums() - 1; ++Index)   // last entry is the generated _MAX
	{
		const EInkFoldTileLayerRole Role = static_cast<EInkFoldTileLayerRole>(RoleEnum->GetValueByIndex(Index));
		const FLinearColor Color = RoleTagColor(Role);
		TestTrue(TEXT("role tag colour is opaque"), Near(Color.A, 1.0f));
		TestFalse(FString::Printf(TEXT("role %d has its own colour"), Index), Seen.Contains(Color));
		Seen.Add(Color);
	}
	TestTrue(TEXT("all roles covered"), Seen.Num() >= 11);
	TestTrue(TEXT("None is neutral grey"), Near(RoleTagColor(EInkFoldTileLayerRole::None).R, RoleTagColor(EInkFoldTileLayerRole::None).G));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS