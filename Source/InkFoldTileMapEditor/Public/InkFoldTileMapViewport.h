// InkFold. All Rights Reserved.
//
// Viewport for the InkFold Tile Map editor window. Epic's FTileMapEditorViewportClient and
// FPaperEditorViewportClient are not exported, so this derives from FEditorViewportClient
// (UNREALED_API) and re-implements the small amount of behaviour we need: an orthographic view
// along the Paper2D axes, a preview scene holding one UPaperTileMapComponent, and a deferred
// zoom-to-fit once the viewport has a size. Nothing here modifies engine or Paper2D source.

#pragma once

#include "CoreMinimal.h"
#include "EditorViewportClient.h"
#include "PreviewScene.h"
#include "SEditorViewport.h"

class FInkFoldEdMode;
class FInkFoldTileMapEditor;
class UPaperTileMapComponent;

//////////////////////////////////////////////////////////////////////////
// FInkFoldTileMapViewportClient

class FInkFoldTileMapViewportClient : public FEditorViewportClient
{
public:
	FInkFoldTileMapViewportClient(TWeakPtr<FInkFoldTileMapEditor> InEditor, TWeakPtr<SEditorViewport> InViewportWidget);

	// FViewportClient / FEditorViewportClient
	virtual void Tick(float DeltaSeconds) override;
	virtual FLinearColor GetBackgroundColor() const override;
	virtual void AddReferencedObjects(FReferenceCollector& Collector) override;

	/** Zoom to fit the map; deferred until the viewport has a non-zero size. */
	void RequestFocusOnMap(bool bInstant);

	/** The editor now edits a different tile map. */
	void NotifyTileMapBeingEditedHasChanged();

	UPaperTileMapComponent* GetRenderComponent() const { return RenderComponent; }

private:
	FBox GetDesiredFocusBounds() const;

	/** G3: rebuilds the render proxy only when the dim plan (selected layer, locks, toggle, layer count) changed. */
	void UpdateDim();

	// The preview scene (owned here, same arrangement as Epic's tile map viewport client).
	FPreviewScene OwnedPreviewScene;

	TWeakPtr<FInkFoldTileMapEditor> EditorPtr;

	// Renders the tile map being edited.
	TObjectPtr<UPaperTileMapComponent> RenderComponent;
	bool bDeferFocus = true;

	// G3: the dim plan the current proxy was built with.
	TArray<float> LastDimMultipliers;
	bool bHasLastDim = false;
	bool bDeferFocusInstant = true;
};

//////////////////////////////////////////////////////////////////////////
// SInkFoldTileMapViewport

class SInkFoldTileMapViewport : public SEditorViewport
{
public:
	SLATE_BEGIN_ARGS(SInkFoldTileMapViewport) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, TSharedPtr<FInkFoldTileMapEditor> InEditor);

	void NotifyTileMapBeingEditedHasChanged();

	/** Activates the InkFold editing mode in this viewport's mode manager. */
	void ActivateEditMode();

	/** The active InkFold mode, or null if not active. */
	FInkFoldEdMode* GetInkFoldMode() const;

	/** Rebuilds the tile map render state (after undo/redo or external edits). */
	void RefreshRender();

protected:
	// SEditorViewport interface
	virtual TSharedRef<FEditorViewportClient> MakeEditorViewportClient() override;
	virtual void OnFocusViewportToSelection() override;

private:
	TWeakPtr<FInkFoldTileMapEditor> EditorPtr;
	TSharedPtr<FInkFoldTileMapViewportClient> TypedClient;
};
