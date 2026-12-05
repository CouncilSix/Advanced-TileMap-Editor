// InkFold. All Rights Reserved.

#include "InkFoldKeyDispatch.h"

bool InkFoldKeys::IsReservedKey(const FKey& Key, bool bCtrl, bool bShift, bool bAlt)
{
	// Keys that Epic's tile layer list (and the generic edit commands) bind to LAYER operations, plus keys
	// we use for selection/clipboard. Swallowed while the viewport has focus, even when the action is a
	// no-op, so they can never fall through to a layer command.
	if (bAlt)
	{
		return false;
	}
	if (Key == EKeys::Delete || Key == EKeys::BackSpace || Key == EKeys::F2)
	{
		return true;
	}
	if (bCtrl && (Key == EKeys::A || Key == EKeys::D || Key == EKeys::W || Key == EKeys::X || Key == EKeys::C || Key == EKeys::V))
	{
		return true;
	}
	if (bCtrl && bShift && Key == EKeys::I)
	{
		return true;
	}
	return false;
}

InkFoldKeys::FResult InkFoldKeys::Resolve(const FKeyInput& In, const FKeyState& S)
{
	FResult R;
	const FKey& Key = In.Key;
	const bool bPressed = (In.Event == IE_Pressed);

	// 1. Undo/redo during a drag would rewrite the buffer under an open transaction: swallow until release.
	if (S.bInteractionActive && In.bCtrl && (Key == EKeys::Z || Key == EKeys::Y))
	{
		R.bConsume = true;
		return R;
	}

	// 2. Single-shot actions: FIRST PRESS ONLY (never release, never repeat).
	if (bPressed && In.bCtrl && !In.bAlt && S.bHasState && !S.bInteractionActive)
	{
		if (Key == EKeys::V)                          { R.Action = EAction::BeginPaste; }
		else if (S.bFloatingPaste)                    { /* selection/clipboard actions wait until the paste is placed or cancelled */ }
		else if (Key == EKeys::D)                     { R.Action = EAction::DeselectAll; }
		else if (Key == EKeys::A)                     { R.Action = EAction::SelectAll; }
		else if (Key == EKeys::I && In.bShift)        { R.Action = EAction::InvertSelection; }
		else if (Key == EKeys::C)                     { R.Action = EAction::CopySelection; }
		else if (Key == EKeys::X)                     { R.Action = EAction::CutSelection; }
	}
	else if (bPressed && !In.bCtrl && !In.bAlt && !S.bInteractionActive && !S.bFloatingPaste
		&& (Key == EKeys::Delete || Key == EKeys::BackSpace))
	{
		R.Action = EAction::ClearSelectedTiles;
	}
	
	// H7: layer shortcuts. Plain brackets select the layer above/below, Ctrl+bracket reorders it, K toggles its lock.
		// Press only; no Alt, no Shift; no drag in progress; no floating paste. Everything else falls through untouched.
	if (bPressed && !In.bAlt && !In.bShift && S.bHasState && !S.bInteractionActive && !S.bFloatingPaste)
	{
		const bool bRightBracket = (Key == EKeys::RightBracket);
		const bool bLeftBracket = (Key == EKeys::LeftBracket);
		if (bRightBracket || bLeftBracket)
		{
			if (In.bCtrl)
			{
				R.Action = bRightBracket ? EAction::MoveLayerUp : EAction::MoveLayerDown;
			}
			else
			{
				R.Action = bRightBracket ? EAction::SelectLayerAbove : EAction::SelectLayerBelow;
			}
			R.bConsume = true;
			return R;
		}
		if (Key == EKeys::K && !In.bCtrl)
		{
			R.Action = EAction::ToggleLayerLock;
			R.bConsume = true;
			return R;
		}
	}

	// 3. Reserved keys never leave the viewport (all event types, so repeats and releases are swallowed too).
	if (IsReservedKey(Key, In.bCtrl, In.bShift, In.bAlt))
	{
		R.bConsume = true;
		return R;
	}

	// 4. Esc: cancel paste, else cancel the drag, else best-effort deselect (decision D8).
	if (Key == EKeys::Escape && bPressed)
	{
		if (S.bFloatingPaste)
		{
			R.Action = EAction::CancelPaste;
			R.bConsume = true;
			return R;
		}
		if (S.bInteractionActive)
		{
			R.Action = EAction::CancelInteraction;
			R.bConsume = true;
			return R;
		}
		if (S.bHasState && S.bHasSelection)
		{
			R.Action = EAction::ClearSelectionOnEsc;
			R.bConsume = true;
			return R;
		}
	}

	// 5. Arrow keys nudge the selected tiles by one tile (selection present, no modifiers). Repeats and
	//    releases are swallowed (so the camera does not move) but never act.
	const bool bArrow = (Key == EKeys::Left || Key == EKeys::Right || Key == EKeys::Up || Key == EKeys::Down);
	if (bArrow && !In.bAlt && !In.bCtrl && !In.bShift && S.bHasState && !S.bInteractionActive && !S.bFloatingPaste && S.bHasSelection)
	{
		if (bPressed)
		{
			R.Action = EAction::Nudge;
			R.NudgeDelta = FIntPoint(
				Key == EKeys::Left ? -1 : (Key == EKeys::Right ? 1 : 0),
				Key == EKeys::Up ? -1 : (Key == EKeys::Down ? 1 : 0));
		}
		R.bConsume = true;
		return R;
	}

	// 6 + 7. Press-only, no Ctrl/Alt, no drag in progress.
	if (bPressed && !S.bInteractionActive && !In.bAlt && !In.bCtrl && S.bHasState)
	{
		// F4: Shift+H / Shift+V flip, Z / Shift+Z rotate. Plain Z only: Ctrl+Z stays undo (excluded above).
		if (Key == EKeys::H && In.bShift) { R.Action = EAction::Transform; R.Transform = EInkFoldTransform::FlipHorizontal; R.bConsume = true; return R; }
		if (Key == EKeys::V && In.bShift) { R.Action = EAction::Transform; R.Transform = EInkFoldTransform::FlipVertical;   R.bConsume = true; return R; }
		// H2b: Home frames the whole map, F frames the selection. Plain keys only; press only (the block's guards).
		if (Key == EKeys::Home && !In.bShift) { R.Action = EAction::FrameMap;       R.bConsume = true; return R; }
		if (Key == EKeys::F && !In.bShift) { R.Action = EAction::FrameSelection; R.bConsume = true; return R; }

		if (Key == EKeys::Z)
		{
			R.Action = EAction::Transform;
			R.Transform = In.bShift ? EInkFoldTransform::RotateCCW : EInkFoldTransform::RotateCW;
			R.bConsume = true;
			return R;
		}

		// Tool hotkeys (fallback in case the toolkit command bindings do not reach the viewport).
		// Only M and U look at Shift (ellipse / oval); every other tool key ignores it, as before F6.
		EInkFoldTool Tool = EInkFoldTool::Count;
		if (Key == EKeys::B)      { Tool = EInkFoldTool::Paint; }
		else if (Key == EKeys::E) { Tool = EInkFoldTool::Erase; }
		else if (Key == EKeys::G) { Tool = EInkFoldTool::Fill; }
		else if (Key == EKeys::I) { Tool = EInkFoldTool::EyeDropper; }
		else if (Key == EKeys::M) { Tool = In.bShift ? EInkFoldTool::MarqueeEllipse : EInkFoldTool::MarqueeRect; }
		else if (Key == EKeys::W) { Tool = EInkFoldTool::Wand; }
		else if (Key == EKeys::L) { Tool = EInkFoldTool::Line; }
		else if (Key == EKeys::U) { Tool = In.bShift ? EInkFoldTool::Ellipse : EInkFoldTool::Rectangle; }
		else if (Key == EKeys::V) { Tool = EInkFoldTool::Move; }

		if (Tool != EInkFoldTool::Count)
		{
			R.Action = EAction::SelectTool;
			R.Tool = Tool;
			R.bConsume = true;
			return R;
		}
	}

	return R;   // not consumed: the left-mouse-button block and the base class see it
}
