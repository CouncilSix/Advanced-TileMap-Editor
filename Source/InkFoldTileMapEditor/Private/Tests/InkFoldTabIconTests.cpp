// InkFold. All Rights Reserved.
//
// Phase H9b/H9e: automation test for the tab icon table (seven ids since H9e added Palette).
// Put in Private/Tests/. Run: Automation RunTests InkFold.Icons

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InkFoldIcons.h"
#include "InkFoldStyle.h"
#include "InkFoldTabIcons.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldTabIconTableTest, "InkFold.Icons.TabTable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldTabIconTableTest::RunTest(const FString& Parameters)
{
	const TArrayView<const InkFoldTabIcons::FTabIconSpec> Specs = InkFoldTabIcons::GetTabIconSpecs();
	TestEqual(TEXT("seven tab ids"), Specs.Num(), 7);

	// Brush names of every button icon, to prove the tab brushes never collide with them
	TSet<FString> ButtonBrushNames;
	for (const InkFoldIcons::FIconSpec& Button : InkFoldIcons::GetIconSpecs())
	{
		ButtonBrushNames.Add(InkFoldIcons::BrushNameFor(Button));
	}

	TSet<FString> Ids;
	TSet<FString> Brushes;
	for (const InkFoldTabIcons::FTabIconSpec& Spec : Specs)
	{
		TestFalse(TEXT("id not repeated"), Ids.Contains(Spec.Id));
		Ids.Add(Spec.Id);

		const FString Brush = InkFoldTabIcons::BrushNameFor(Spec);
		TestFalse(TEXT("brush name not repeated"), Brushes.Contains(Brush));
		Brushes.Add(Brush);
		TestTrue(TEXT("brush name has the prefix"), Brush.StartsWith(InkFoldTabIcons::BrushPrefix));
		TestFalse(TEXT("brush name is not a button brush"), ButtonBrushNames.Contains(Brush));

		TestTrue(TEXT("file stem under Icons/Tabs"), InkFoldTabIcons::FileStemFor(Spec).StartsWith(TEXT("Icons/Tabs/InkFoldTab_")));
		TestNull(TEXT("id is not a button icon id (convention 38)"), InkFoldIcons::FindSpec(Spec.Id));
		TestTrue(TEXT("fallback brush named"), FCString::Strlen(Spec.FallbackBrush) > 0);
		TestNotNull(TEXT("FindTabSpec finds it"), InkFoldTabIcons::FindTabSpec(Spec.Id));
		TestFalse(TEXT("GetTabIcon gives a style name"), FInkFoldStyle::GetTabIcon(Spec.Id).GetStyleName().IsNone());
	}

	TestNotNull(TEXT("Palette tab id exists"), InkFoldTabIcons::FindTabSpec(TEXT("Palette")));
	TestNull(TEXT("unknown id"), InkFoldTabIcons::FindTabSpec(TEXT("Nope")));
	TestNull(TEXT("null id"), InkFoldTabIcons::FindTabSpec(nullptr));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
