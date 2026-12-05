// InkFold. All Rights Reserved.
//
// Phase H5: automation tests for the settings sanitizer and the settings class. Put in Private/Tests/.
// Run: Automation RunTests InkFold.Settings
// Leave Editor Preferences at the defaults while running the full suite: InkFold.View.State asserts the default
// guide spacing (16) through a fresh FInkFoldEditorState, which now reads the preference.
// Not covered (editor glue, manual checklist): the preferences page, the state reading the values, the layer list
// height write-back.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include <limits>

#include "InkFoldEditorSettings.h"
#include "InkFoldLayerLook.h"
#include "InkFoldSettingsLogic.h"
#include "InkFoldViewAids.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldSettingsDimTest, "InkFold.Settings.Dim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldSettingsDimTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldSettings;
	auto Near = [](float A, float B) { return FMath::IsNearlyEqual(A, B, 1e-4f); };

	const float NaN = std::numeric_limits<float>::quiet_NaN();
	const float Inf = std::numeric_limits<float>::infinity();

	{
		const InkFoldLayerLook::FDimSettings S = SanitizeDim(true, 0.3f, 0.1f);
		TestTrue(TEXT("enabled kept"), S.bEnabled);
		TestTrue(TEXT("non-selected kept"), Near(S.NonSelectedMultiplier, 0.3f));
		TestTrue(TEXT("locked kept"), Near(S.LockedMultiplier, 0.1f));
	}
	{
		const InkFoldLayerLook::FDimSettings S = SanitizeDim(false, 2.0f, -1.0f);
		TestFalse(TEXT("disabled kept"), S.bEnabled);
		TestTrue(TEXT("above 1 clamps to 1"), Near(S.NonSelectedMultiplier, 1.0f));
		TestTrue(TEXT("below 0 clamps to 0"), Near(S.LockedMultiplier, 0.0f));
	}
	{
		const InkFoldLayerLook::FDimSettings S = SanitizeDim(true, NaN, Inf);
		TestTrue(TEXT("NaN falls back to the default"), Near(S.NonSelectedMultiplier, DefaultNonSelectedBrightness));
		TestTrue(TEXT("infinity falls back to the default"), Near(S.LockedMultiplier, DefaultLockedBrightness));
	}

	// Drift guard: the defaults here equal the defaults of the look settings the dim code was tuned with (G3b)
	const InkFoldLayerLook::FDimSettings Look;
	TestTrue(TEXT("default enabled matches"), Look.bEnabled == DefaultDimEnabled);
	TestTrue(TEXT("default non-selected matches"), Near(Look.NonSelectedMultiplier, DefaultNonSelectedBrightness));
	TestTrue(TEXT("default locked matches"), Near(Look.LockedMultiplier, DefaultLockedBrightness));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldSettingsViewTest, "InkFold.Settings.SpacingAndHeight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldSettingsViewTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldSettings;
	auto Near = [](float A, float B) { return FMath::IsNearlyEqual(A, B, 1e-4f); };

	TestEqual(TEXT("spacing kept"), SanitizeGuideSpacing(32), 32);
	TestEqual(TEXT("spacing clamps low"), SanitizeGuideSpacing(0), 1);
	TestEqual(TEXT("spacing clamps negative"), SanitizeGuideSpacing(-7), 1);
	TestEqual(TEXT("spacing clamps high"), SanitizeGuideSpacing(99999), 1024);
	TestEqual(TEXT("default spacing is the view-aid default"), DefaultGuideSpacing, InkFoldGuides::DefaultSpacing);

	TestTrue(TEXT("height kept"), Near(SanitizeListHeight(300.0f), 300.0f));
	TestTrue(TEXT("height clamps low"), Near(SanitizeListHeight(5.0f), MinLayerListHeight));
	TestTrue(TEXT("height clamps high"), Near(SanitizeListHeight(99999.0f), MaxLayerListHeight));
	TestTrue(TEXT("NaN height gives the default"), Near(SanitizeListHeight(std::numeric_limits<float>::quiet_NaN()), DefaultLayerListHeight));
	TestTrue(TEXT("infinite height gives the default"), Near(SanitizeListHeight(std::numeric_limits<float>::infinity()), DefaultLayerListHeight));
	TestTrue(TEXT("default height is inside its own range"), DefaultLayerListHeight >= MinLayerListHeight && DefaultLayerListHeight <= MaxLayerListHeight);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldSettingsClassTest, "InkFold.Settings.ClassIsUsable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldSettingsClassTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldSettings;

	const UInkFoldEditorSettings* Settings = GetDefault<UInkFoldEditorSettings>();
	if (!TestNotNull(TEXT("settings object exists"), Settings))
	{
		return true;
	}

	// Whatever the user has configured, the sanitized values are always in range.
	const InkFoldLayerLook::FDimSettings Dim = SanitizeDim(Settings->bDimOtherLayers, Settings->NonSelectedBrightness, Settings->LockedBrightness);
	TestTrue(TEXT("non-selected in 0..1"), Dim.NonSelectedMultiplier >= 0.0f && Dim.NonSelectedMultiplier <= 1.0f);
	TestTrue(TEXT("locked in 0..1"), Dim.LockedMultiplier >= 0.0f && Dim.LockedMultiplier <= 1.0f);

	const int32 Spacing = SanitizeGuideSpacing(Settings->DefaultGuideSpacing);
	TestTrue(TEXT("spacing in range"), Spacing >= InkFoldGuides::MinSpacing && Spacing <= InkFoldGuides::MaxSpacing);

	const float Height = SanitizeListHeight(Settings->LayerListHeight);
	TestTrue(TEXT("height in range"), Height >= MinLayerListHeight && Height <= MaxLayerListHeight);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
