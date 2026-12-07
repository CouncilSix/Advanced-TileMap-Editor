// InkFold. All Rights Reserved.

#include "InkFoldEdMode.h"

#include "CanvasTypes.h"
#include "Engine/Engine.h"
#include "EditorModeManager.h"
#include "EditorModeRegistry.h"
#include "EditorViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Textures/SlateIcon.h"
#include "HAL/PlatformTime.h"
#include "InkFoldTileEdit.h"
#include "InkFoldTileReplace.h"
#include "InkFoldTileTags.h"
#include "InkFoldViewAids.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"
#include "GlobalRenderResources.h"   // GWhiteTexture (H11)
#include "InkFoldKeyDispatch.h"
#include "InkFoldLayerOps.h"
#include "InkFoldTileLayer.h"
#include "InkFoldTileLayerRole.h"
#include "Paper2DModule.h"          // PaperAxisZ
#include "PaperTileLayer.h"
#include "PaperTileMap.h"
#include "PaperTileMapComponent.h"
#include "SceneManagement.h"
#include "SceneView.h"
#include "Selection.h"

#define LOCTEXT_NAMESPACE "InkFoldEdMode"

const FEditorModeID FInkFoldEdMode::ModeID(TEXT("EM_InkFoldTileMap"));

void FInkFoldEdMode::EnsureRegistered()
{
	FEditorModeRegistry& Registry = FEditorModeRegistry::Get();
	if (!Registry.GetFactoryMap().Contains(ModeID))
	{
		// Not visible in any mode palette: the InkFold editor window activates it explicitly.
		Registry.RegisterMode<FInkFoldEdMode>(
			ModeID,
			LOCTEXT("InkFoldModeName", "InkFold Tile Map"),
			FSlateIcon(),
			/*bVisible=*/ false);
	}
}

void FInkFoldEdMode::Unregister()
{
	FEditorModeRegistry& Registry = FEditorModeRegistry::Get();
	if (Registry.GetFactoryMap().Contains(ModeID))
	{
		Registry.UnregisterMode(ModeID);
	}
}

FInkFoldEdMode::FInkFoldEdMode()
{
	bDrawPivot = false;
	bDrawGrid = false;

	// One tool instance per EInkFoldTool value, indexed by the enum.
	const int32 NumTools = static_cast<int32>(EInkFoldTool::Count);
	for (int32 Index = 0; Index < NumTools; ++Index)
	{
		Tools.Add(InkFoldMakeTool(static_cast<EInkFoldTool>(Index)));
	}
	check(Tools.Num() == NumTools);
}

FInkFoldEdMode::~FInkFoldEdMode()
{
}

void FInkFoldEdMode::SetEditorState(TSharedPtr<FInkFoldEditorState> InState)
{
	EditorState = InState;
}

void FInkFoldEdMode::Exit()
{
	EndInteraction(/*bCommit=*/ true);
	FEdMode::Exit();
}

IInkFoldTool* FInkFoldEdMode::GetActiveTool() const
{
	if (EditorState.IsValid())
	{
		const int32 Index = static_cast<int32>(EditorState->GetActiveTool());
		if (Tools.IsValidIndex(Index))
		{
			return Tools[Index].Get();
		}
	}
	return nullptr;
}

UPaperTileMapComponent* FInkFoldEdMode::FindRenderComponent() const
{
	// The viewport client selects its render component in the mode manager's object selection.
	if (USelection* Selected = Owner->GetSelectedObjects())
	{
		for (FSelectionIterator It(*Selected); It; ++It)
		{
			if (UPaperTileMapComponent* Component = Cast<UPaperTileMapComponent>(*It))
			{
				return Component;
			}
		}
	}
	return nullptr;
}

bool FInkFoldEdMode::ResolveTarget(UPaperTileMapComponent*& OutComponent, UPaperTileMap*& OutMap, UPaperTileLayer*& OutLayer, FText* OutReason) const
{
	auto Fail = [OutReason](const FText& Reason)
	{
		if (OutReason)
		{
			*OutReason = Reason;
		}
		return false;
	};

	OutComponent = FindRenderComponent();
	OutMap = OutComponent ? OutComponent->TileMap.Get() : nullptr;
	OutLayer = nullptr;

	if (!OutMap)
	{
		return Fail(LOCTEXT("NoMap", "No tile map"));
	}
	if (OutMap->ProjectionMode != ETileMapProjectionMode::Orthogonal)
	{
		return Fail(LOCTEXT("NotOrtho", "Only orthogonal tile maps are supported"));
	}

	OutMap->ValidateSelectedLayerIndex();
	if (!OutMap->TileLayers.IsValidIndex(OutMap->SelectedLayerIndex))
	{
		return Fail(LOCTEXT("NoLayer", "No layer selected"));
	}

	OutLayer = OutMap->TileLayers[OutMap->SelectedLayerIndex];
	if (!OutLayer)
	{
		return Fail(LOCTEXT("NullLayer", "Selected layer is invalid"));
	}
	if (!OutLayer->ShouldRenderInEditor())
	{
		return Fail(LOCTEXT("LayerHidden", "Selected layer is hidden (toggle its eye icon)"));
	}
	return true;
}

FText FInkFoldEdMode::GetBlockingReason() const
{
	if (!EditorState.IsValid() || !GetActiveTool())
	{
		return LOCTEXT("NoState", "Editor not ready");
	}

	UPaperTileMapComponent* Component;
	UPaperTileMap* Map;
	UPaperTileLayer* Layer;
	FText Reason;
	if (!ResolveTarget(Component, Map, Layer, &Reason))
	{
		return Reason;
	}

	if (GetActiveTool()->WritesTiles() && EditorState->IsLayerLocked(Layer))
	{
		return LOCTEXT("LayerLocked", "Layer is locked (toggle Lock in the layer list)");
	}

	if (GetActiveTool()->NeedsBrush() && !EditorState->GetBrush().IsValid()) {
		return LOCTEXT("NoBrush", "No tiles selected: pick tiles in the palette");
	}
	return FText::GetEmpty();
}

void FInkFoldEdMode::UpdateHover(FEditorViewportClient* ViewportClient)
{
	bHoverValid = false;

	UPaperTileMapComponent* Component;
	UPaperTileMap* Map;
	UPaperTileLayer* Layer;
	if (!ViewportClient || !ResolveTarget(Component, Map, Layer))
	{
		return;
	}

	const int32 LayerIndex = Map->SelectedLayerIndex;
	const FViewportCursorLocation Ray = ViewportClient->GetCursorWorldLocationFromMousePos();

	const FTransform ComponentToWorld = Component->GetComponentTransform();
	const FVector LocalStart = ComponentToWorld.InverseTransformPosition(Ray.GetOrigin());
	const FVector LocalDirection = ComponentToWorld.InverseTransformVector(Ray.GetDirection());
	const FVector LocalEnd = LocalStart + (LocalDirection * HALF_WORLD_MAX);

	// Plane through the selected layer (including its Z separation), unlike Epic's mode which
	// always intersects the plane at SeparationPerLayer regardless of layer index.
	const FVector PlanePoint = Map->GetTilePositionInLocalSpace(0, 0, LayerIndex);
	const FPlane LayerPlane(PlanePoint, PaperAxisZ);

	FVector Intersection;
	if (FMath::SegmentPlaneIntersection(LocalStart, LocalEnd, LayerPlane, /*out*/ Intersection))
	{
		int32 TileX = 0;
		int32 TileY = 0;
		Map->GetTileCoordinatesFromLocalSpacePosition(Intersection, /*out*/ TileX, /*out*/ TileY);

		HoverCell = FIntPoint(TileX, TileY);
		HoverLayerIndex = LayerIndex;
		bHoverValid = true;
	}
}

void FInkFoldEdMode::RefreshRender(bool bForce)
{
	if (NoteTileChange(Stroke.ConsumeDirty() || bForce))
	{
		if (UPaperTileMapComponent* Component = FindRenderComponent())
		{
			Component->MarkRenderStateDirty();
		}
	}
}

//////////////////////////////////////////////////////////////////////////
// Interaction lifecycle

FInkFoldModifiers FInkFoldEdMode::ReadModifiers(FViewport* Viewport)
{
	FInkFoldModifiers Result;
	if (Viewport)
	{
		Result.bShift = Viewport->KeyState(EKeys::LeftShift) || Viewport->KeyState(EKeys::RightShift);
		Result.bAlt = Viewport->KeyState(EKeys::LeftAlt) || Viewport->KeyState(EKeys::RightAlt);
		Result.bCtrl = Viewport->KeyState(EKeys::LeftControl) || Viewport->KeyState(EKeys::RightControl);
	}

	// The viewport's key table can miss a modifier in some key combinations (Ctrl+Shift+I read as plain I),
	// so also ask Slate, which tracks the physical modifier state. Either source saying "down" counts.
	if (FSlateApplication::IsInitialized())
	{
		const FModifierKeysState SlateModifiers = FSlateApplication::Get().GetModifierKeys();
		Result.bShift |= SlateModifiers.IsShiftDown();
		Result.bAlt |= SlateModifiers.IsAltDown();
		Result.bCtrl |= SlateModifiers.IsControlDown();
	}
	return Result;
}

EInkFoldSelectionOp FInkFoldEdMode::ResolveSelectionOp(const FInkFoldModifiers& Modifiers, EInkFoldSelectionOp ToolbarOp)
{
	// Modifiers at press temporarily override the toolbar choice (decision D4).
	if (Modifiers.bCtrl)  { return EInkFoldSelectionOp::Intersect; }
	if (Modifiers.bAlt)   { return EInkFoldSelectionOp::Subtract; }
	if (Modifiers.bShift) { return EInkFoldSelectionOp::Add; }
	return ToolbarOp;
}

bool FInkFoldEdMode::IsReservedKey(const FKey& Key, bool bCtrl, bool bShift, bool bAlt)
{
	// F6: the rule lives in InkFoldKeys::IsReservedKey so the dispatcher and its tests share one copy.
	return InkFoldKeys::IsReservedKey(Key, bCtrl, bShift, bAlt);
}

FInkFoldToolContext FInkFoldEdMode::MakeContext(UPaperTileMap* Map, UPaperTileLayer* Layer)
{
	FInkFoldToolContext Context;
	Context.Map = Map;
	Context.Layer = Layer;
	Context.Stroke = &Stroke;
	Context.State = EditorState.Get();
	Context.PressModifiers = PressModifiers;
	Context.CurrentModifiers = LiveModifiers;
	Context.SelectionOp = PressSelectionOp;
	Context.bWandGlobal = EditorState.IsValid() && EditorState->IsWandGlobal();
	Context.Toast = [this](const FText& Text) { ShowToast(Text); };
	return Context;
}

bool FInkFoldEdMode::BeginInteraction(FEditorViewportClient* ViewportClient, FViewport* Viewport)
{
	if (!GetBlockingReason().IsEmpty())
	{
		return false;
	}

	UpdateHover(ViewportClient);
	if (!bHoverValid)
	{
		return false;
	}

	UPaperTileMapComponent* Component;
	UPaperTileMap* Map;
	UPaperTileLayer* Layer;
	if (!ResolveTarget(Component, Map, Layer))
	{
		return false;
	}

	IInkFoldTool* Tool = GetActiveTool();

	// A stale mask (map resized, different map) is dropped before any tool can read it.
	EditorState->EnsureSelectionMatches(Map->MapWidth, Map->MapHeight);

	PressModifiers = ReadModifiers(Viewport);
	LiveModifiers = PressModifiers;
	PressSelectionOp = ResolveSelectionOp(PressModifiers, EditorState->GetSelectionOp());

	if (Tool->ModifiesMap())
	{
		if (!Stroke.Begin(Map, Layer, Tool->GetStrokeDescription()))
		{
			return false;
		}

		// With a selection active, every edit is clipped to it (decision D2).
		Stroke.SetClipMask(&EditorState->GetSelection());
	}

	FInkFoldToolContext Context = MakeContext(Map, Layer);
	Tool->OnPress(Context, HoverCell);
	LastDragCell = HoverCell;

	bInteractionActive = Tool->TracksDrag();

	// A one-shot tool that did open a stroke must not leave its transaction open.
	if (!bInteractionActive && Stroke.IsActive())
	{
		Stroke.End(/*bCommit=*/ true);
	}

	RefreshRender();
	return true;
}

void FInkFoldEdMode::EndInteraction(bool bCommit)
{
	if (!bInteractionActive)
	{
		return;
	}
	bInteractionActive = false;

	UPaperTileMapComponent* Component;
	UPaperTileMap* Map;
	UPaperTileLayer* Layer;
	if (IInkFoldTool* Tool = GetActiveTool())
	{
		if (ResolveTarget(Component, Map, Layer))
		{
			FInkFoldToolContext Context = MakeContext(Map, Layer);
			if (bCommit)
			{
				Tool->OnRelease(Context, LastDragCell);
			}
			else
			{
				Tool->OnCancel(Context);
			}
		}
	}

	Stroke.End(bCommit);
	RefreshRender(/*bForce=*/ true);   // also covers a cancelled stroke being rolled back
}

bool FInkFoldEdMode::HandleMove(FEditorViewportClient* ViewportClient, FViewport* Viewport)
{
	LiveModifiers = ReadModifiers(Viewport);

	if (bFloatingPaste && EditorState.IsValid() && EditorState->GetActiveTool() != FloatingTool)
	{
		CancelFloatingPaste();   // tool changed (e.g. from the toolbar)
	}
	UpdateHover(ViewportClient);

	if (!bInteractionActive)
	{
		return false;
	}

	// Button released somewhere we did not see the event (outside the viewport): commit.
	if (!Viewport->KeyState(EKeys::LeftMouseButton))
	{
		EndInteraction(/*bCommit=*/ true);
		return false;
	}

	if (bHoverValid && HoverCell != LastDragCell)
	{
		UPaperTileMapComponent* Component;
		UPaperTileMap* Map;
		UPaperTileLayer* Layer;
		if (!ResolveTarget(Component, Map, Layer))
		{
			EndInteraction(/*bCommit=*/ true);
			return false;
		}

		FInkFoldToolContext Context = MakeContext(Map, Layer);
		GetActiveTool()->OnDrag(Context, HoverCell);
		LastDragCell = HoverCell;
		RefreshRender();
	}
	return true;
}

bool FInkFoldEdMode::MouseMove(FEditorViewportClient* ViewportClient, FViewport* Viewport, int32 X, int32 Y)
{
	HandleMove(ViewportClient, Viewport);
	return false;   // do not suppress default behaviour
}

bool FInkFoldEdMode::CapturedMouseMove(FEditorViewportClient* ViewportClient, FViewport* Viewport, int32 InMouseX, int32 InMouseY)
{
	return HandleMove(ViewportClient, Viewport);
}

bool FInkFoldEdMode::MouseLeave(FEditorViewportClient* ViewportClient, FViewport* Viewport)
{
	bHoverValid = false;
	return FEdMode::MouseLeave(ViewportClient, Viewport);
}

bool FInkFoldEdMode::InputKey(FEditorViewportClient* ViewportClient, FViewport* Viewport, FKey Key, EInputEvent Event)
{
	const FInkFoldModifiers Now = ReadModifiers(Viewport);
	LiveModifiers = Now;

	// F3: a floating paste belongs to the tool it was started under.
	if (bFloatingPaste && EditorState.IsValid() && EditorState->GetActiveTool() != FloatingTool)
	{
		CancelFloatingPaste();
	}

	// F6: every key decision (which action, press-only, modifier rules, what is swallowed) is made by the
	// pure InkFoldKeys::Resolve and covered by InkFold.Keys.* tests. This function only executes it.
	InkFoldKeys::FKeyInput Input;
	Input.Key = Key;
	Input.Event = Event;
	Input.bCtrl = Now.bCtrl;
	Input.bShift = Now.bShift;
	Input.bAlt = Now.bAlt;

	InkFoldKeys::FKeyState KeyState;
	KeyState.bHasState = EditorState.IsValid();
	KeyState.bInteractionActive = bInteractionActive;
	KeyState.bFloatingPaste = bFloatingPaste;
	KeyState.bHasSelection = EditorState.IsValid() && !EditorState->GetSelection().IsEmpty();

	const InkFoldKeys::FResult Decision = InkFoldKeys::Resolve(Input, KeyState);

	switch (Decision.Action)
	{
	case InkFoldKeys::EAction::None:
		break;
	case InkFoldKeys::EAction::BeginPaste:
		BeginFloatingPaste();
		break;
	case InkFoldKeys::EAction::DeselectAll:
		DeselectAll();
		break;
	case InkFoldKeys::EAction::SelectAll:
		SelectAllTiles();
		break;
	case InkFoldKeys::EAction::InvertSelection:
		InvertSelection();
		break;
	case InkFoldKeys::EAction::CopySelection:
		CopySelection();
		break;
	case InkFoldKeys::EAction::CutSelection:
		CutSelection();
		break;
	case InkFoldKeys::EAction::ClearSelectedTiles:
		ClearSelectedTiles();
		break;
	case InkFoldKeys::EAction::CancelPaste:
		CancelFloatingPaste();   // nothing was written, so nothing to roll back
		ShowToast(LOCTEXT("PasteCancelled", "Paste cancelled"));
		break;
	case InkFoldKeys::EAction::CancelInteraction:
		EndInteraction(/*bCommit=*/ false);
		break;
	case InkFoldKeys::EAction::ClearSelectionOnEsc:
		if (EditorState.IsValid())
		{
			EditorState->ClearSelection();   // its own undo step (D7)
		}
		break;
	case InkFoldKeys::EAction::Nudge:
		NudgeSelection(Decision.NudgeDelta);
		break;
	case InkFoldKeys::EAction::Transform:
		TransformActive(Decision.Transform);
		break;
	case InkFoldKeys::EAction::FrameMap:
		FrameMap(ViewportClient);
		break;
	case InkFoldKeys::EAction::FrameSelection:
		FrameSelection(ViewportClient);
		break;
	case InkFoldKeys::EAction::SelectLayerAbove:
		SelectLayerRelative(-1);
		break;
	case InkFoldKeys::EAction::SelectLayerBelow:
		SelectLayerRelative(1);
		break;
	case InkFoldKeys::EAction::MoveLayerUp:
		MoveActiveLayer(-1);
		break;
	case InkFoldKeys::EAction::MoveLayerDown:
		MoveActiveLayer(1);
		break;
	case InkFoldKeys::EAction::ToggleLayerLock:
		ToggleActiveLayerLock();
		break;
	case InkFoldKeys::EAction::SelectTool:
		if (EditorState.IsValid())
		{
			EditorState->SetActiveTool(Decision.Tool);
		}
		break;
	}

	if (Decision.bConsume)
	{
		return true;
	}

	if (Key == EKeys::LeftMouseButton)
	{
		if (Event == IE_Pressed && !bInteractionActive)
		{
			// Editing tools keep Alt/Ctrl+LMB for camera gestures. Selection tools use Shift/Alt/Ctrl as
			// combine modes, but Ctrl+Alt together stays with the editor (box select).
			IInkFoldTool* Tool = GetActiveTool();
			const bool bModifiersAllowed = (Tool && Tool->AllowsCombineModifiers())
				? !(Now.bCtrl && Now.bAlt)
				: (!Now.bAlt && !Now.bCtrl);

			if (bModifiersAllowed && bFloatingPaste)
			{
				CommitFloatingPaste();   // a click places the paste instead of starting a tool stroke
				return true;
			}

			if (bModifiersAllowed)
			{
				// If refused (hidden layer, no tiles picked...) the HUD says why. We return true
				// either way so it cannot start a camera/box operation by accident.
				BeginInteraction(ViewportClient, Viewport);
				return true;
			}
		}
		if (Event == IE_Released && bInteractionActive)
		{
			EndInteraction(/*bCommit=*/ true);
			ViewportClient->Viewport->SetPreCaptureMousePosFromSlateCursor();
			return true;
		}
	}

	return FEdMode::InputKey(ViewportClient, Viewport, Key, Event);
}

//////////////////////////////////////////////////////////////////////////
// Selection actions

UPaperTileMap* FInkFoldEdMode::FindMap() const
{
	UPaperTileMapComponent* Component = FindRenderComponent();
	return Component ? Component->TileMap.Get() : nullptr;
}

void FInkFoldEdMode::DeselectAll()
{
	if (EditorState.IsValid())
	{
		EditorState->ClearSelection();
	}
}

void FInkFoldEdMode::OnUndoRedo()
{
	++CollisionRevision;

	// An interaction cannot survive its transaction being rewritten: end it (keeps whatever it wrote
	// as one normal step, per the stroke rule) and then make sure the mask still fits the map.
	if (bInteractionActive)
	{
		EndInteraction(/*bCommit=*/ false);
	}

	if (EditorState.IsValid())
	{
		if (const UPaperTileMap* Map = FindMap())
		{
			EditorState->EnsureSelectionMatches(Map->MapWidth, Map->MapHeight);
		}
	}
}

void FInkFoldEdMode::AddReferencedObjects(FReferenceCollector& Collector)
{
	FEdMode::AddReferencedObjects(Collector);
	FloatingRegion.AddReferencedObjects(Collector);
}

void FInkFoldEdMode::BeginFloatingPaste()
{
	if (!EditorState.IsValid() || bInteractionActive || bFloatingPaste)
	{
		return;
	}

	if (!EditorState->HasClipboard())
	{
		ShowToast(LOCTEXT("PasteNothing", "Nothing to paste (copy or cut first)"));
		return;
	}

	UPaperTileMapComponent* Component;
	UPaperTileMap* Map;
	UPaperTileLayer* Layer;
	FText Reason;
	if (!ResolveTarget(Component, Map, Layer, &Reason))
	{
		ShowToast(Reason);
		return;
	}

	if (RejectIfLocked(Layer))
	{
		return;
	}

	FloatingRegion = EditorState->GetClipboard();
	FloatingTool = EditorState->GetActiveTool();
	bFloatingPaste = true;
	ShowToast(LOCTEXT("PasteStarted", "Click to place, Esc to cancel"));
}

void FInkFoldEdMode::CancelFloatingPaste()
{
	bFloatingPaste = false;
	FloatingRegion.Reset(0, 0);
}

void FInkFoldEdMode::CommitFloatingPaste()
{
	if (!bFloatingPaste || !EditorState.IsValid() || !bHoverValid)
	{
		return;
	}

	UPaperTileMapComponent* Component;
	UPaperTileMap* Map;
	UPaperTileLayer* Layer;
	FText Reason;
	if (!ResolveTarget(Component, Map, Layer, &Reason))
	{
		ShowToast(Reason);   // stays floating so the user can fix it (e.g. unhide the layer)
		return;
	}

	EditorState->EnsureSelectionMatches(Map->MapWidth, Map->MapHeight);

	if (RejectIfLocked(Layer))
	{
		return;
	}

	const FIntPoint Origin = HoverCell;
	const TArray<FIntPoint> PastedCells = InkFoldTileEdit::OccupiedCellsAt(FloatingRegion, Origin);
	const int32 NumPasted = FloatingRegion.NumCells();

	// Decide up front what would change, so no transaction is opened for nothing and no stroke is ever
	// cancelled inside the outer one.
	const bool bChangesTiles = InkFoldTileEdit::WouldStampChange(Layer, FloatingRegion, Origin);

	FInkFoldTileSelection Predicted = EditorState->GetSelection();
	Predicted.Apply(PastedCells, EInkFoldSelectionOp::Replace);
	const bool bChangesSelection = (Predicted != EditorState->GetSelection());

	if (!bChangesTiles && !bChangesSelection)
	{
		ShowToast(LOCTEXT("PasteNoChange", "Nothing changed"));
		CancelFloatingPaste();
		return;
	}

	// ONE undo step: the tile stamp and the new selection both join this transaction.
	const FScopedTransaction PasteTransaction(LOCTEXT("PasteUndo", "InkFold Paste"));

	if (bChangesTiles && Stroke.Begin(Map, Layer, LOCTEXT("PasteStampUndo", "InkFold Paste Tiles")))
	{
		// Deliberately NO clip mask: a paste is not clipped to the old selection (decision A3).
		InkFoldTileEdit::StampRegion(Stroke, FloatingRegion, Origin);
		Stroke.End(/*bCommit=*/ true);
		RefreshRender(/*bForce=*/ true);
	}

	// The pasted area becomes the selection (decision D7.4).
	EditorState->EditSelection(LOCTEXT("PasteSelectUndo", "InkFold Paste Select"),
		[&PastedCells](FInkFoldTileSelection& Selection) { Selection.Apply(PastedCells, EInkFoldSelectionOp::Replace); });

	ShowToast(FText::Format(LOCTEXT("Pasted", "Pasted {0} tiles"), FText::AsNumber(NumPasted)));
	CancelFloatingPaste();
}

void FInkFoldEdMode::TransformActive(EInkFoldTransform Transform)
{

	if (!EditorState.IsValid() || bInteractionActive)
	{
		return;
	}

	// A floating paste transforms its own copy: free, instant, no undo entry (nothing is written yet).
	if (bFloatingPaste)
	{
		InkFoldTileEdit::ApplyTransform(FloatingRegion, Transform);
		return;
	}

	UPaperTileMapComponent* Component = nullptr;
	UPaperTileMap* Map = nullptr;
	UPaperTileLayer* Layer = nullptr;
	FText Reason;
	if (!ResolveTarget(Component, Map, Layer, &Reason))
	{
		ShowToast(Reason);
		return;
	}

	EditorState->EnsureSelectionMatches(Map->MapWidth, Map->MapHeight);
	const FInkFoldTileSelection& Current = EditorState->GetSelection();
	if (Current.IsEmpty())
	{
		ShowToast(LOCTEXT("TransformNothingSelected", "Nothing selected"));
		return;
	}

	if (RejectIfLocked(Layer))
	{
		return;
	}

	// Capture the selected tiles, transform the copy, work out where it lands.
	FInkFoldTileRegion Region = FInkFoldTileRegion::Capture(Current,
		[Layer](int32 X, int32 Y) { return Layer->GetCell(X, Y); });
	const int32 OldW = Region.GetWidth();
	const int32 OldH = Region.GetHeight();
	const FIntPoint SourceOrigin = Region.GetSourceOrigin();

	InkFoldTileEdit::ApplyTransform(Region, Transform);
	const FIntPoint Origin = InkFoldTileEdit::TransformedOrigin(SourceOrigin, OldW, OldH, Region.GetWidth(), Region.GetHeight());

	// Never silently destroy tiles: refuse if anything would leave the map.
	if (!InkFoldTileEdit::RegionFitsGrid(Region, Origin, Map->MapWidth, Map->MapHeight))
	{
		ShowToast(LOCTEXT("TransformOffMap", "Transform would leave the map"));
		return;
	}

	// Decide up front what would change (no transaction for nothing).
	const TArray<FIntPoint> NewCells = InkFoldTileEdit::OccupiedCellsAt(Region, Origin);
	const bool bChangesTiles = InkFoldTileEdit::WouldTransformChange(Layer, Current, Region, Origin);

	FInkFoldTileSelection Predicted = Current;
	Predicted.Apply(NewCells, EInkFoldSelectionOp::Replace);
	const bool bChangesSelection = !(Predicted == Current);

	if (!bChangesTiles && !bChangesSelection)
	{
		ShowToast(LOCTEXT("TransformNoChange", "Nothing changed"));
		return;
	}

	// ONE undo step: the tiles and the selection that follows them.
	{
		const FScopedTransaction TransformTransaction(LOCTEXT("TransformUndo", "InkFold Transform"));

		if (bChangesTiles && Stroke.Begin(Map, Layer, LOCTEXT("TransformTilesUndo", "InkFold Transform Tiles")))
		{
			InkFoldTileEdit::ReplaceSelectionContent(Stroke, Layer, Current, Region, Origin);
			Stroke.End(/*bCommit=*/ true);
			RefreshRender(/*bForce=*/ true);
		}

		EditorState->EditSelection(LOCTEXT("TransformSelectUndo", "InkFold Transform Selection"),
			[&NewCells](FInkFoldTileSelection& Candidate) { Candidate.Apply(NewCells, EInkFoldSelectionOp::Replace); });
	}

	ShowToast(LOCTEXT("TransformDone", "Transformed selection"));
}

void FInkFoldEdMode::NudgeSelection(FIntPoint Delta)
{
	if (!EditorState.IsValid() || bInteractionActive || bFloatingPaste || (Delta.X == 0 && Delta.Y == 0))
	{
		return;
	}

	UPaperTileMapComponent* Component = nullptr;
	UPaperTileMap* Map = nullptr;
	UPaperTileLayer* Layer = nullptr;
	FText Reason;
	if (!ResolveTarget(Component, Map, Layer, &Reason))
	{
		ShowToast(Reason);
		return;
	}

	EditorState->EnsureSelectionMatches(Map->MapWidth, Map->MapHeight);
	const FInkFoldTileSelection& Current = EditorState->GetSelection();
	if (Current.IsEmpty())
	{
		ShowToast(LOCTEXT("NudgeNothingSelected", "Nothing selected"));
		return;
	}

	FInkFoldTileRegion Region = FInkFoldTileRegion::Capture(Current,
		[Layer](int32 X, int32 Y) { return Layer->GetCell(X, Y); });
	
	if (RejectIfLocked(Layer))
	{
		return;
	}

	const FIntPoint Origin = Region.GetSourceOrigin() + Delta;

	// Never silently destroy tiles: refuse if anything would leave the map.
	if (!InkFoldTileEdit::RegionFitsGrid(Region, Origin, Map->MapWidth, Map->MapHeight))
	{
		ShowToast(LOCTEXT("NudgeOffMap", "Move would leave the map"));
		return;
	}

	// Decide up front what would change (no transaction for nothing).
	const TArray<FIntPoint> NewCells = InkFoldTileEdit::OccupiedCellsAt(Region, Origin);
	const bool bChangesTiles = InkFoldTileEdit::WouldTransformChange(Layer, Current, Region, Origin);

	FInkFoldTileSelection Predicted = Current;
	Predicted.Apply(NewCells, EInkFoldSelectionOp::Replace);
	const bool bChangesSelection = !(Predicted == Current);

	if (!bChangesTiles && !bChangesSelection)
	{
		ShowToast(LOCTEXT("NudgeNoChange", "Nothing changed"));
		return;
	}

	// ONE undo step: the tiles and the selection that follows them.
	{
		const FScopedTransaction NudgeTransaction(LOCTEXT("NudgeUndo", "InkFold Move"));

		if (bChangesTiles && Stroke.Begin(Map, Layer, LOCTEXT("NudgeTilesUndo", "InkFold Move Tiles")))
		{
			InkFoldTileEdit::ReplaceSelectionContent(Stroke, Layer, Current, Region, Origin);
			Stroke.End(/*bCommit=*/ true);
			RefreshRender(/*bForce=*/ true);
		}

		EditorState->EditSelection(LOCTEXT("NudgeSelectUndo", "InkFold Move Selection"),
			[&NewCells](FInkFoldTileSelection& Candidate) { Candidate.Apply(NewCells, EInkFoldSelectionOp::Replace); });
	}
}

void FInkFoldEdMode::SelectAllTiles()
{
	UPaperTileMap* Map = FindMap();
	if (!Map || !EditorState.IsValid() || bInteractionActive)
	{
		return;
	}

	EditorState->EnsureSelectionMatches(Map->MapWidth, Map->MapHeight);
	// Already everything selected = no change = no undo entry.
	EditorState->EditSelection(LOCTEXT("SelectAllUndo", "InkFold Select All"),
		[](FInkFoldTileSelection& Selection) { Selection.SelectAll(); });
}

void FInkFoldEdMode::ShowToast(const FText& Text)
{
	ToastText = Text;
	ToastExpiryTime = FPlatformTime::Seconds() + 2.0;
}

bool FInkFoldEdMode::RejectIfLocked(const UPaperTileLayer* Layer)
{
	if (EditorState.IsValid() && EditorState->IsLayerLocked(Layer))
	{
		ShowToast(LOCTEXT("LayerLockedToast", "Layer is locked (toggle Lock in the layer list)"));
		return true;
	}
	return false;
}

void FInkFoldEdMode::ClearSelectedTiles()
{
	if (!EditorState.IsValid())
	{
		return;
	}

	UPaperTileMapComponent* Component;
	UPaperTileMap* Map;
	UPaperTileLayer* Layer;
	FText Reason;
	if (!ResolveTarget(Component, Map, Layer, &Reason))
	{
		ShowToast(Reason);   // e.g. the layer is hidden: say why nothing happened
		return;
	}

	const FInkFoldTileSelection& Selection = EditorState->GetSelection();
	if (Selection.IsEmpty() || !Selection.IsCompatibleWith(Map->MapWidth, Map->MapHeight))
	{
		ShowToast(LOCTEXT("NothingSelected", "Nothing selected"));
		return;
	}

	// One stroke = one undo step. No clip mask: the cells to clear are the selection itself.
	if (RejectIfLocked(Layer) || !Stroke.Begin(Map, Layer, LOCTEXT("ClearSelectionUndo", "InkFold Clear Selection")))
	{
		return;
	}

	const int32 NumCleared = InkFoldTileEdit::ClearCells(Stroke, Layer, Selection);
	Stroke.End(/*bCommit=*/ true);   // an unchanged stroke is cancelled: no empty undo step
	RefreshRender(/*bForce=*/ true);

	ShowToast(NumCleared > 0
		? FText::Format(LOCTEXT("ClearedTiles", "Cleared {0} tiles"), FText::AsNumber(NumCleared))
		: LOCTEXT("NothingToClear", "Nothing to clear"));
}

void FInkFoldEdMode::CopySelection()
{
	if (!EditorState.IsValid())
	{
		return;
	}

	UPaperTileMap* Map = FindMap();
	if (!Map)
	{
		ShowToast(LOCTEXT("CopyNoMap", "No tile map"));
		return;
	}

	Map->ValidateSelectedLayerIndex();
	UPaperTileLayer* Layer = Map->TileLayers.IsValidIndex(Map->SelectedLayerIndex)
		? Map->TileLayers[Map->SelectedLayerIndex].Get() : nullptr;
	if (!Layer)
	{
		ShowToast(LOCTEXT("CopyNoLayer", "No layer selected"));
		return;
	}

	const FInkFoldTileSelection& Selection = EditorState->GetSelection();
	if (Selection.IsEmpty() || !Selection.IsCompatibleWith(Map->MapWidth, Map->MapHeight))
	{
		ShowToast(LOCTEXT("CopyNothingSelected", "Nothing selected"));
		return;
	}

	// Reads only: no transaction, no change to the map. Copying works even on a hidden layer.
	EditorState->SetClipboard(FInkFoldTileRegion::Capture(Selection,
		[Layer](int32 X, int32 Y) { return Layer->GetCell(X, Y); }));

	ShowToast(FText::Format(LOCTEXT("CopiedTiles", "Copied {0} tiles"), FText::AsNumber(EditorState->GetClipboard().NumCells())));
}

void FInkFoldEdMode::CutSelection()
{
	if (!EditorState.IsValid() || bInteractionActive)
	{
		return;
	}

	// Check up front so a refused cut (hidden layer...) does not replace the clipboard.
	UPaperTileMapComponent* Component;
	UPaperTileMap* Map;
	UPaperTileLayer* Layer;
	FText Reason;
	if (!ResolveTarget(Component, Map, Layer, &Reason))
	{
		ShowToast(Reason);
		return;
	}

	const FInkFoldTileSelection& Selection = EditorState->GetSelection();
	if (Selection.IsEmpty() || !Selection.IsCompatibleWith(Map->MapWidth, Map->MapHeight))
	{
		ShowToast(LOCTEXT("CutNothingSelected", "Nothing selected"));
		return;
	}

	if (RejectIfLocked(Layer))
	{
		return;
	}

	CopySelection();   // reads only; no undo entry
	const int32 NumCut = EditorState->GetClipboard().NumCells();

	// Does the clear have anything to change? A stroke that changes nothing cancels its transaction,
	// and a cancel inside this outer transaction must never happen, so only clear when it will commit.
	bool bAnyTile = false;
	for (const FIntPoint& Cell : Selection.GetCells())
	{
		if (Layer->GetCell(Cell.X, Cell.Y).IsValid())
		{
			bAnyTile = true;
			break;
		}
	}

	// ONE undo step for the whole Cut: the stroke and the deselect both join this transaction.
	const FScopedTransaction CutTransaction(LOCTEXT("CutUndo", "InkFold Cut"));

	if (bAnyTile && Stroke.Begin(Map, Layer, LOCTEXT("CutClearUndo", "InkFold Cut Tiles")))
	{
		InkFoldTileEdit::ClearCells(Stroke, Layer, Selection);   // no clip mask: the cells ARE the selection
		Stroke.End(/*bCommit=*/ true);
		RefreshRender(/*bForce=*/ true);
	}

	EditorState->ClearSelection();

	ShowToast(FText::Format(LOCTEXT("CutTiles", "Cut {0} tiles"), FText::AsNumber(NumCut)));
}

void FInkFoldEdMode::ReplaceTileOnActiveLayer()
{
	if (!EditorState.IsValid() || bInteractionActive)
	{
		return;
	}
	if (bFloatingPaste)
	{
		ShowToast(LOCTEXT("ReplaceWhileFloating", "Place or cancel the paste first"));
		return;
	}

	UPaperTileMapComponent* Component = nullptr;
	UPaperTileMap* Map = nullptr;
	UPaperTileLayer* Layer = nullptr;
	FText Reason;
	if (!ResolveTarget(Component, Map, Layer, &Reason))
	{
		ShowToast(Reason);
		return;
	}

	EditorState->EnsureSelectionMatches(Map->MapWidth, Map->MapHeight);

	if (RejectIfLocked(Layer))
	{
		return;
	}

	const FPaperTileInfo From = EditorState->GetReplaceFrom();
	const FPaperTileInfo To = EditorState->GetReplaceTo();
	const FInkFoldTileSelection& Selection = EditorState->GetSelection();

	// Decide BEFORE opening a stroke whether anything changes (convention 20): a no-op leaves no undo entry.
	const InkFoldReplace::FPlan Plan = InkFoldReplace::PlanReplace(Layer, From, To, &Selection);
	switch (Plan.Outcome)
	{
	case InkFoldReplace::EOutcome::NoSource:
		ShowToast(LOCTEXT("ReplaceNoSource", "Set a tile to find first"));
		return;
	case InkFoldReplace::EOutcome::SameTile:
		ShowToast(LOCTEXT("ReplaceSame", "Find and Replace-with are the same tile"));
		return;
	case InkFoldReplace::EOutcome::StaleClip:
		ShowToast(LOCTEXT("ReplaceStale", "Selection does not match the map"));
		return;
	case InkFoldReplace::EOutcome::NoMatch:
		ShowToast(LOCTEXT("ReplaceNoMatch", "Nothing to replace"));
		return;
	case InkFoldReplace::EOutcome::Apply:
		break;
	}

	if (!Stroke.Begin(Map, Layer, LOCTEXT("ReplaceUndo", "InkFold Replace Tile")))
	{
		return;
	}
	Stroke.SetClipMask(&Selection);   // the plan is already clipped; this keeps the stroke rule uniform
	const int32 NumReplaced = InkFoldReplace::ApplyPlan(Stroke, Plan, To);
	Stroke.End(/*bCommit=*/ true);
	RefreshRender(/*bForce=*/ true);

	ShowToast(FText::Format(LOCTEXT("ReplacedTiles", "Replaced {0} tiles"), FText::AsNumber(NumReplaced)));
}

void FInkFoldEdMode::FrameTileRect(FEditorViewportClient* ViewportClient, const FIntRect& Rect)
{
	UPaperTileMapComponent* Component = FindRenderComponent();
	const UPaperTileMap* Map = Component ? Component->TileMap.Get() : nullptr;
	if (!ViewportClient || !Map)
	{
		return;
	}

	const int32 LayerIndex = Map->TileLayers.IsValidIndex(Map->SelectedLayerIndex) ? Map->SelectedLayerIndex : 0;
	const FTransform ComponentToWorld = Component->GetComponentTransform();

	FBox Box(ForceInitToZero);
	Box += ComponentToWorld.TransformPosition(Map->GetTilePositionInLocalSpace(static_cast<float>(Rect.Min.X), static_cast<float>(Rect.Min.Y), LayerIndex));
	Box += ComponentToWorld.TransformPosition(Map->GetTilePositionInLocalSpace(static_cast<float>(Rect.Max.X), static_cast<float>(Rect.Max.Y), LayerIndex));

	ViewportClient->FocusViewportOnBox(Box, /*bInstant=*/ false);
}

void FInkFoldEdMode::FrameMap(FEditorViewportClient* ViewportClient)
{
	const UPaperTileMap* Map = FindMap();
	if (!Map)
	{
		ShowToast(LOCTEXT("FrameNoMap", "No tile map"));
		return;
	}
	FrameTileRect(ViewportClient, InkFoldFrame::RectForMap(Map->MapWidth, Map->MapHeight));
}

void FInkFoldEdMode::FrameSelection(FEditorViewportClient* ViewportClient)
{
	const UPaperTileMap* Map = FindMap();
	if (!Map || !EditorState.IsValid())
	{
		ShowToast(LOCTEXT("FrameSelNoMap", "No tile map"));
		return;
	}

	FIntRect Rect;
	if (!InkFoldFrame::RectForSelection(EditorState->GetSelection(), Map->MapWidth, Map->MapHeight, Rect))
	{
		ShowToast(LOCTEXT("FrameNothingSelected", "Nothing selected"));
		return;
	}
	FrameTileRect(ViewportClient, Rect);
}

void FInkFoldEdMode::DrawReferenceImage(const FSceneView* View, FCanvas* Canvas)
{
	if (!EditorState.IsValid() || !View || !Canvas)
	{
		return;
	}

	const InkFoldReference::FSettings& Reference = EditorState->GetReferenceSettings();
	UTexture2D* Texture = EditorState->GetReferenceTexture();
	UPaperTileMapComponent* Component = FindRenderComponent();
	const UPaperTileMap* Map = Component ? Component->TileMap.Get() : nullptr;

	if (!Reference.bVisible || !Texture || !Map)
	{
		return;
	}

	const FTextureResource* Resource = Texture->GetResource();
	if (!Resource)
	{
		return;   // not streamed in yet: draw nothing this frame
	}

	const FIntPoint TextureSize = Texture->GetImportedSize();
	const InkFoldReference::FTileRect Rect = InkFoldReference::ComputeTileRect(
		TextureSize.X, TextureSize.Y, Map->TileWidth, Map->TileHeight, Reference.OffsetX, Reference.OffsetY, Reference.Scale);

	// Orthographic, axis-aligned view: two opposite corners define the screen rectangle (layer plane 0, depth does not matter).
	const FTransform ComponentToWorld = Component->GetComponentTransform();
	FVector2D CornerA;
	FVector2D CornerB;
	const bool bOkA = View->WorldToPixel(ComponentToWorld.TransformPosition(Map->GetTilePositionInLocalSpace(Rect.X, Rect.Y, 0)), CornerA);
	const bool bOkB = View->WorldToPixel(ComponentToWorld.TransformPosition(Map->GetTilePositionInLocalSpace(Rect.X + Rect.Width, Rect.Y + Rect.Height, 0)), CornerB);

	if (!bOkA || !bOkB)
	{
		return;
	}

	const float ScreenX = static_cast<float>(FMath::Min(CornerA.X, CornerB.X));
	const float ScreenY = static_cast<float>(FMath::Min(CornerA.Y, CornerB.Y));
	const float ScreenW = static_cast<float>(FMath::Abs(CornerB.X - CornerA.X));
	const float ScreenH = static_cast<float>(FMath::Abs(CornerB.Y - CornerA.Y));

	Canvas->DrawTile(ScreenX, ScreenY, ScreenW, ScreenH, 0.0f, 0.0f, 1.0f, 1.0f,
		FLinearColor(1.0f, 1.0f, 1.0f, Reference.Opacity), Resource, /*AlphaBlend=*/ true);
}

void FInkFoldEdMode::DrawCollisionOverlay(const FSceneView* View, FCanvas* Canvas)
{
	if (!EditorState.IsValid() || !EditorState->IsCollisionOverlayEnabled() || !View || !Canvas)
	{
		return;
	}

	UPaperTileMapComponent* Component = FindRenderComponent();
	UPaperTileMap* Map = Component ? Component->TileMap.Get() : nullptr;
	if (!Map || !Map->TileLayers.IsValidIndex(Map->SelectedLayerIndex))
	{
		return;
	}

	UPaperTileLayer* Layer = Map->TileLayers[Map->SelectedLayerIndex].Get();
	if (!Layer || !Layer->ShouldRenderInEditor())
	{
		return;   // a hidden layer shows nothing, same as the guides
	}

	const bool bCollides = Layer->GetLayerCollides();
	const FIntPoint LayerSize(Layer->GetLayerWidth(), Layer->GetLayerHeight());
	if (CollisionCacheLayer.Get() != Layer || CollisionCacheRevision != CollisionRevision
		|| bCollisionCacheCollides != bCollides || CollisionCacheSize != LayerSize)
	{
		CollisionRuns = InkFoldCollision::PlanForLayer(Layer);
		CollisionCacheLayer = Layer;
		CollisionCacheRevision = CollisionRevision;
		CollisionCacheSize = LayerSize;
		bCollisionCacheCollides = bCollides;
	}

	if (CollisionRuns.IsEmpty())
	{
		return;
	}

	const FTransform ComponentToWorld = Component->GetComponentTransform();
	const int32 LayerIndex = Map->SelectedLayerIndex;
	const FLinearColor FillColor(1.0f, 0.35f, 0.1f, 0.35f);

	for (const InkFoldCollision::FRun& Run : CollisionRuns)
	{
		FVector2D CornerA;
		FVector2D CornerB;
		const bool bOkA = View->WorldToPixel(ComponentToWorld.TransformPosition(
			Map->GetTilePositionInLocalSpace(static_cast<float>(Run.X0), static_cast<float>(Run.Y), LayerIndex)), CornerA);
		const bool bOkB = View->WorldToPixel(ComponentToWorld.TransformPosition(
			Map->GetTilePositionInLocalSpace(static_cast<float>(Run.X1), static_cast<float>(Run.Y + 1), LayerIndex)), CornerB);
		if (!bOkA || !bOkB)
		{
			continue;
		}

		const float ScreenX = static_cast<float>(FMath::Min(CornerA.X, CornerB.X));
		const float ScreenY = static_cast<float>(FMath::Min(CornerA.Y, CornerB.Y));
		const float ScreenW = static_cast<float>(FMath::Abs(CornerB.X - CornerA.X));
		const float ScreenH = static_cast<float>(FMath::Abs(CornerB.Y - CornerA.Y));
		Canvas->DrawTile(ScreenX, ScreenY, ScreenW, ScreenH, 0.0f, 0.0f, 1.0f, 1.0f, FillColor, GWhiteTexture, /*AlphaBlend=*/ true);
	}
}

void FInkFoldEdMode::SelectByTagOnActiveLayer(FName Tag)
{
	if (!EditorState.IsValid() || bInteractionActive)
	{
		return;
	}
	if (bFloatingPaste)
	{
		ShowToast(LOCTEXT("TagSelectWhileFloating", "Place or cancel the paste first"));
		return;
	}

	UPaperTileMapComponent* Component = nullptr;
	UPaperTileMap* Map = nullptr;
	UPaperTileLayer* Layer = nullptr;
	FText Reason;
	if (!ResolveTarget(Component, Map, Layer, &Reason))
	{
		ShowToast(Reason);   // e.g. the layer is hidden: say why nothing happened (decision B2)
		return;
	}

	EditorState->EnsureSelectionMatches(Map->MapWidth, Map->MapHeight);

	// Decide BEFORE touching the selection whether anything can match (no undo entry for a no-op).
	const InkFoldTileTags::FSelectByTagPlan Plan = InkFoldTileTags::PlanSelectByTag(
		Layer->GetLayerWidth(), Layer->GetLayerHeight(),
		[Layer](int32 X, int32 Y) { return Layer->GetCell(X, Y); },
		[](const FPaperTileInfo& TileInfo) { return InkFoldTileTags::GetTileTag(TileInfo); },
		Tag);

	switch (Plan.Outcome)
	{
	case InkFoldTileTags::ESelectByTagOutcome::NoTag:
		ShowToast(LOCTEXT("TagSelectNoTag", "Type a tag first"));
		return;
	case InkFoldTileTags::ESelectByTagOutcome::NoMatch:
		ShowToast(LOCTEXT("TagSelectNoMatch", "No tiles with that tag on this layer"));
		return;
	case InkFoldTileTags::ESelectByTagOutcome::Apply:
		break;
	}

	const EInkFoldSelectionOp Op = EditorState->GetSelectionOp();
	const bool bChanged = EditorState->EditSelection(LOCTEXT("TagSelectUndo", "InkFold Select By Tag"),
		[&Plan, Op](FInkFoldTileSelection& Selection) { Selection.Apply(Plan.Cells, Op); });

	ShowToast(bChanged
		? FText::Format(LOCTEXT("TagSelected", "Found {0} tiles with that tag"), FText::AsNumber(Plan.Cells.Num()))
		: LOCTEXT("TagSelectNoChange", "Nothing changed"));
}

void FInkFoldEdMode::SelectLayerRelative(int32 Delta)
{
	UPaperTileMap* Map = FindMap();
	if (!Map || !EditorState.IsValid() || bInteractionActive || bFloatingPaste)
	{
		return;
	}

	Map->ValidateSelectedLayerIndex();
	const int32 NewIndex = InkFoldLayerOps::PlanSelectRelative(Map->TileLayers.Num(), Map->SelectedLayerIndex, Delta);
	if (NewIndex == INDEX_NONE)
	{
		ShowToast(Delta < 0 ? LOCTEXT("LayerOpTop", "Already on the top layer") : LOCTEXT("LayerOpBottom", "Already on the bottom layer"));
		return;
	}

	// Selecting a layer is a UI choice, not an edit: no transaction (same as the layer list).
	Map->SelectedLayerIndex = NewIndex;

	const UPaperTileLayer* NewLayer = Map->TileLayers[NewIndex];
	const FText NewName = (NewLayer && !NewLayer->LayerName.IsEmpty()) ? NewLayer->LayerName : LOCTEXT("LayerOpUnnamed", "(unnamed)");
	ShowToast(FText::Format(LOCTEXT("LayerOpSelected", "Layer: {0}"), NewName));

	EditorState->OnLayersChangedByMode.Broadcast();
}

void FInkFoldEdMode::MoveActiveLayer(int32 Delta)
{
	UPaperTileMap* Map = FindMap();
	if (!Map || !EditorState.IsValid() || bInteractionActive || bFloatingPaste)
	{
		return;
	}

	Map->ValidateSelectedLayerIndex();
	const int32 SelectedIndex = Map->SelectedLayerIndex;

	// Decide BEFORE opening a transaction (convention 20): a refused move leaves no undo entry.
	const InkFoldLayerOps::FMovePlan Plan = InkFoldLayerOps::PlanMove(Map->TileLayers.Num(), SelectedIndex, Delta);
	switch (Plan.Outcome)
	{
	case InkFoldLayerOps::EMoveOutcome::NoLayer:
		ShowToast(LOCTEXT("LayerOpNoLayer", "No layer selected"));
		return;
	case InkFoldLayerOps::EMoveOutcome::AtEdge:
		ShowToast(Delta < 0 ? LOCTEXT("LayerOpMoveTop", "Layer is already at the top") : LOCTEXT("LayerOpMoveBottom", "Layer is already at the bottom"));
		return;
	case InkFoldLayerOps::EMoveOutcome::NoChange:
		return;
	case InkFoldLayerOps::EMoveOutcome::Apply:
		break;
	}

	// ONE undo step: the new order and the selection that follows the layer (a lock does not forbid reordering).
	{
		const FScopedTransaction MoveLayerTransaction(LOCTEXT("LayerOpMoveUndo", "InkFold Reorder Layer"));
		Map->SetFlags(RF_Transactional);
		Map->Modify();
		Map->TileLayers.Swap(SelectedIndex, Plan.Target);
		Map->SelectedLayerIndex = Plan.Target;
		Map->PostEditChange();
	}

	RefreshRender(/*bForce=*/ true);
	ShowToast(Delta < 0 ? LOCTEXT("LayerOpMovedUp", "Layer moved up") : LOCTEXT("LayerOpMovedDown", "Layer moved down"));
	EditorState->OnLayersChangedByMode.Broadcast();
}

void FInkFoldEdMode::ToggleActiveLayerLock()
{
	UPaperTileMap* Map = FindMap();
	if (!Map || !EditorState.IsValid() || bInteractionActive || bFloatingPaste)
	{
		return;
	}

	Map->ValidateSelectedLayerIndex();
	const UPaperTileLayer* TargetLayer = Map->TileLayers.IsValidIndex(Map->SelectedLayerIndex) ? Map->TileLayers[Map->SelectedLayerIndex].Get() : nullptr;
	if (!TargetLayer)
	{
		ShowToast(LOCTEXT("LayerOpLockNoLayer", "No layer selected"));
		return;
	}

	// A view toggle: transient, per window, no transaction (decision G-1). The layer list polls the lock state.
	const bool bNowLocked = EditorState->ToggleLayerLocked(TargetLayer);
	ShowToast(bNowLocked ? LOCTEXT("LayerOpLocked", "Layer locked") : LOCTEXT("LayerOpUnlocked", "Layer unlocked"));
}

void FInkFoldEdMode::InvertSelection()
{
	UPaperTileMap* Map = FindMap();
	if (!Map || !EditorState.IsValid() || bInteractionActive)
	{
		return;
	}

	EditorState->EnsureSelectionMatches(Map->MapWidth, Map->MapHeight);
	EditorState->EditSelection(LOCTEXT("InvertUndo", "InkFold Invert Selection"),
		[](FInkFoldTileSelection& Selection) { Selection.Invert(); });
}



//////////////////////////////////////////////////////////////////////////
// Drawing

void FInkFoldEdMode::Render(const FSceneView* View, FViewport* Viewport, FPrimitiveDrawInterface* PDI)
{
	FEdMode::Render(View, Viewport, PDI);

	IInkFoldTool* Tool = GetActiveTool();
	if (!Tool || !EditorState.IsValid())
	{
		return;
	}

	UPaperTileMapComponent* Component;
	UPaperTileMap* Map;
	UPaperTileLayer* Layer;
	if (!ResolveTarget(Component, Map, Layer))
	{
		return;
	}

	const FTransform ComponentToWorld = Component->GetComponentTransform();

	// Slight depth bias so the outline does not z-fight with the tiles (same value Epic uses).
	const float DepthBias = 0.0001f;

	TArray<FVector> Polygon;
	auto DrawCellOutline = [&](int32 X, int32 Y, const FLinearColor& Color)
	{
		Polygon.Reset();
		Map->GetTilePolygon(X, Y, Map->SelectedLayerIndex, /*out*/ Polygon);
		if (Polygon.Num() < 2)
		{
			return;
		}

		FVector Last = ComponentToWorld.TransformPosition(Polygon.Last());
		for (const FVector& Vertex : Polygon)
		{
			const FVector This = ComponentToWorld.TransformPosition(Vertex);
			PDI->DrawLine(Last, This, Color, SDPG_Foreground, 0.0f, DepthBias);
			Last = This;
		}
	};

	// H2a: chunk guides (view-only, never saved). Corner coordinates 0..Width / 0..Height on the selected layer's plane.
	if (EditorState->IsGuidesEnabled())
	{
		const int32 GuideLayer = Map->SelectedLayerIndex;
		const FLinearColor GuideColor(0.45f, 0.7f, 1.0f);

		for (const int32 PosX : InkFoldGuides::LinePositions(Map->MapWidth, EditorState->GetGuideSpacing()))
		{
			const FVector Top = ComponentToWorld.TransformPosition(Map->GetTilePositionInLocalSpace(static_cast<float>(PosX), 0.0f, GuideLayer));
			const FVector Bottom = ComponentToWorld.TransformPosition(Map->GetTilePositionInLocalSpace(static_cast<float>(PosX), static_cast<float>(Map->MapHeight), GuideLayer));
			PDI->DrawLine(Top, Bottom, GuideColor, SDPG_Foreground, 0.0f, DepthBias);
		}
		for (const int32 PosY : InkFoldGuides::LinePositions(Map->MapHeight, EditorState->GetGuideSpacing()))
		{
			const FVector Left = ComponentToWorld.TransformPosition(Map->GetTilePositionInLocalSpace(0.0f, static_cast<float>(PosY), GuideLayer));
			const FVector Right = ComponentToWorld.TransformPosition(Map->GetTilePositionInLocalSpace(static_cast<float>(Map->MapWidth), static_cast<float>(PosY), GuideLayer));
			PDI->DrawLine(Left, Right, GuideColor, SDPG_Foreground, 0.0f, DepthBias);
		}
	}

	// Persistent selection outline (marching ants)
	SelectionOverlay.Draw(*EditorState, Map, ComponentToWorld, Map->SelectedLayerIndex, PDI);

	// Hover outline (the paste ghost replaces it while a paste is floating)
	if (bHoverValid && !bFloatingPaste)
	{
		const FIntPoint Size = Tool->GetCursorSize(*EditorState);
		FLinearColor Color = GetBlockingReason().IsEmpty() ? FLinearColor::White : FLinearColor::Red;

		// Orange: a selection is active and the cell under the cursor is outside it, so edits there are clipped.
		const FInkFoldTileSelection& Selection = EditorState->GetSelection();
		if (Tool->ModifiesMap() && !Selection.IsEmpty() && Selection.IsCompatibleWith(Map->MapWidth, Map->MapHeight)
			&& !Selection.Contains(HoverCell.X, HoverCell.Y) && Color == FLinearColor::White)
		{
			Color = FLinearColor(1.0f, 0.55f, 0.1f);
		}

		for (int32 Y = HoverCell.Y; Y < HoverCell.Y + Size.Y; ++Y)
		{
			for (int32 X = HoverCell.X; X < HoverCell.X + Size.X; ++X)
			{
				DrawCellOutline(X, Y, Color);
			}
		}
	}

	// F3: floating paste ghost: outline of every region cell, region top-left on the hover cell.
	if (bFloatingPaste && bHoverValid)
	{
		const FLinearColor GhostColor(0.3f, 1.0f, 0.5f);
		for (int32 GY = 0; GY < FloatingRegion.GetHeight(); ++GY)
		{
			for (int32 GX = 0; GX < FloatingRegion.GetWidth(); ++GX)
			{
				if (FloatingRegion.IsOccupied(GX, GY))
				{
					DrawCellOutline(HoverCell.X + GX, HoverCell.Y + GY, GhostColor);
				}
			}
		}
	}

	// Tool preview while dragging (marquee rubber band etc.)
	if (bInteractionActive)
	{
		LiveModifiers = ReadModifiers(Viewport);
		FInkFoldToolPreview Preview;
		Tool->GetPreview(MakeContext(Map, Layer), Preview);
		for (const FIntPoint& Cell : Preview.Cells)
		{
			DrawCellOutline(Cell.X, Cell.Y, Preview.Color);
		}
	}
}

void FInkFoldEdMode::DrawHUD(FEditorViewportClient* ViewportClient, FViewport* Viewport, const FSceneView* View, FCanvas* Canvas)
{
	FEdMode::DrawHUD(ViewportClient, Viewport, View, Canvas);

	DrawCollisionOverlay(View, Canvas);

	DrawReferenceImage(View, Canvas);

	UFont* Font = GEngine->GetSmallFont();
	const FIntRect CanvasRect = Canvas->GetViewRect();

	// Hotkey hints (top left)
	Canvas->DrawShadowedString(6.0f, 6.0f,
		TEXT("B Paint  E Erase  G Fill  I Pick  M Marquee  Shift+M Ellipse  W Wand  L Line  U Rect  Shift+U Oval  V Move  |  Shift add  Alt subtract  Ctrl intersect  |  Ctrl+D deselect  Ctrl+A all  Ctrl+C copy  Ctrl+X cut  Ctrl+V paste  Shift+H/V flip  Z/Shift+Z rotate  Arrows move  Ctrl+Shift+I invert Home frame map  F frame selection"),
		Font, FLinearColor(1.0f, 1.0f, 1.0f, 0.7f));

	// Short-lived message (top left, under the hints)
	if (FPlatformTime::Seconds() < ToastExpiryTime && !ToastText.IsEmpty())
	{
		Canvas->DrawShadowedString(6.0f, 22.0f, *ToastText.ToString(), Font, FLinearColor(1.0f, 0.85f, 0.3f));
	}

	// Status line (bottom centre)
	IInkFoldTool* Tool = GetActiveTool();
	if (!Tool)
	{
		return;
	}

	FString Status = Tool->GetDisplayName().ToString();

	UPaperTileMapComponent* Component;
	UPaperTileMap* Map;
	UPaperTileLayer* Layer;
	if (ResolveTarget(Component, Map, Layer))
	{
		FString RoleText = TEXT("unclassified");
		if (const UInkFoldTileLayer* InkFoldLayer = Cast<UInkFoldTileLayer>(Layer))
		{
			if (const UEnum* RoleEnum = StaticEnum<EInkFoldTileLayerRole>())
			{
				RoleText = RoleEnum->GetDisplayNameTextByValue((int64)InkFoldLayer->LayerRole).ToString();
			}
		}
		Status += FString::Printf(TEXT("   Layer: %s [%s]"), *Layer->LayerName.ToString(), *RoleText);
	}

	if (bHoverValid)
	{
		Status += FString::Printf(TEXT("   Cell: (%d, %d)"), HoverCell.X, HoverCell.Y);
		if (Layer && Layer->InBounds(HoverCell.X, HoverCell.Y))
		{
			const FName HoverTag = InkFoldTileTags::GetTileTag(Layer->GetCell(HoverCell.X, HoverCell.Y));
			if (!HoverTag.IsNone())
			{
				Status += FString::Printf(TEXT("   Tag: %s"), *HoverTag.ToString());
			}
		}
	}

	// Selection tools: show how a new selection will combine (live, so holding Shift/Alt/Ctrl is visible).
	if (Tool->AllowsCombineModifiers())
	{
		static const TCHAR* OpNames[] = { TEXT("Replace"), TEXT("Add"), TEXT("Subtract"), TEXT("Intersect") };
		const EInkFoldSelectionOp LiveOp = ResolveSelectionOp(ReadModifiers(Viewport), EditorState->GetSelectionOp());
		Status += FString::Printf(TEXT("   Mode: %s"), OpNames[static_cast<int32>(LiveOp)]);
		if (Tool->GetToolType() == EInkFoldTool::Wand)
		{
			Status += EditorState->IsWandGlobal() ? TEXT(" (global)") : TEXT(" (contiguous)");
		}
	}

	const EInkFoldTool ToolType = Tool->GetToolType();
	if (ToolType == EInkFoldTool::Line || ToolType == EInkFoldTool::Rectangle || ToolType == EInkFoldTool::Ellipse)
	{
		if (ToolType != EInkFoldTool::Line)
		{
			Status += EditorState->IsShapeFilled() ? TEXT("   (filled)") : TEXT("   (outline)");
		}
		Status += TEXT("   [drag: Shift constrain, Alt from centre]");
	}

	if (bFloatingPaste)
	{
		Status += TEXT("   [PASTE: click to place, Esc to cancel]");
	}

	// Selection summary
	const FInkFoldTileSelection& Selection = EditorState->GetSelection();
	if (!Selection.IsEmpty())
	{
		FIntRect Bounds;
		Selection.GetBounds(Bounds);
		Status += FString::Printf(TEXT("   Selection: %d tiles (%d x %d)"), Selection.Num(), Bounds.Width(), Bounds.Height());
		if (Tool->ModifiesMap())
		{
			Status += TEXT("   [edits clipped to selection]");
		}
	}

	int32 XL = 0;
	int32 YL = 0;
	StringSize(Font, XL, YL, *Status);
	float DrawY = CanvasRect.Max.Y - 10.0f - YL;
	Canvas->DrawShadowedString(FMath::FloorToFloat(CanvasRect.Min.X + (CanvasRect.Width() - XL) * 0.5f), DrawY, *Status, Font, FLinearColor::White);

	// Why the tool cannot be used right now (never fail silently)
	const FText Reason = GetBlockingReason();
	if (!Reason.IsEmpty())
	{
		const FString ReasonString = Reason.ToString();
		StringSize(Font, XL, YL, *ReasonString);
		DrawY -= (YL + 4.0f);
		Canvas->DrawShadowedString(FMath::FloorToFloat(CanvasRect.Min.X + (CanvasRect.Width() - XL) * 0.5f), DrawY, *ReasonString, Font, FLinearColor(1.0f, 0.4f, 0.3f));
	}
}

#undef LOCTEXT_NAMESPACE
