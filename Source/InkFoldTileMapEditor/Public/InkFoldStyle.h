// InkFold. All Rights Reserved.
//
// Phase H6/H8: the plugin's own Slate style set and icon resolver.
//
// H8 design: every icon id owns ONE persistent FSlateBrush (a 16px one, plus a 2x one for tools and header),
// registered in the style set at startup under its brush name. Reload() re-resolves each brush IN PLACE
// (icon set texture > PNG > SVG > nothing), so pointers already handed to widgets stay valid and a reload never
// frees a brush a window is still drawing. A missing source leaves the brush as NoDrawType and GetIconBrush()
// returns null: callers fall back to text (convention 34). Nothing here is ever a failure.
//
// Reload() runs at startup, when a window opens, and when the Icons preference changes. A replaced FILE is
// picked up by the next Reload() too [U: whether Slate re-reads a file whose name did not change; restart the
// editor if an edited file does not refresh].

#pragma once

#include "CoreMinimal.h"

#include "Textures/SlateIcon.h"

struct FSlateBrush;

class INKFOLDTILEMAPEDITOR_API FInkFoldStyle
{
public:
	static void Initialize();
	static void Shutdown();
	static FName GetStyleSetName();

	/** Re-resolves every icon (icon set from Editor Preferences, then files). Cheap; safe to call often. */
	static void Reload();

	/** The 1x (16px, tag marker 8px) brush for an icon id, or null if the id has no source right now. Pointer is stable. */
	static const FSlateBrush* GetIconBrush(const TCHAR* Id);

	/** GetIconBrush, or Fallback when the id has no source. */
	static const FSlateBrush* GetIconBrushOr(const TCHAR* Id, const FSlateBrush* Fallback);

	/** H9b: the 32 px (@2x) brush of an icon id that has a large variant (tools); the 16 px brush otherwise; null if the id has no source. Pointer is stable. */
	static const FSlateBrush* GetLargeIconBrush(const TCHAR* Id);

	/** H9b: icon for a dock tab (ids in InkFoldTabIcons). Own file when one exists, else the engine brush the tab used before H9. Never blank. */
	static FSlateIcon GetTabIcon(const TCHAR* Id);

	/** Lists missing icons / wrong sizes in the Output Log. Verbose lists every missing id; otherwise a summary only. */
	static void RunIconCheck(bool bVerbose);
};
