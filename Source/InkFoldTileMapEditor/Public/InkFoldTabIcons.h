// InkFold. All Rights Reserved.
//
// Phase H9b: the table of TAB icons. PURE data, no Slate, no UObjects, no file access.
//
// Tab icons are deliberately NOT part of the replaceable icon set (convention 38): they are not buttons, they have
// no UInkFoldIconSet slot, and InkFold.Icons.IconSetSlots stays about buttons only. Each id has:
//  - a file stem under <Plugin>/Resources/Icons/Tabs/InkFoldTab_<Id>.png (or .svg), 16x16 [I: unmeasured],
//  - a brush name "InkFoldTab.<Id>" registered in the InkFoldStyle set (persistent, mutated in place: convention 37),
//  - an ENGINE brush (FAppStyle) used when no file exists, so a tab never has a blank icon.

#pragma once

#include "CoreMinimal.h"

namespace InkFoldTabIcons
{
	inline constexpr const TCHAR* BrushPrefix = TEXT("InkFoldTab.");
	inline constexpr int32 IconSize = 16;

	struct FTabIconSpec
	{
		const TCHAR* Id;            // Viewport, Toolbox, Details, Replace, ViewAids, Doctor
		const TCHAR* FallbackBrush; // engine brush name in FAppStyle, used when no icon file exists
	};

	INKFOLDTILEMAPEDITOR_API TArrayView<const FTabIconSpec> GetTabIconSpecs();

	/** Null if the id is unknown. */
	INKFOLDTILEMAPEDITOR_API const FTabIconSpec* FindTabSpec(const TCHAR* Id);

	/** "InkFoldTab.<Id>" */
	INKFOLDTILEMAPEDITOR_API FString BrushNameFor(const FTabIconSpec& Spec);

	/** "Icons/Tabs/InkFoldTab_<Id>" (relative to <Plugin>/Resources, no extension). */
	INKFOLDTILEMAPEDITOR_API FString FileStemFor(const FTabIconSpec& Spec);
}
