// InkFold. All Rights Reserved.
//
// F6: the viewport key decisions as a PURE function (handoff N35 follow-up).
//
// Why this exists: FInkFoldEdMode::InputKey grew many single-shot key blocks, and one patch once
// glued a guard onto a comment line (N35), so flip/rotate ran on press AND release AND repeat.
// That class of bug cannot be seen by a unit test while the decisions live inside the mode.
// Resolve() holds every decision (which action, press-only, modifier rules, interaction/floating
// rules, what gets swallowed) and touches nothing: the mode only executes the returned action.
//
// Behaviour is a faithful copy of the pre-F6 InputKey order (Section 3.3 "Key handling order"):
//   1 swallow Ctrl+Z/Y during a drag
//   2 Ctrl actions / Delete+Backspace (press only)
//   3 reserved keys swallowed (all event types)
//   4 Esc
//   5 arrow nudge
//   6 F4 flip/rotate
//   7 tool hotkeys
// Anything not consumed falls through to the left-mouse-button block and the base class.

#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "InkFoldEditorState.h"   // EInkFoldTool
#include "InkFoldTileEdit.h"      // EInkFoldTransform

namespace InkFoldKeys
{
	enum class EAction : uint8
	{
		None,
		BeginPaste,            // Ctrl+V
		DeselectAll,           // Ctrl+D
		SelectAll,             // Ctrl+A
		InvertSelection,       // Ctrl+Shift+I
		CopySelection,         // Ctrl+C
		CutSelection,          // Ctrl+X
		ClearSelectedTiles,    // Delete / Backspace
		CancelPaste,           // Esc while a paste floats
		CancelInteraction,     // Esc during a drag
		ClearSelectionOnEsc,   // Esc with a selection (its own undo step)
		Nudge,                 // arrow keys, see FResult::NudgeDelta
		Transform,             // Shift+H / Shift+V / Z / Shift+Z, see FResult::Transform
		SelectTool,            // tool hotkeys, see FResult::Tool
		FrameMap,              // Home (H2b)
		FrameSelection,        // F (H2b)
		SelectLayerAbove,      // ]  (H7)
		SelectLayerBelow,      // [  (H7)
		MoveLayerUp,           // Ctrl+]  (H7)
		MoveLayerDown,         // Ctrl+[  (H7)
		ToggleLayerLock        // K  (H7)

	};

	struct FKeyInput
	{
		FKey Key;
		EInputEvent Event = IE_Pressed;
		bool bCtrl = false;
		bool bShift = false;
		bool bAlt = false;
	};

	struct FKeyState
	{
		bool bHasState = true;            // editor state exists
		bool bInteractionActive = false;  // a drag is in progress
		bool bFloatingPaste = false;
		bool bHasSelection = false;       // state exists AND the selection is non-empty
	};

	struct FResult
	{
		EAction Action = EAction::None;
		bool bConsume = false;            // true: InputKey returns true and nothing else sees the key
		FIntPoint NudgeDelta = FIntPoint::ZeroValue;
		EInkFoldTransform Transform = EInkFoldTransform::FlipHorizontal;
		EInkFoldTool Tool = EInkFoldTool::Paint;
	};

	/** Keys that must never leave the viewport (layer-list and edit-command collisions). Not with Alt. */
	INKFOLDTILEMAPEDITOR_API bool IsReservedKey(const FKey& Key, bool bCtrl, bool bShift, bool bAlt);

	INKFOLDTILEMAPEDITOR_API FResult Resolve(const FKeyInput& Input, const FKeyState& State);
}
