// InkFold. All Rights Reserved.

#include "InkFoldTileMapViewport.h"
#include "InkFoldTileMapAssetEditor.h"
#include "InkFoldEdMode.h"
#include "InkFoldPreviewTileMapComponent.h"

#include "AssetEditorModeManager.h"
#include "EditorModeManager.h"
#include "Paper2DModule.h"          // PaperAxisX/Y/Z  [U: confirm this header exports them; PaperEditorViewportClient.cpp includes it for the same purpose]
#include "PaperTileMap.h"
#include "PaperTileMapComponent.h"
#include "Selection.h"
#include "UnrealWidget.h"

//////////////////////////////////////////////////////////////////////////
// FInkFoldTileMapViewportClient

FInkFoldTileMapViewportClient::FInkFoldTileMapViewportClient(TWeakPtr<FInkFoldTileMapEditor> InEditor, TWeakPtr<SEditorViewport> InViewportWidget)
	: FEditorViewportClient(nullptr, nullptr, InViewportWidget)
	, EditorPtr(InEditor)
{
	check(EditorPtr.IsValid());

	// Same arrangement as FTileMapEditorViewportClient (supplied 5.7 source): the base class
	// creates the mode manager when we pass nullptr, and we hand it our preview scene.
	Widget->SetUsesEditorModeTools(ModeTools.Get());
	PreviewScene = &OwnedPreviewScene;
	((FAssetEditorModeManager*)ModeTools.Get())->SetPreviewScene(PreviewScene);

	SetRealtime(true);

	DrawHelper.bDrawGrid = false;
	DrawHelper.bDrawPivot = false;

	EngineShowFlags.DisableAdvancedFeatures();
	EngineShowFlags.SetCompositeEditorPrimitives(true);

	// Pick the ortho view that looks along the Paper2D axes (same detection FPaperEditorViewportClient uses).
	const bool XX = FMath::IsNearlyEqual(PaperAxisX.X, (FVector::FReal)1.0f);
	const bool XY = FMath::IsNearlyEqual(PaperAxisX.Y, (FVector::FReal)1.0f);
	const bool YY = FMath::IsNearlyEqual(PaperAxisY.Y, (FVector::FReal)1.0f);
	const bool YZ = FMath::IsNearlyEqual(PaperAxisY.Z, (FVector::FReal)1.0f);

	ELevelViewportType NewViewportType = LVT_OrthoXZ;
	if (XX && YY)
	{
		NewViewportType = LVT_OrthoXY;
	}
	else if (XX && YZ)
	{
		NewViewportType = LVT_OrthoXZ;
	}
	else if (XY && YZ)
	{
		NewViewportType = LVT_OrthoYZ;
	}

	SetViewModes(VMI_Lit, VMI_Lit);
	SetViewportType(NewViewportType);

	// Gives the perspective transform a sane direction; the deferred focus below fixes the distance.
	SetInitialViewTransform(LVT_Perspective, -100.0f * PaperAxisZ, PaperAxisZ.Rotation(), DEFAULT_ORTHOZOOM);

	// Component that renders the tile map being edited.
	UInkFoldPreviewTileMapComponent* PreviewComponent = NewObject<UInkFoldPreviewTileMapComponent>();
	PreviewComponent->SetDimState(EditorPtr.Pin()->GetEditorState());
	RenderComponent = PreviewComponent;
	RenderComponent->TileMap = EditorPtr.Pin()->GetTileMapBeingEdited();
	PreviewScene->AddComponent(RenderComponent, FTransform::Identity);

	// Selecting the component makes it draw its selected-state grid/outline.
	ModeTools->GetSelectedObjects()->Select(RenderComponent);
}

void FInkFoldTileMapViewportClient::AddReferencedObjects(FReferenceCollector& Collector)
{
	FEditorViewportClient::AddReferencedObjects(Collector);
	Collector.AddReferencedObject(RenderComponent);
}

FBox FInkFoldTileMapViewportClient::GetDesiredFocusBounds() const
{
	return RenderComponent ? RenderComponent->Bounds.GetBox() : FBox(ForceInitToZero);
}

void FInkFoldTileMapViewportClient::RequestFocusOnMap(bool bInstant)
{
	bDeferFocus = true;
	bDeferFocusInstant = bInstant;
}

void FInkFoldTileMapViewportClient::Tick(float DeltaSeconds)
{
	if (bDeferFocus && Viewport)
	{
		const FIntPoint Size = Viewport->GetSizeXY();
		if (Size.X > 0 && Size.Y > 0)
		{
			const FBox BoundsToFocus = GetDesiredFocusBounds();
			if (BoundsToFocus.IsValid)
			{
				// Focus once as perspective (so that transform is sane) and once for the real ortho view.
				if (ViewportType != LVT_Perspective)
				{
					TGuardValue<ELevelViewportType> SaveViewportType(ViewportType, LVT_Perspective);
					FocusViewportOnBox(BoundsToFocus, bDeferFocusInstant);
				}
				FocusViewportOnBox(BoundsToFocus, bDeferFocusInstant);
			}
			bDeferFocus = false;
		}
	}

	UpdateDim();

	FEditorViewportClient::Tick(DeltaSeconds);

	OwnedPreviewScene.GetWorld()->Tick(LEVELTICK_All, DeltaSeconds);
}

void FInkFoldTileMapViewportClient::UpdateDim()
{
	const TSharedPtr<FInkFoldTileMapEditor> Editor = EditorPtr.Pin();
	if (!Editor.IsValid() || !RenderComponent || !RenderComponent->TileMap)
	{
		return;
	}

	const TSharedPtr<FInkFoldEditorState> State = Editor->GetEditorState();
	if (!State.IsValid())
	{
		return;
	}

	const InkFoldLayerLook::FDimPlan Plan = InkFoldPreview::MakeDimPlan(RenderComponent->TileMap, *State);
	if (bHasLastDim && Plan.Multipliers == LastDimMultipliers)
	{
		return;
	}

	LastDimMultipliers = Plan.Multipliers;
	bHasLastDim = true;
	RenderComponent->MarkRenderStateDirty();   // the proxy is rebuilt (with the new dim) by the component's CreateSceneProxy
}

FLinearColor FInkFoldTileMapViewportClient::GetBackgroundColor() const
{
	if (RenderComponent && RenderComponent->TileMap)
	{
		return RenderComponent->TileMap->BackgroundColor;
	}
	return FLinearColor(0.2f, 0.2f, 0.2f);
}

void FInkFoldTileMapViewportClient::NotifyTileMapBeingEditedHasChanged()
{
	if (TSharedPtr<FInkFoldTileMapEditor> Editor = EditorPtr.Pin())
	{
		RenderComponent->TileMap = Editor->GetTileMapBeingEdited();
		RenderComponent->MarkRenderStateDirty();
	}
	RequestFocusOnMap(/*bInstant=*/ true);
}

//////////////////////////////////////////////////////////////////////////
// SInkFoldTileMapViewport

void SInkFoldTileMapViewport::Construct(const FArguments& InArgs, TSharedPtr<FInkFoldTileMapEditor> InEditor)
{
	// Must be set before SEditorViewport::Construct, which calls MakeEditorViewportClient().
	EditorPtr = InEditor;

	SEditorViewport::Construct(SEditorViewport::FArguments());
}

TSharedRef<FEditorViewportClient> SInkFoldTileMapViewport::MakeEditorViewportClient()
{
	TypedClient = MakeShareable(new FInkFoldTileMapViewportClient(EditorPtr, TWeakPtr<SEditorViewport>(SharedThis(this))));
	return TypedClient.ToSharedRef();
}

void SInkFoldTileMapViewport::OnFocusViewportToSelection()
{
	if (TypedClient.IsValid())
	{
		TypedClient->RequestFocusOnMap(/*bInstant=*/ false);
	}
}

void SInkFoldTileMapViewport::NotifyTileMapBeingEditedHasChanged()
{
	if (TypedClient.IsValid())
	{
		TypedClient->NotifyTileMapBeingEditedHasChanged();
	}
}

void SInkFoldTileMapViewport::ActivateEditMode()
{
	if (TypedClient.IsValid())
	{
		// ActivateMode asserts if the mode is not registered, so make sure it is.
		FInkFoldEdMode::EnsureRegistered();

		// Same sequence Epic's viewport uses for EM_TileMap (see FTileMapEditorViewportClient::ActivateEditMode).
		FEditorModeTools* ModeTools = TypedClient->GetModeTools();
		ModeTools->SetDefaultMode(FInkFoldEdMode::ModeID);
		ModeTools->ActivateDefaultMode();
	}
}

FInkFoldEdMode* SInkFoldTileMapViewport::GetInkFoldMode() const
{
	if (TypedClient.IsValid())
	{
		return TypedClient->GetModeTools()->GetActiveModeTyped<FInkFoldEdMode>(FInkFoldEdMode::ModeID);
	}
	return nullptr;
}

void SInkFoldTileMapViewport::RefreshRender()
{
	if (TypedClient.IsValid())
	{
		if (UPaperTileMapComponent* Component = TypedClient->GetRenderComponent())
		{
			Component->MarkRenderStateDirty();
		}
	}
}
