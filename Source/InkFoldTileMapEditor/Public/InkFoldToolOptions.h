// InkFold. All Rights Reserved.
//
// Phase H3: PURE description of what the tool options bar shows for each tool. No UObjects, no widgets,
// no transactions, no state. The bar (InkFoldH3Panels.cpp) only asks these two functions; a test classifies
// EVERY EInkFoldTool value (InkFold.Tools.OptionGroups), so a new tool cannot silently show the wrong
// controls (same reminder pattern as InkFold.Layers.LockToolPolicy, convention 27).
//
// Groups are bit flags so one tool can show several (the Wand shows the combine buttons AND its scope toggle).
// H3 adds NO new options: every group below already existed as a loose Toolbox toggle (decision H3-2).

#pragma once

#include "CoreMinimal.h"
#include "InkFoldEditorState.h"   // EInkFoldTool

namespace InkFoldToolOptions
{
	constexpr uint8 NoGroups   = 0;
	constexpr uint8 CombineOps = 1 << 0;   // Replace / Add / Subtract / Intersect (selection tools)
	constexpr uint8 WandScope  = 1 << 1;   // "Wand: global" toggle
	constexpr uint8 ShapeFill  = 1 << 2;   // "Filled" toggle (Rectangle, Oval)

	/** Bit mask of the option groups the tool uses. A tool with no controls returns NoGroups (the bar shows its hint instead). */
	INKFOLDTILEMAPEDITOR_API uint8 GetOptionGroups(EInkFoldTool Tool);

	inline bool HasGroup(uint8 Mask, uint8 Group) { return (Mask & Group) != 0; }

	/** One-line description of the tool (what it does, which modifier keys matter). Never empty for a real tool. */
	INKFOLDTILEMAPEDITOR_API FText GetHint(EInkFoldTool Tool);
}
