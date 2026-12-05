// InkFold. All Rights Reserved.
//
// Phase G3 (decision G-3): the preview scene's tile map component, with a per-layer DIM.
//
// Why a subclass: the stock component bakes each layer's colour (UPaperTileLayer::LayerColor, SAVED asset
// data) into its render proxy when CreateSceneProxy() runs. We cannot change that code, and we must never
// leave the asset's colours altered. So this class overrides the one virtual that builds the proxy:
//   1. remember each layer's real colour,
//   2. write the dimmed colour,
//   3. let the stock CreateSceneProxy() build the proxy (it reads the dimmed colours),
//   4. restore every real colour, in the same function, before returning.
// At rest, and at every point where anything else can run, the asset holds its real colours.
// Every path that rebuilds the proxy (painting, undo, tile set edits, MarkRenderStateDirty) goes through
// this override, so no refresh path needs to know about the dim.
//
// Only OUR preview component is this class: the Level Editor's components and Epic's editor are untouched.
//
// [U] Assumed (not verifiable from the supplied headers): SetLayerColor() only assigns the field (no Modify(),
// so no dirtying and no undo entry); CreateSceneProxy() runs on the game thread (if it ran on a worker
// while another component of the SAME map built a proxy, that other proxy could briefly see dimmed colours).
// The checklist verifies the asset is not dirtied and its colours are unchanged.

#pragma once

#include "CoreMinimal.h"
#include "PaperTileMapComponent.h"
#include "InkFoldLayerLook.h"
#include "InkFoldPreviewTileMapComponent.generated.h"

class FInkFoldEditorState;
class UPaperTileMap;

namespace InkFoldPreview
{
	/** Gathers selected index + locks + dim settings for the map and builds the plan (see InkFoldLayerLook). */
	InkFoldLayerLook::FDimPlan MakeDimPlan(const UPaperTileMap* Map, const FInkFoldEditorState& State);
}

UCLASS(Transient)
class UInkFoldPreviewTileMapComponent : public UPaperTileMapComponent
{
	GENERATED_BODY()

public:
	/** The window's editor state (locks, dim settings). Weak: the component never keeps the editor alive. */
	void SetDimState(TWeakPtr<FInkFoldEditorState> InState) { DimState = InState; }

	// UPrimitiveComponent interface
	virtual FPrimitiveSceneProxy* CreateSceneProxy() override;

private:
	TWeakPtr<FInkFoldEditorState> DimState;
};
