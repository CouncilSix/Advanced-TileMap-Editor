// InkFold. All Rights Reserved.
//
// Phase H8: automation tests for the icon table and its pure rules (replaces the H6 file of the same name).
// Run: Automation RunTests InkFold.Icons
// [U] until run: FUICommandInfo::GetCommandName() / GetIcon().GetStyleName() (as in H6, [V] then).
// Not covered (visual / UI glue, manual checklist): that icons draw, the text fallbacks, the palette tag marker,
// the header buttons, icon set assignment in Editor Preferences.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/FileManager.h"
#include "InkFoldCommands.h"
#include "InkFoldIconSet.h"
#include "InkFoldIcons.h"
#include "InkFoldStyle.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldIconTableTest, "InkFold.Icons.Table",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldIconTableTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldIcons;
	const TArrayView<const FIconSpec> Specs = GetIconSpecs();
	TestEqual(TEXT("35 icon ids"), Specs.Num(), 35);

	TSet<FString> Ids;
	TSet<FString> BrushNames;
	int32 Groups[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
	for (const FIconSpec& Spec : Specs)
	{
		TestFalse(TEXT("id not repeated"), Ids.Contains(Spec.Id));
		TestFalse(TEXT("brush name not repeated"), BrushNames.Contains(BrushNameFor(Spec)));
		Ids.Add(Spec.Id);
		BrushNames.Add(BrushNameFor(Spec));
		TestTrue(TEXT("size positive"), Spec.Size > 0);
		++Groups[static_cast<int32>(Spec.Group)];

		const bool bTool = (Spec.Group == EIconGroup::Tool);
		TestEqual(TEXT("only tools carry a command name"), Spec.CommandName != nullptr, bTool);
		TestEqual(TEXT("large variant = tool"), Spec.bHasLargeVariant, bTool);
		TestTrue(TEXT("file stem has the prefix"), FileStemFor(Spec).StartsWith(TEXT("Icons/InkFold_")));
	}

	TestEqual(TEXT("tools"), Groups[static_cast<int32>(EIconGroup::Tool)], 11);
	TestEqual(TEXT("layer state"), Groups[static_cast<int32>(EIconGroup::LayerState)], 4);
	TestEqual(TEXT("layer actions"), Groups[static_cast<int32>(EIconGroup::LayerAction)], 7);
	TestEqual(TEXT("selection ops"), Groups[static_cast<int32>(EIconGroup::SelectionOp)], 4);
	TestEqual(TEXT("shape fill: four (user-stated)"), Groups[static_cast<int32>(EIconGroup::ShapeFill)], 4);
	TestEqual(TEXT("transform"), Groups[static_cast<int32>(EIconGroup::Transform)], 4);
	TestEqual(TEXT("header"), Groups[static_cast<int32>(EIconGroup::Header)], 0);
	TestEqual(TEXT("marker"), Groups[static_cast<int32>(EIconGroup::Marker)], 1);

	TestNotNull(TEXT("FindSpec Rectangle"), FindSpec(TEXT("Rectangle")));
	TestNotNull(TEXT("FindSpec OvalOutline"), FindSpec(TEXT("OvalOutline")));
	TestNull(TEXT("the H6-era shared id is gone"), FindSpec(TEXT("ShapeFilled")));
	TestNull(TEXT("unknown id"), FindSpec(TEXT("Nope")));
	TestNull(TEXT("null id"), FindSpec(nullptr));
	TestEqual(TEXT("tag marker is 8px"), FindSpec(TEXT("TileTag"))->Size, TagBadgeSize);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldIconCommandsTest, "InkFold.Icons.CommandNames",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldIconCommandsTest::RunTest(const FString& Parameters)
{
	FInkFoldCommands::Register();
	const FInkFoldCommands& C = FInkFoldCommands::Get();

	struct FPair
	{
		TSharedPtr<FUICommandInfo> Command;
		const TCHAR* Name;
	};
	const FPair Pairs[] = {
		{ C.SelectPaintTool,         TEXT("SelectPaintTool") },
		{ C.SelectEraseTool,         TEXT("SelectEraseTool") },
		{ C.SelectFillTool,          TEXT("SelectFillTool") },
		{ C.SelectEyeDropperTool,    TEXT("SelectEyeDropperTool") },
		{ C.SelectMoveTool,          TEXT("SelectMoveTool") },
		{ C.SelectMarqueeRectTool,   TEXT("SelectMarqueeRectTool") },
		{ C.SelectMarqueeEllipseTool,TEXT("SelectMarqueeEllipseTool") },
		{ C.SelectWandTool,          TEXT("SelectWandTool") },
		{ C.SelectLineTool,          TEXT("SelectLineTool") },
		{ C.SelectRectangleTool,     TEXT("SelectRectangleTool") },
		{ C.SelectOvalTool,          TEXT("SelectOvalTool") },
	};

	for (const FPair& Pair : Pairs)
	{
		if (!TestTrue(TEXT("command exists"), Pair.Command.IsValid()))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("%s: command name as expected"), Pair.Name), Pair.Command->GetCommandName() == FName(Pair.Name));

		const InkFoldIcons::FIconSpec* Row = nullptr;
		for (const InkFoldIcons::FIconSpec& Spec : InkFoldIcons::GetIconSpecs())
		{
			if (Spec.CommandName && FCString::Strcmp(Spec.CommandName, Pair.Name) == 0)
			{
				Row = &Spec;
				break;
			}
		}
		if (!TestNotNull(FString::Printf(TEXT("%s: has an icon row"), Pair.Name), Row))
		{
			continue;
		}

		TestTrue(FString::Printf(TEXT("%s: command icon name matches the registered brush name"), Pair.Name),
			Pair.Command->GetIcon().GetStyleName() == FName(*InkFoldIcons::BrushNameFor(*Row)));
		TestTrue(FString::Printf(TEXT("%s: command uses the InkFold style set"), Pair.Name),
			Pair.Command->GetIcon().GetStyleSetName() == FInkFoldStyle::GetStyleSetName());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldIconRulesTest, "InkFold.Icons.Rules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldIconRulesTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldIcons;

	// Source priority: icon set > PNG > SVG > none
	TestTrue(TEXT("icon set wins"), ChooseSource(true, true, true) == EIconSource::IconSet);
	TestTrue(TEXT("PNG beats SVG"), ChooseSource(false, true, true) == EIconSource::Png);
	TestTrue(TEXT("SVG alone"), ChooseSource(false, false, true) == EIconSource::Svg);
	TestTrue(TEXT("PNG alone"), ChooseSource(false, true, false) == EIconSource::Png);
	TestTrue(TEXT("icon set alone"), ChooseSource(true, false, false) == EIconSource::IconSet);
	TestTrue(TEXT("nothing = none (text fallback)"), ChooseSource(false, false, false) == EIconSource::None);

	// Shape icon ids follow tool and state (four icons)
	TestEqual(TEXT("rect filled"), FString(ShapeIconId(false, true)), FString(TEXT("RectFilled")));
	TestEqual(TEXT("rect outline"), FString(ShapeIconId(false, false)), FString(TEXT("RectOutline")));
	TestEqual(TEXT("oval filled"), FString(ShapeIconId(true, true)), FString(TEXT("OvalFilled")));
	TestEqual(TEXT("oval outline"), FString(ShapeIconId(true, false)), FString(TEXT("OvalOutline")));
	for (const bool bOval : { false, true })
	{
		for (const bool bFilled : { false, true })
		{
			TestNotNull(TEXT("every shape id is in the table"), FindSpec(ShapeIconId(bOval, bFilled)));
		}
	}

	// CheckFile
	TestTrue(TEXT("ok"), CheckFile(FIntPoint(16, 16), true, true, FIntPoint(16, 16)) == EFileCheck::Ok);
	TestTrue(TEXT("missing"), CheckFile(FIntPoint(16, 16), false, false, FIntPoint::ZeroValue) == EFileCheck::Missing);
	TestTrue(TEXT("unreadable"), CheckFile(FIntPoint(16, 16), true, false, FIntPoint::ZeroValue) == EFileCheck::Unreadable);
	TestTrue(TEXT("wrong size"), CheckFile(FIntPoint(16, 16), true, true, FIntPoint(17, 16)) == EFileCheck::WrongSize);

	// H9e: accepted PNG sizes (1x or 2x the author size, square only)
	TestTrue(TEXT("16 accepted for base 16"), IsAcceptedPngSize(FIntPoint(16, 16), 16));
	TestTrue(TEXT("32 accepted for base 16 (0.5x art)"), IsAcceptedPngSize(FIntPoint(32, 32), 16));
	TestTrue(TEXT("64 accepted for a 32 base (@2x file of 0.5x art)"), IsAcceptedPngSize(FIntPoint(64, 64), 32));
	TestTrue(TEXT("16 accepted for the 8 px tag marker (2x)"), IsAcceptedPngSize(FIntPoint(16, 16), 8));
	TestFalse(TEXT("24 is not accepted for base 16"), IsAcceptedPngSize(FIntPoint(24, 24), 16));
	TestFalse(TEXT("64 is not accepted for base 16"), IsAcceptedPngSize(FIntPoint(64, 64), 16));
	TestFalse(TEXT("non-square is not accepted"), IsAcceptedPngSize(FIntPoint(32, 16), 16));
	TestFalse(TEXT("zero base is not accepted"), IsAcceptedPngSize(FIntPoint(0, 0), 0));

	// Tag badge: top-right corner, refused on tiny tiles
	FVector2f Position = FVector2f::ZeroVector;
	TestTrue(TEXT("32px tile fits a badge"), TagBadgePosition(10.0f, 20.0f, 32.0f, 32.0f, Position));
	TestTrue(TEXT("x = right edge - badge - 1"), FMath::IsNearlyEqual(Position.X, 10.0f + 32.0f - TagBadgeSize - 1.0f));
	TestTrue(TEXT("y = top + 1"), FMath::IsNearlyEqual(Position.Y, 21.0f));
	TestFalse(TEXT("10px tile is too small"), TagBadgePosition(0.0f, 0.0f, 10.0f, 10.0f, Position));
	TestTrue(TEXT("12px tile is the smallest that fits"), TagBadgePosition(0.0f, 0.0f, 12.0f, 12.0f, Position));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldIconPngSizeTest, "InkFold.Icons.PngSize",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldIconPngSizeTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldIcons;

	auto MakeHeader = [](uint32 W, uint32 H)
	{
		TArray<uint8> Bytes = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A, 0, 0, 0, 13, 'I', 'H', 'D', 'R' };
		for (const uint32 Value : { W, H })
		{
			Bytes.Add(static_cast<uint8>(Value >> 24));
			Bytes.Add(static_cast<uint8>(Value >> 16));
			Bytes.Add(static_cast<uint8>(Value >> 8));
			Bytes.Add(static_cast<uint8>(Value));
		}
		return Bytes;
	};

	FIntPoint Size = FIntPoint::ZeroValue;
	TestTrue(TEXT("16x16 header read"), ReadPngSize(MakeHeader(16, 16), Size));
	TestEqual(TEXT("16x16 size"), Size, FIntPoint(16, 16));
	TestTrue(TEXT("32x16 header read"), ReadPngSize(MakeHeader(32, 16), Size));
	TestEqual(TEXT("32x16 size (big-endian)"), Size, FIntPoint(32, 16));
	TestTrue(TEXT("a size above 255 reads correctly"), ReadPngSize(MakeHeader(300, 1), Size));
	TestEqual(TEXT("300x1"), Size, FIntPoint(300, 1));

	TArray<uint8> BadSignature = MakeHeader(16, 16);
	BadSignature[1] = 'X';
	TestFalse(TEXT("bad signature"), ReadPngSize(BadSignature, Size));

	TArray<uint8> BadChunk = MakeHeader(16, 16);
	BadChunk[12] = 'X';
	TestFalse(TEXT("first chunk is not IHDR"), ReadPngSize(BadChunk, Size));

	TArray<uint8> Short = MakeHeader(16, 16);
	Short.SetNum(20);
	TestFalse(TEXT("too short"), ReadPngSize(Short, Size));
	TestFalse(TEXT("empty"), ReadPngSize(TArray<uint8>(), Size));
	TestFalse(TEXT("zero width"), ReadPngSize(MakeHeader(0, 16), Size));
	TestFalse(TEXT("zero height"), ReadPngSize(MakeHeader(16, 0), Size));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldIconSetTest, "InkFold.Icons.IconSetSlots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldIconSetTest::RunTest(const FString& Parameters)
{
	using namespace InkFoldIcons;
	UClass* SetClass = UInkFoldIconSet::StaticClass();

	// Table -> asset: every id has a texture slot of the same name
	for (const FIconSpec& Spec : GetIconSpecs())
	{
		const FProperty* Property = SetClass->FindPropertyByName(FName(Spec.Id));
		TestTrue(FString::Printf(TEXT("icon set has a slot for '%s'"), Spec.Id), Property && CastField<FObjectProperty>(Property) != nullptr);
	}

	// Asset -> table: no slot without an id (a renamed id would otherwise leave a dead slot)
	int32 NumSlots = 0;
	for (TFieldIterator<FObjectProperty> It(SetClass, EFieldIteratorFlags::ExcludeSuper); It; ++It)
	{
		++NumSlots;
		TestNotNull(FString::Printf(TEXT("slot '%s' has an icon id"), *It->GetName()), FindSpec(*It->GetName()));
	}
	TestEqual(TEXT("slot count = id count"), NumSlots, GetIconSpecs().Num());

	UInkFoldIconSet* Set = NewObject<UInkFoldIconSet>(GetTransientPackage());
	TestNull(TEXT("empty slot gives null"), Set->FindTexture(FName(TEXT("Paint"))));
	TestNull(TEXT("unknown id gives null"), Set->FindTexture(FName(TEXT("Nope"))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInkFoldIconFilesTest, "InkFold.Icons.ToolFilesExist",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FInkFoldIconFilesTest::RunTest(const FString& Parameters)
{
	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(InkFoldIcons::PluginName);
	if (!Plugin.IsValid())
	{
		AddError(FString::Printf(TEXT("Plugin '%s' not found by the plugin manager (fix InkFoldIcons::PluginName)"), InkFoldIcons::PluginName));
		return true;
	}

	// Only the 11 tool icons have a placeholder shipped (PNG or SVG). Missing files for the other ids are NOT a
	// failure: they fall back to text (convention 34). This test only guards the shipped placeholders.
	for (const InkFoldIcons::FIconSpec& Spec : InkFoldIcons::GetIconSpecs())
	{
		if (Spec.Group != InkFoldIcons::EIconGroup::Tool)
		{
			continue;
		}
		const FString Base = FPaths::Combine(Plugin->GetBaseDir(), TEXT("Resources"), InkFoldIcons::FileStemFor(Spec));
		const bool bFound = IFileManager::Get().FileExists(*(Base + TEXT(".png"))) || IFileManager::Get().FileExists(*(Base + TEXT(".svg")));
		TestTrue(FString::Printf(TEXT("tool icon file exists: %s"), *Base), bFound);

		// ... and then the style must have resolved a brush for it
		TestNotNull(FString::Printf(TEXT("style resolved '%s'"), Spec.Id), FInkFoldStyle::GetIconBrush(Spec.Id));
	}

	TestNull(TEXT("unknown id has no brush"), FInkFoldStyle::GetIconBrush(TEXT("Nope")));
	TestNull(TEXT("null id has no brush"), FInkFoldStyle::GetIconBrush(nullptr));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
